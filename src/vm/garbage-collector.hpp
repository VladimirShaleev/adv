#ifndef VM_GARBAGE_COLLECTOR_HPP
#define VM_GARBAGE_COLLECTOR_HPP

#include "collection-manager.hpp"
#include "future-manager.hpp"
#include "global-manager.hpp"
#include "script.hpp"

#include <atomic>

#ifdef ADV_GC_MULTITHREADED
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

namespace vm {

class GarbageCollector {
public:
    GarbageCollector(
        const GlobalManager& globals,
        CollectionManager& collections,
        FutureManager& futures,
        const ScriptThreadPool& threads,
        const std::vector<vm_thread_h>& threadHandles) noexcept;
    ~GarbageCollector();

    [[nodiscard]] auto lock() const {
#ifdef ADV_GC_MULTITHREADED
        return std::lock_guard{_mutex};
#else
        return 0;
#endif
    }

    [[nodiscard]] bool run();
    void shutdown();

    [[nodiscard]] vm_uint32_t interval() const noexcept;
    void setInterval(vm_uint32_t intervalMs) noexcept;

    [[nodiscard]] bool multithreaded() const noexcept;
    bool setMultithreaded(bool enabled) noexcept;

    [[nodiscard]] bool failed() const noexcept;
    void reportFailure(vm_t vm, vm_logger_callback_t logger, vm_data_t data);

    void fetchStatistics(vm_statistics_t& statistics) const noexcept;

    [[nodiscard]] const vm_uint8_t& iteration() const noexcept;

private:
    enum class State : vm_uint8_t {
        Idle,
        Mark,
        Sweep
    };

    [[nodiscard]] static vm_uint64_t collectionBytes(const Collection& collection) noexcept;

    [[nodiscard]] bool mark() noexcept;
    void sweep() noexcept;
    void advance();
    void enqueue(const vm_value_t& value);

#ifdef ADV_GC_MULTITHREADED
    bool startWorker() noexcept;
    void workerLoop();
#endif

    const GlobalManager& _globals;
    CollectionManager& _collectionManager;
    FutureManager& _futureManager;
    CollectionPool& _collections;
    FuturePool& _futures;
    const ScriptThreadPool& _threads;
    const std::vector<vm_thread_h>& _threadHandles;
    std::chrono::steady_clock::time_point _lastGc{std::chrono::steady_clock::now()};
    vm_uint32_t _intervalMs{1000};
    State _state{State::Idle};
    bool _failed{};
    bool _failureReported{};
    vm_uint8_t _iteration{};
    std::vector<Collection::Handle> _queue;
    vm_uint64_t _pendingMarkTimeNs{};
    std::atomic<vm_uint64_t> _heapReservedBytes{};
    std::atomic<vm_uint64_t> _heapUsedBytes{};
    std::atomic<vm_uint64_t> _heapFreedBytes{};
    std::atomic<vm_uint64_t> _markTimeNs{};
    std::atomic<vm_uint64_t> _sweepTimeNs{};
    std::atomic<bool> _hasStatistics{};

#ifdef ADV_GC_MULTITHREADED
    mutable std::recursive_mutex _mutex;
    std::condition_variable_any _cv;
    std::thread _worker;
    bool _pending{};
    bool _stop{};
    bool _multithreaded{true};
#endif
};

} // namespace vm

#endif // VM_GARBAGE_COLLECTOR_HPP
