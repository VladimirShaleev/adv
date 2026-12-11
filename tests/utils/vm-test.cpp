#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <utils/translator.hpp>
#include <utils/utils.hpp>

#include <vm/vm-version.h>
#include <vm/vm.h>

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
