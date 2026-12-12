#include <chrono>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include <utils/translator.hpp>
#include <utils/utils.hpp>

#include <vm/vm-version.h>
#include <vm/vm.h>

#include <vm/garbage-collector.hpp>

#include "finally.hpp"

namespace {

vm_script_h loadSchedulerScript(vm_t vm, std::string_view module, std::string_view instructions) {
    const std::string source = ".header\nformat: ADVT\nversion: " VM_VERSION_STRING "\n.export\nmodule " +
                               std::string(module) + " 0\nnative record()\n.text\n" + std::string(instructions);
    utils::TranslateResult result{};
    const auto bytecode = utils::translateTextToBinary(source, result);
    EXPECT_EQ(result.errorCode, utils::TranslateResult::NoError) << result.message;
    return vm_load_script_from_memory(
        vm, reinterpret_cast<const vm_char_t*>(bytecode.data()), static_cast<vm_uint32_t>(bytecode.size()));
}

} // namespace

TEST(VM, PreservesNonzeroResumeWhenBudgetRunsOut) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));

    std::vector<vm_thread_h> calls;
    ASSERT_NE(
        vm_register_native(
            vm,
            "record",
            [](vm_t, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t data) {
                static_cast<std::vector<vm_thread_h>*>(data)->push_back(thread);
            },
            &calls)
            .handle,
        0);
    const auto firstScript = loadSchedulerScript(vm, "resume_first", "yield\ncall_native record\nhalt\n");
    const auto secondScript =
        loadSchedulerScript(vm, "resume_second", "call_native record\ncall_native record\nhalt\n");
    ASSERT_NE(firstScript.handle, 0);
    ASSERT_NE(secondScript.handle, 0);
    const auto firstThread = vm_run_thread(vm, firstScript);
    const auto secondThread = vm_run_thread(vm, secondScript);
    ASSERT_NE(firstThread.handle, 0);
    ASSERT_NE(secondThread.handle, 0);
    vm_set_max_iterations_per_step(vm, 1);

    ASSERT_TRUE(vm_tick(vm, 0));
    ASSERT_TRUE(vm_tick(vm, 0));
    vm_set_max_iterations_per_step(vm, 0);
    ASSERT_TRUE(vm_tick(vm, 0));
    vm_set_max_iterations_per_step(vm, 1);
    ASSERT_TRUE(vm_tick(vm, 0));

    ASSERT_EQ(calls.size(), 2u);
    EXPECT_EQ(calls[0].handle, secondThread.handle);
    EXPECT_EQ(calls[1].handle, secondThread.handle);
}

TEST(VM, AdvancesWaitOnlyOncePerTickAcrossSchedulerPasses) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));

    const auto waitingScript = loadSchedulerScript(vm, "wait_once", "push 100\nwait\nhalt\n");
    const auto yieldingScript = loadSchedulerScript(vm, "wait_yield", "yield\nyield\nyield\nyield\nhalt\n");
    ASSERT_NE(waitingScript.handle, 0);
    ASSERT_NE(yieldingScript.handle, 0);
    const auto waitingThread = vm_run_thread(vm, waitingScript);
    ASSERT_NE(waitingThread.handle, 0);
    ASSERT_NE(vm_run_thread(vm, yieldingScript).handle, 0);

    ASSERT_TRUE(vm_tick(vm, 40));
    EXPECT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_WAITING);
    ASSERT_TRUE(vm_tick(vm, 40));
    EXPECT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_WAITING);
    ASSERT_TRUE(vm_tick(vm, 40));
    EXPECT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_WAITING);
    EXPECT_FALSE(vm_tick(vm, 20));
    EXPECT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_DEAD);
}

TEST(VM, AdvancesWaitWhenResumedThreadExhaustsBudget) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));

    const auto waitingScript = loadSchedulerScript(vm, "wait_skipped", "push 100\nwait\nhalt\n");
    const auto busyScript = loadSchedulerScript(vm, "wait_busy", "again:\njump again\n");
    ASSERT_NE(waitingScript.handle, 0);
    ASSERT_NE(busyScript.handle, 0);
    const auto waitingThread = vm_run_thread(vm, waitingScript);
    ASSERT_NE(waitingThread.handle, 0);
    ASSERT_TRUE(vm_tick(vm, 0));
    ASSERT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_WAITING);

    const auto busyThread = vm_run_thread(vm, busyScript);
    ASSERT_NE(busyThread.handle, 0);
    vm_set_max_iterations_per_step(vm, 1);
    ASSERT_TRUE(vm_tick(vm, 40));
    ASSERT_TRUE(vm_tick(vm, 40));
    ASSERT_TRUE(vm_tick(vm, 40));
    vm_shutdown_thread(vm, busyThread);
    EXPECT_FALSE(vm_tick(vm, 0));
    EXPECT_EQ(vm_get_thread_state(vm, waitingThread), VM_THREAD_STATE_DEAD);
}

TEST(GarbageCollector, TracesRootsAndCyclesAndKeepsAllocationsBetweenPhases) {
    vm::Cache cache;
    vm::GarbageCollector collector;
    vm::CollectionManager collections(cache, collector.iteration());
    vm::GlobalManager globals(cache);
    vm::ScriptThreadPool threads;
    const std::string source = ".header\nformat: ADVT\nversion: " VM_VERSION_STRING
                               "\n.export\nmodule gc_roots 0\nvar root: array int\n.text\nhalt\n";
    utils::TranslateResult result{};
    const auto bytecode = utils::translateTextToBinary(source, result);
    ASSERT_EQ(result.errorCode, utils::TranslateResult::NoError) << result.message;
    globals.addGlobals({1}, bytecode);
    const auto global = globals.resolveVar("root");
    ASSERT_NE(global, Undefined);

    const auto root = collections.newArray(1);
    const auto map = collections.newMap(2);
    const auto child = collections.newArray(1);
    const auto unreachable = collections.newArray(1);
    const vm_value_t rootValue{.type = VM_VALUE_TYPE_ARRAY, .arr = root};
    const vm_value_t mapValue{.type = VM_VALUE_TYPE_MAP, .map = map};
    const vm_value_t childValue{.type = VM_VALUE_TYPE_ARRAY, .arr = child};
    const vm_value_t zero{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t mapItems[]{childValue, rootValue};
    ASSERT_TRUE(collections.set({root.handle}, zero, &mapValue));
    ASSERT_TRUE(collections.set({map.handle}, zero, mapItems));
    globals.setVar(global, rootValue);

    const auto [threadHandle, thread] = threads.obtainAndAccess();
    thread->state = VM_THREAD_STATE_WAITING;
    thread->stackPos = 1;
    const auto stackRoot = collections.newArray(1);
    thread->stack[0] = {.type = VM_VALUE_TYPE_ARRAY, .arr = stackRoot};
    const std::vector handles{threadHandle};
    collector.initialize(globals, collections.collections(), threads, handles);
    collector.setInterval(0);
    collector.setMultithreaded(false);

    ASSERT_TRUE(collector.run());
    const auto afterMark = collections.newArray(1);
    const auto copy = collections.copy({root.handle});
    const auto slice = collections.arraySlice(root, 0, 1);
    const auto values = collections.mapItems(map, false);
    ASSERT_TRUE(collector.run());
    for (const auto handle : {root.handle, map.handle, child.handle, stackRoot.handle, afterMark.handle,
                              copy.handle, slice.handle, values.handle}) {
        EXPECT_TRUE(collections.isValidHandle({handle}));
    }
    EXPECT_FALSE(collections.isValidHandle({unreachable.handle}));

    globals.setVar(global, {});
    thread->state = VM_THREAD_STATE_DEAD;
    ASSERT_TRUE(collector.run());
    ASSERT_TRUE(collector.run());
    EXPECT_FALSE(collections.isValidHandle({root.handle}));
    EXPECT_FALSE(collections.isValidHandle({map.handle}));
    EXPECT_FALSE(collections.isValidHandle({child.handle}));
    EXPECT_FALSE(collections.isValidHandle({stackRoot.handle}));
}

TEST(GarbageCollector, PreservesReachableCollectionsAcrossIterationWrap) {
    vm::Cache cache;
    vm::GarbageCollector collector;
    vm::CollectionManager collections(cache, collector.iteration());
    vm::GlobalManager globals(cache);
    vm::ScriptThreadPool threads;
    const auto [threadHandle, thread] = threads.obtainAndAccess();
    thread->state = VM_THREAD_STATE_WAITING;
    thread->stackPos = 1;
    const auto root = collections.newArray(1);
    const auto child = collections.newArray(1);
    thread->stack[0] = {.type = VM_VALUE_TYPE_ARRAY, .arr = root};
    const vm_value_t childValue{.type = VM_VALUE_TYPE_ARRAY, .arr = child};
    const vm_value_t zero{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    ASSERT_TRUE(collections.set({root.handle}, zero, &childValue));
    const std::vector handles{threadHandle};
    collector.initialize(globals, collections.collections(), threads, handles);
    collector.setInterval(0);
    collector.setMultithreaded(false);

    for (int i = 0; i < 260; ++i) {
        ASSERT_TRUE(collector.run());
        const auto createdBetweenPhases = collections.newMap(1);
        ASSERT_TRUE(collector.run());
        ASSERT_TRUE(collections.isValidHandle({root.handle}));
        ASSERT_TRUE(collections.isValidHandle({child.handle}));
        ASSERT_TRUE(collections.isValidHandle({createdBetweenPhases.handle}));
    }
}

TEST(GarbageCollector, RejectsInvalidStackBeforeMarking) {
    vm::Cache cache;
    vm::GarbageCollector collector;
    vm::CollectionManager collections(cache, collector.iteration());
    vm::GlobalManager globals(cache);
    vm::ScriptThreadPool threads;
    const auto [threadHandle, thread] = threads.obtainAndAccess();
    thread->state = VM_THREAD_STATE_RUNNING;
    thread->stackPos = vm::StackSize + 1;
    const std::vector handles{threadHandle};
    collector.initialize(globals, collections.collections(), threads, handles);
    collector.setInterval(0);
    collector.setMultithreaded(false);

    EXPECT_FALSE(collector.run());
    EXPECT_EQ(collector.iteration(), 0);
}

TEST(GarbageCollector, SynchronousRunSweepsOnNextTickBeforeStartingAnotherMark) {
    vm::Cache cache;
    vm::GarbageCollector collector;
    vm::CollectionManager collections(cache, collector.iteration());
    vm::GlobalManager globals(cache);
    vm::ScriptThreadPool threads;
    const auto [threadHandle, thread] = threads.obtainAndAccess();
    thread->state = VM_THREAD_STATE_WAITING;
    thread->stackPos = 1;
    const std::vector handles{threadHandle};
    collector.initialize(globals, collections.collections(), threads, handles);
    collector.setMultithreaded(false);
    collector.setInterval(0);

    const auto live = collections.newArray(1);
    const auto garbage = collections.newArray(1);
    thread->stack[0] = {.type = VM_VALUE_TYPE_ARRAY, .arr = live};
    ASSERT_TRUE(collector.run());
    EXPECT_EQ(collector.iteration(), 1);
    EXPECT_TRUE(collections.isValidHandle({garbage.handle}));

    const auto createdBetweenTicks = collections.newArray(1);
    thread->stack[0] = {.type = VM_VALUE_TYPE_ARRAY, .arr = createdBetweenTicks};
    collector.setInterval(std::numeric_limits<vm_uint32_t>::max());
#ifdef ADV_GC_MULTITHREADED
    collector.setMultithreaded(true);
#endif
    ASSERT_TRUE(collector.run());
#ifdef ADV_GC_MULTITHREADED
    for (int i = 0; i < 1000; ++i) {
        {
            const auto guard = collector.lock();
            if (!collections.isValidHandle({garbage.handle})) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
#endif
    [[maybe_unused]] const auto guard = collector.lock();
    EXPECT_EQ(collector.iteration(), 1);
    EXPECT_FALSE(collections.isValidHandle({garbage.handle}));
    EXPECT_TRUE(collections.isValidHandle({live.handle}));
    EXPECT_TRUE(collections.isValidHandle({createdBetweenTicks.handle}));

    collector.setMultithreaded(false);
    collector.setInterval(0);
    ASSERT_TRUE(collector.run());
    EXPECT_EQ(collector.iteration(), 2);
    EXPECT_TRUE(collections.isValidHandle({live.handle}));
    ASSERT_TRUE(collector.run());
    EXPECT_FALSE(collections.isValidHandle({live.handle}));
    EXPECT_TRUE(collections.isValidHandle({createdBetweenTicks.handle}));
}

#ifdef ADV_GC_MULTITHREADED
TEST(VM, GarbageCollectionRunsBetweenTicksWithNativeCallbacks) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    vm_set_gc_interval(vm, 0);
    vm_set_gc_multithreaded(vm, true);
    vm_set_max_iterations_per_step(vm, 2);

    struct Result {
        int calls{};
        std::set<vm_uint32_t> seen;
        bool reused{};
    } result;
    ASSERT_NE(
        vm_register_native(
            vm,
            "record",
            [](vm_t vm, vm_thread_h, vm_native_h, vm_uint16_t, vm_data_t data) {
                const auto array = vm_value_new_array(vm, 1);
                const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = 0};
                const vm_value_t value{.type = VM_VALUE_TYPE_INT, .i32 = 42};
                EXPECT_EQ(vm_value_collection_set(vm, &array, &index, &value, 1), 1);
                EXPECT_EQ(vm_value_collection_length(vm, &array), 1);
                auto& result = *static_cast<Result*>(data);
                result.reused |= !result.seen.insert(array.arr.handle).second;
                ++result.calls;
            },
            &result)
            .handle,
        0);
    const auto script = loadSchedulerScript(vm, "gc_worker", "again:\ncall_native record\njump again\n");
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    for (int i = 0; i < 100; ++i) {
        ASSERT_TRUE(vm_tick(vm, 0));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_EQ(result.calls, 100);
    EXPECT_TRUE(result.reused);
}
#endif

TEST(VM, GarbageCollectionWorkerSetting) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    std::string message;
    vm_set_logger(
        vm,
        [](vm_t, vm_thread_h, vm_uint32_t, vm_utf8_t text, vm_data_t data) {
            *static_cast<std::string*>(data) = text;
        },
        &message);
    vm_set_gc_multithreaded(vm, false);
    EXPECT_FALSE(vm_get_gc_multithreaded(vm));
    vm_set_gc_multithreaded(vm, true);
#ifdef ADV_GC_MULTITHREADED
    EXPECT_TRUE(vm_get_gc_multithreaded(vm));
    EXPECT_TRUE(message.empty());
#else
    EXPECT_FALSE(vm_get_gc_multithreaded(vm));
    EXPECT_EQ(message, "Multithreaded garbage collection is not available in this build");
    vm_set_gc_interval(vm, 0);
    vm_set_max_iterations_per_step(vm, 1);
    const auto script = loadSchedulerScript(vm, "gc_disabled_worker", "again:\njump again\n");
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    EXPECT_TRUE(vm_tick(vm, 0));
    EXPECT_TRUE(vm_tick(vm, 0));
#endif
}

TEST(VM, SynchronousGarbageCollectionSweepsAfterTheNextTick) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    vm_set_gc_interval(vm, 0);
    vm_set_gc_multithreaded(vm, false);
    vm_set_max_iterations_per_step(vm, 2);

    std::vector<vm_array_h> created;
    ASSERT_NE(
        vm_register_native(
            vm,
            "record",
            [](vm_t vm, vm_thread_h, vm_native_h, vm_uint16_t, vm_data_t data) {
                static_cast<std::vector<vm_array_h>*>(data)->push_back(vm_value_new_array(vm, 1).arr);
            },
            &created)
            .handle,
        0);
    const auto script = loadSchedulerScript(vm, "gc_sync_phases", "again:\ncall_native record\njump again\n");
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);

    ASSERT_TRUE(vm_tick(vm, 0));
    ASSERT_TRUE(vm_tick(vm, 0));
    ASSERT_TRUE(vm_tick(vm, 0));
    ASSERT_EQ(created.size(), 3u);
    EXPECT_NE(created[0].handle, created[1].handle);
    EXPECT_EQ(created[0].handle, created[2].handle);
}

TEST(VM, SynchronousGarbageCollectionPreservesGlobalAndStackRoots) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    vm_set_gc_interval(vm, 0);
    vm_set_gc_multithreaded(vm, false);

    int checked = 0;
    ASSERT_NE(
        vm_register_native(
            vm,
            "make",
            [](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) {
                const auto array = vm_value_new_array(vm, 1);
                const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = 0};
                const vm_value_t value{.type = VM_VALUE_TYPE_INT, .i32 = 42};
                EXPECT_EQ(vm_value_collection_set(vm, &array, &index, &value, 1), 1);
                vm_set_thread_result(vm, thread, 0, &array);
            },
            nullptr)
            .handle,
        0);
    ASSERT_NE(
        vm_register_native(
            vm,
            "check",
            [](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t data) {
                const auto array = vm_get_thread_arg(vm, thread, 0);
                const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = 0};
                vm_value_t value{};
                ASSERT_EQ(vm_value_collection_get(vm, &array, &index, &value, 1), 1);
                EXPECT_EQ(value.i32, 42);
                ++*static_cast<int*>(data);
            },
            &checked)
            .handle,
        0);
    const std::string source =
        ".header\nformat: ADVT\nversion: " VM_VERSION_STRING
        "\n.export\nmodule gc_vm 1\nvar root: array int\n"
        "native make(): array int\nnative check(value: array int)\n.text\n"
        "call_native make\npop_global root\ncall_native make\npop_local 0\n"
        "push 20\nwait\npush_global root\ncall_native check\npush_local 0\ncall_native check\nhalt\n";
    utils::TranslateResult result{};
    const auto bytecode = utils::translateTextToBinary(source, result);
    ASSERT_EQ(result.errorCode, utils::TranslateResult::NoError) << result.message;
    const auto script = vm_load_script_from_memory(
        vm, reinterpret_cast<const vm_char_t*>(bytecode.data()), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    ASSERT_TRUE(vm_tick(vm, 0));
    EXPECT_EQ(checked, 0);
    EXPECT_FALSE(vm_tick(vm, 20));
    EXPECT_EQ(checked, 2);
}

TEST(VM, RejectsNonPrimitiveMapKeys) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    const auto map = vm_value_new_map(vm, 1);
    const auto arrayKey = vm_value_new_array(vm, 1);
    const vm_value_t unknown{};
    const vm_value_t value{.type = VM_VALUE_TYPE_INT, .i32 = 42};
    EXPECT_EQ(vm_value_collection_set(vm, &map, &arrayKey, &value, 1), 0);
    EXPECT_EQ(vm_value_collection_set(vm, &map, &map, &value, 1), 0);
    EXPECT_EQ(vm_value_collection_set(vm, &map, &unknown, &value, 1), 0);
    EXPECT_EQ(vm_value_collection_length(vm, &map), 0);
}

TEST(VM, ReportsGarbageCollectionFailure) {
    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    deferred(vm_destroy(vm));
    vm_set_gc_interval(vm, 0);
    vm_set_gc_multithreaded(vm, false);
    vm_set_max_iterations_per_step(vm, 0);
    std::string message;
    vm_set_logger(
        vm,
        [](vm_t, vm_thread_h, vm_uint32_t, vm_utf8_t text, vm_data_t data) {
            *static_cast<std::string*>(data) = text;
        },
        &message);
    const std::string source = ".header\nformat: ADVT\nversion: " VM_VERSION_STRING
                               "\n.export\nmodule gc_invalid_stack 257\n.text\nhalt\n";
    utils::TranslateResult result{};
    const auto bytecode = utils::translateTextToBinary(source, result);
    ASSERT_EQ(result.errorCode, utils::TranslateResult::NoError) << result.message;
    const auto script = vm_load_script_from_memory(
        vm, reinterpret_cast<const vm_char_t*>(bytecode.data()), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    EXPECT_FALSE(vm_tick(vm, 0));
    EXPECT_EQ(message, "Garbage collection failed");
}

// TODO: temporary test
TEST(VM, Test) {
    vm_t vm{};
    deferred(vm_destroy(vm));
    const auto result = vm_create(&vm);
    EXPECT_EQ(result, VM_RESULT_SUCCESS);

    vm_utf8_t dirs[] = {"D:\\Development\\Projects\\adv\\build\\win64-debug\\"};
    vm_set_import_dirs(vm, std::size(dirs), dirs);

    auto script = vm_load_script_from_file(vm, "D:\\Development\\Projects\\adv\\build\\win64-debug\\test.adb");
    EXPECT_NE(script, Undefined);

    vm_register_native(
        vm,
        "c_func",
        [](vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t arg_count, vm_data_t data) {
            const auto a = vm_get_thread_arg(vm, thread, 0);
            const auto b = vm_get_thread_arg(vm, thread, 1);
            assert(a.type == VM_VALUE_TYPE_FLOAT);
            assert(b.type == VM_VALUE_TYPE_STRING);
            vm_uint32_t len{};
            auto strPtr = vm_get_string(vm, b.str, &len);
            std::string_view str{strPtr, len};
            std::cout << str << std::endl;

            auto resultStr = std::to_string(a.f32) + ' ' + std::string(str);
            vm_value_t result{.type = VM_VALUE_TYPE_STRING, .str = vm_intern_string(vm, resultStr.c_str())};
            vm_set_thread_result(vm, thread, 0, &result);
        },
        nullptr);

    vm_register_native(
        vm,
        "sec",
        [](vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t arg_count, vm_data_t data) {
            std::time_t now = std::time(nullptr);
            std::tm* local_time = std::localtime(&now);
            vm_value_t result{};
            result.type = VM_VALUE_TYPE_INT;
            result.i32 = local_time->tm_sec;
            vm_set_thread_result(vm, thread, 0, &result);
        },
        nullptr);

    vm_set_max_iterations_per_step(vm, 1);
    auto thread = vm_run_thread(vm, script);
    EXPECT_NE(thread, Undefined);

    while (vm_tick(vm, 16)) {
        using namespace std::chrono_literals;
        std::this_thread::sleep_for(8ms);
    }
}
