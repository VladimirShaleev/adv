#ifndef VM_GARBAGE_COLLECTOR_HPP
#define VM_GARBAGE_COLLECTOR_HPP

#include "collection-manager.hpp"
#include "global-manager.hpp"
#include "script.hpp"

#include <condition_variable>

namespace vm {

class GarbageCollector {
public:
    ~GarbageCollector();

    void initialize(
        const GlobalManager& globals,
        CollectionPool& collections,
        const ScriptThreadPool& threads,
        const std::vector<vm_thread_h>& threadHandles) noexcept;

    [[nodiscard]] std::lock_guard<std::recursive_mutex> lock() const { return std::lock_guard{_mutex}; }

    [[nodiscard]] bool run();

    void shutdown();

    [[nodiscard]] vm_uint32_t interval() const noexcept { return _intervalMs; }
    void setInterval(vm_uint32_t intervalMs) noexcept { _intervalMs = intervalMs; }

    [[nodiscard]] bool multithreaded() const noexcept { return _multithreaded; }
    void setMultithreaded(bool enabled) noexcept { _multithreaded = enabled; }

    [[nodiscard]] bool failed() const noexcept { return _failed; }
    void reportFailure(vm_t vm, vm_logger_callback_t logger, vm_data_t data);

    [[nodiscard]] const vm_uint8_t& iteration() const noexcept { return _iteration; }

private:
    enum class State : vm_uint8_t {
        Idle,
        Mark,
        Sweep
    };

    [[nodiscard]] bool mark(
        const GlobalManager& globals,
        CollectionPool& collections,
        const ScriptThreadPool& threads,
        std::span<const vm_thread_h> threadHandles) noexcept;
    void sweep(CollectionPool& collections) noexcept;
    void advance();
    bool startWorker() noexcept;
    void workerLoop();
    void enqueue(const vm_value_t& value, CollectionPool& collections);

    const GlobalManager* _globals{};
    CollectionPool* _collections{};
    const ScriptThreadPool* _threads{};
    const std::vector<vm_thread_h>* _threadHandles{};
    mutable std::recursive_mutex _mutex;
    std::condition_variable_any _cv;
    std::thread _worker;
    std::chrono::steady_clock::time_point _lastGc{std::chrono::steady_clock::now()};
    vm_uint32_t _intervalMs{1000};
#ifdef VM_PLATFORM_WEB
    bool _multithreaded{false};
#else
    bool _multithreaded{true};
#endif
    State _state{State::Idle};
    bool _pending{};
    bool _stop{};
    bool _failed{};
    bool _failureReported{};
    vm_uint8_t _iteration{};
    std::vector<Collection::Handle> _queue;
};

} // namespace vm

#endif // VM_GARBAGE_COLLECTOR_HPP
