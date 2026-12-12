#include "garbage-collector.hpp"

namespace vm {

GarbageCollector::~GarbageCollector() { shutdown(); }

void GarbageCollector::initialize(
    const GlobalManager& globals,
    CollectionPool& collections,
    const ScriptThreadPool& threads,
    const std::vector<vm_thread_h>& threadHandles) noexcept {
    _globals = &globals;
    _collections = &collections;
    _threads = &threads;
    _threadHandles = &threadHandles;
}

void GarbageCollector::shutdown() {
    {
        std::lock_guard guard(_mutex);
        _stop = true;
    }
    _cv.notify_all();
    if (_worker.joinable()) {
        _worker.join();
    }
}
void GarbageCollector::reportFailure(vm_t vm, vm_logger_callback_t logger, vm_data_t data) {
    if (_failed && !_failureReported) {
        _failureReported = true;
        if (logger) {
            logger(vm, Undefined, 0, "Garbage collection failed", data);
        }
    }
}

bool GarbageCollector::run() {
    std::unique_lock guard(_mutex);
    assert(_globals && _collections && _threads && _threadHandles);
    if (_failed) {
        return false;
    }
    if (_pending) {
        return true;
    }
    const bool due = _state == State::Sweep ||
        std::chrono::steady_clock::now() - _lastGc >= std::chrono::milliseconds(_intervalMs);
    if (!due) {
        return true;
    }
    if (_multithreaded && startWorker()) {
        _pending = true;
        _cv.notify_one();
        return true;
    }
    advance();
    return !_failed;
}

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
    for (;;) {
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

void GarbageCollector::advance() {
    if (_state == State::Sweep) {
        sweep(*_collections);
    } else if (mark(*_globals, *_collections, *_threads, *_threadHandles)) {
        _state = State::Sweep;
    } else {
        _failed = true;
    }
}
bool GarbageCollector::mark(
    const GlobalManager& globals,
    CollectionPool& collections,
    const ScriptThreadPool& threads,
    std::span<const vm_thread_h> threadHandles) noexcept {
    for (const auto handle : threadHandles) {
        const auto thread = threads.access(handle);
        if (thread->state != VM_THREAD_STATE_DEAD && thread->stackPos > StackSize) {
            return false;
        }
    }
    _queue.clear();
    ++_iteration;
    try {
        for (const auto& value : globals.vars()) {
            enqueue(value, collections);
        }
        for (const auto handle : threadHandles) {
            const auto thread = threads.access(handle);
            if (thread->state != VM_THREAD_STATE_DEAD) {
                for (vm_uint32_t i = 0; i < thread->stackPos; ++i) {
                    enqueue(thread->stack[i], collections);
                }
            }
        }
        for (size_t i = 0; i < _queue.size(); ++i) {
            const auto collection = collections.access(_queue[i]);
            std::visit(
                [&](const auto& data) {
                    using Data = std::decay_t<decltype(data)>;
                    if constexpr (std::is_same_v<Data, Collection::Vector>) {
                        for (const auto& value : data) {
                            enqueue(value, collections);
                        }
                    } else {
                        for (const auto& [_, values] : data) {
                            for (size_t slot = 0; slot < collection->itemSize; ++slot) {
                                enqueue(values[slot], collections);
                            }
                        }
                    }
                },
                collection->data);
        }
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

void GarbageCollector::enqueue(const vm_value_t& value, CollectionPool& collections) {
    Collection::Handle handle{};
    if (value.type == VM_VALUE_TYPE_ARRAY) {
        handle.handle = value.arr.handle;
    } else if (value.type == VM_VALUE_TYPE_MAP) {
        handle.handle = value.map.handle;
    } else {
        return;
    }
    if (handle != Undefined && collections.contains(handle)) {
        const auto collection = collections.access(handle);
        if (collection->gcIteration != _iteration) {
            _queue.push_back(handle);
            collection->gcIteration = _iteration;
        }
    }
}

void GarbageCollector::sweep(CollectionPool& collections) noexcept {
    collections.forEachOccupied([&](auto handle, const auto& collection) {
        if (collection.gcIteration != _iteration) {
            collections.release(handle);
        }
    });
    _lastGc = std::chrono::steady_clock::now();
    _state = State::Idle;
}

} // namespace vm
