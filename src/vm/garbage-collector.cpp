#include "garbage-collector.hpp"

namespace vm {

GarbageCollector::GarbageCollector(
    const GlobalManager& globals,
    CollectionManager& collections,
    FutureManager& futures,
    const ScriptThreadPool& threads,
    const std::vector<vm_thread_h>& threadHandles) noexcept
    : _globals(globals), _collectionManager(collections), _futureManager(futures), _collections(collections.collections()),
      _futures(futures.futures()), _threads(threads), _threadHandles(threadHandles) {
    _collectionManager.setGcIteration(_iteration);
    _futureManager.setGcIteration(_iteration);
}

GarbageCollector::~GarbageCollector() {
    shutdown();
}

bool GarbageCollector::run() {
#ifdef ADV_GC_MULTITHREADED
    std::unique_lock guard(_mutex);
#endif
    if (_failed) {
        return false;
    }
#ifdef ADV_GC_MULTITHREADED
    if (_pending) {
        return true;
    }
#endif
    const bool due = _state == State::Sweep || std::chrono::steady_clock::now() - _lastGc >= std::chrono::milliseconds(_intervalMs);
    if (!due) {
        return true;
    }
#ifdef ADV_GC_MULTITHREADED
    if (_multithreaded && startWorker()) {
        _pending = true;
        _cv.notify_one();
        return true;
    }
#endif
    advance();
    return !_failed;
}

void GarbageCollector::shutdown() {
#ifdef ADV_GC_MULTITHREADED
    {
        std::lock_guard guard(_mutex);
        _stop = true;
    }
    _cv.notify_all();
    if (_worker.joinable()) {
        _worker.join();
    }
#endif
}

vm_uint32_t GarbageCollector::interval() const noexcept {
    return _intervalMs;
}

void GarbageCollector::setInterval(vm_uint32_t intervalMs) noexcept {
    _intervalMs = intervalMs;
}

bool GarbageCollector::multithreaded() const noexcept {
#ifdef ADV_GC_MULTITHREADED
    return _multithreaded;
#else
    return false;
#endif
}

bool GarbageCollector::setMultithreaded(bool enabled) noexcept {
#ifdef ADV_GC_MULTITHREADED
    _multithreaded = enabled;
    return true;
#else
    return !enabled;
#endif
}

bool GarbageCollector::failed() const noexcept {
    return _failed;
}

void GarbageCollector::reportFailure(vm_t vm, vm_logger_callback_t logger, vm_data_t data) {
    if (_failed && !_failureReported) {
        _failureReported = true;
        if (logger) {
            logger(vm, Undefined, 0, "Garbage collection failed", data);
        }
    }
}

void GarbageCollector::fetchStatistics(vm_statistics_t& statistics) const noexcept {
    statistics.gc_heap_has_statistics = _hasStatistics.load(std::memory_order_acquire);
    if (!statistics.gc_heap_has_statistics) {
        statistics.gc_heap_reserved_bytes = 0;
        statistics.gc_heap_used_bytes = 0;
        statistics.gc_heap_freed_bytes = 0;
        statistics.gc_mark_time_ns = 0;
        statistics.gc_sweep_time_ns = 0;
        return;
    }
    statistics.gc_heap_reserved_bytes = _heapReservedBytes.load(std::memory_order_relaxed);
    statistics.gc_heap_used_bytes = _heapUsedBytes.load(std::memory_order_relaxed);
    statistics.gc_heap_freed_bytes = _heapFreedBytes.load(std::memory_order_relaxed);
    statistics.gc_mark_time_ns = _markTimeNs.load(std::memory_order_relaxed);
    statistics.gc_sweep_time_ns = _sweepTimeNs.load(std::memory_order_relaxed);
}

const vm_uint8_t& GarbageCollector::iteration() const noexcept {
    return _iteration;
}

vm_uint64_t GarbageCollector::collectionBytes(const Collection& collection) noexcept {
    return std::visit([](const auto& data) -> vm_uint64_t {
        using Data = std::decay_t<decltype(data)>;
        if constexpr (std::is_same_v<Data, Collection::Vector>) {
            return static_cast<vm_uint64_t>(data.capacity()) * sizeof(vm_uint32_t);
        } else {
            return static_cast<vm_uint64_t>(data.size()) * (sizeof(typename Data::value_type) + sizeof(void*)) +
                   static_cast<vm_uint64_t>(data.bucket_count()) * sizeof(void*);
        }
    }, collection.data);
}

bool GarbageCollector::mark() noexcept {
    for (const auto handle : _threadHandles) {
        const auto thread = _threads.access(handle);
        if (thread->state != VM_THREAD_STATE_DEAD && thread->stackPos > StackSize) {
            return false;
        }
    }
    _queue.clear();
    ++_iteration;
    _collectionManager.setGcIteration(_iteration);
    _futureManager.setGcIteration(_iteration);
    try {
        for (const auto& value : _globals.vars()) {
            enqueue(value);
        }
        for (const auto handle : _threadHandles) {
            const auto thread = _threads.access(handle);
            if (thread->state != VM_THREAD_STATE_DEAD) {
                for (vm_uint32_t i = 0; i < thread->stackPos; ++i) {
                    enqueue(thread->stack[i]);
                }
            }
        }
        for (size_t i = 0; i < _queue.size(); ++i) {
            const auto collection = _collections.access(_queue[i]);
            std::visit([&](const auto& data) {
                using Data = std::decay_t<decltype(data)>;
                if (collection->managedIndices != Undefined) {
                    auto& itemInfoManager = _collectionManager.itemInfoManager();
                    auto itemTypes = itemInfoManager.view(collection->itemTypes);
                    auto managedIndices = itemInfoManager.view(collection->managedIndices);
                    if constexpr (std::is_same_v<Data, Collection::Vector>) {
                        const auto dataSize = data.size();
                        const auto itemSize = collection->itemSize;
                        for (size_t offset = 0; offset < dataSize; offset += itemSize) {
                            for (size_t m = 0; m < managedIndices.size(); ++m) {
                                const auto managedIndex = ItemInfoManager::managedIndex(managedIndices, m);
                                const auto type = ItemInfoManager::type(itemTypes, managedIndex);
                                const auto slot = offset + managedIndex;
                                enqueue(CollectionManager::valueFromRaw(type, data[slot]));
                            }
                        }
                    } else {
                        for (const auto& [_, values] : data) {
                            for (size_t m = 0; m < managedIndices.size(); ++m) {
                                const auto managedIndex = ItemInfoManager::managedIndex(managedIndices, m);
                                const auto type = ItemInfoManager::type(itemTypes, managedIndex);
                                const auto slot = managedIndex;
                                enqueue(CollectionManager::valueFromRaw(type, values[slot]));
                            }
                        }
                    }
                }
            }, collection->data);
        }
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

void GarbageCollector::sweep() noexcept {
    const auto start = std::chrono::steady_clock::now();
    const auto reservedBytes = _collectionManager.memoryReserved();
    vm_uint64_t usedBytes{};
    vm_uint64_t freedBytes{};
    _collections.forEachOccupied([&](auto handle, const auto& collection) {
        const auto bytes = collectionBytes(collection);
        if (collection.gcIteration != _iteration) {
            freedBytes += bytes;
            _collections.release(handle);
        } else {
            usedBytes += bytes;
        }
    });
    const auto elapsed = std::chrono::steady_clock::now() - start;
    _heapReservedBytes.store(reservedBytes, std::memory_order_relaxed);
    _heapUsedBytes.store(usedBytes, std::memory_order_relaxed);
    _heapFreedBytes.store(freedBytes, std::memory_order_relaxed);
    _markTimeNs.store(_pendingMarkTimeNs, std::memory_order_relaxed);
    _sweepTimeNs.store(
        static_cast<vm_uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()), std::memory_order_relaxed);
    _hasStatistics.store(true, std::memory_order_release);
    _lastGc = std::chrono::steady_clock::now();
    _state = State::Idle;
}

void GarbageCollector::advance() {
    if (_state == State::Sweep) {
        sweep();
    } else {
        const auto start = std::chrono::steady_clock::now();
        if (mark()) {
            const auto elapsed = std::chrono::steady_clock::now() - start;
            _pendingMarkTimeNs = static_cast<vm_uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
            _state = State::Sweep;
        } else {
            _failed = true;
        }
    }
}

void GarbageCollector::enqueue(const vm_value_t& value) {
    Collection::Handle handle{};
    if (value.type == VM_VALUE_TYPE_ARRAY) {
        handle.handle = value.arr.handle;
    } else if (value.type == VM_VALUE_TYPE_MAP) {
        handle.handle = value.map.handle;
    } else {
        return;
    }
    if (handle != Undefined && _collections.contains(handle)) {
        const auto collection = _collections.access(handle);
        if (collection->gcIteration != _iteration) {
            if (collection->managedIndices != Undefined) {
                _queue.push_back(handle);
            }
            collection->gcIteration = _iteration;
        }
    }
}

#ifdef ADV_GC_MULTITHREADED
bool GarbageCollector::startWorker() noexcept {
    if (_worker.joinable()) {
        return true;
    }
    try {
        _worker = std::thread([this] { workerLoop(); });
    } catch (const std::system_error&) {
        return false;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

void GarbageCollector::workerLoop() {
    std::unique_lock guard(_mutex);
    while (true) {
        _cv.wait(guard, [this] { return _stop || _pending; });
        if (_pending) {
            advance();
            _pending = false;
        }
        if (_stop) {
            return;
        }
    }
}
#endif

} // namespace vm
