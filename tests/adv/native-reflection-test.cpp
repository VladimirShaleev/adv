#include <adv/adv.h>
#include <vm/vm.h>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace {

void captureOutput(const adv_source_t* source, adv_data_t data) {
    auto& output = *static_cast<std::string*>(data);
    output.assign(source->data, source->size);
}

struct ReflectionResult {
    bool called{};
    bool valid{};
    bool returned{};
    vm_sint32_t returnedValue{};
};

struct VmGuard {
    vm_t vm{};

    ~VmGuard() {
        vm_destroy(vm);
    }
};

void inspectNative(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {
    auto& result = *static_cast<ReflectionResult*>(data);
    result.called = true;

    const auto* func = vm_reflect_native_func(vm, native);
    if (!func || argCount != 5 || func->param_count != 3 || !func->return_type) {
        return;
    }

    const auto& paramType = func->params[1].type;
    const auto* outer = paramType.structure;
    if (!outer || std::string_view(outer->name) != "Outer" || outer->field_count != 2 || outer->slot_count != 3) {
        return;
    }

    const auto* inner = outer->fields[0].type.structure;
    if (!inner || std::string_view(inner->name) != "Inner" || inner->field_count != 2 || inner->slot_count != 2) {
        return;
    }

    const auto prefix = vm_get_native_arg(vm, native, 0);
    const auto count = vm_get_native_arg(vm, native, 1);
    const auto extra = vm_get_native_arg(vm, native, 2);
    const auto childActive = vm_get_native_arg(vm, native, 3);
    const auto active = vm_get_native_arg(vm, native, 4);
    const auto invalidArg = vm_get_native_arg(vm, native, 0x10000);
    result.valid = std::string_view(outer->fields[0].name) == "child" && std::string_view(inner->fields[0].name) == "count" &&
                   inner->fields[0].type.primitive_type == VM_VALUE_TYPE_INT && inner->fields[0].slot_index == 0 &&
                   inner->fields[0].slot_count == 1 && inner->fields[1].slot_index == 1 && inner->fields[1].slot_count == 1 &&
                   func->params[1].slot_index == 1 && func->params[1].slot_count == 3 && func->params[0].slot_index == 0 &&
                   func->params[0].slot_count == 1 && outer->fields[0].slot_index == 0 && outer->fields[0].slot_count == 2 &&
                   std::string_view(outer->fields[1].name) == "active" && outer->fields[1].type.primitive_type == VM_VALUE_TYPE_BOOL &&
                   outer->fields[1].slot_index == 2 && outer->fields[1].slot_count == 1 && func->params[2].slot_index == 4 &&
                   func->params[2].slot_count == 1 && func->return_type->structure == outer &&
                   func->return_slot_count == outer->slot_count && invalidArg.type == VM_VALUE_TYPE_UNKNOWN &&
                   prefix.type == VM_VALUE_TYPE_INT && prefix.i32 == 7 && count.type == VM_VALUE_TYPE_INT && count.i32 == 42 &&
                   extra.type == VM_VALUE_TYPE_FLOAT && extra.f32 == 1.5f && childActive.type == VM_VALUE_TYPE_BOOL && childActive.b &&
                   active.type == VM_VALUE_TYPE_BOOL && !active.b;

    const vm_value_t returnCount{.type = VM_VALUE_TYPE_INT, .i32 = 1};
    const vm_value_t returnExtra{.type = VM_VALUE_TYPE_FLOAT, .f32 = 2.5f};
    const vm_value_t returnActive{.type = VM_VALUE_TYPE_BOOL, .b = true};
    vm_set_native_result(vm, native, 0, &returnCount);
    vm_set_native_result(vm, native, 1, &returnExtra);
    vm_set_native_result(vm, native, 2, &returnActive);
    const vm_value_t invalidResult{.type = VM_VALUE_TYPE_INT, .i32 = 99};
    vm_set_native_result(vm, native, 0x10000, &invalidResult);
}

struct CollectionReflectionResult {
    vm_native_h target{};
    bool valid{};
};

void triggerCollectionReflection(vm_t vm, vm_thread_h, vm_native_h, vm_uint16_t, vm_data_t data) {
    auto& result = *static_cast<CollectionReflectionResult*>(data);
    const auto* func = vm_reflect_native_func(vm, result.target);
    if (!func || func->param_count != 3) {
        return;
    }

    const auto& arrayType = func->params[0].type;
    const auto* array = arrayType.collection;
    const auto* map = array && array->value_type ? array->value_type->collection : nullptr;
    const auto* point = map && map->value_type ? map->value_type->structure : nullptr;

    const auto& mapType = func->params[1].type;
    const auto* mapOfArray = mapType.collection;
    const auto* arrayOfStruct = mapOfArray && mapOfArray->value_type ? mapOfArray->value_type->collection : nullptr;
    const auto* packet = arrayOfStruct && arrayOfStruct->value_type ? arrayOfStruct->value_type->structure : nullptr;

    const auto* packetType = func->params[2].type.structure;
    const auto* lookupType = packetType && packetType->field_count > 1 ? &packetType->fields[1].type : nullptr;
    const auto* lookupMap = lookupType ? lookupType->collection : nullptr;
    const auto* lookupArray = lookupMap && lookupMap->value_type ? lookupMap->value_type->collection : nullptr;
    const auto* returnMap = func->return_type ? func->return_type->collection : nullptr;
    const auto* returnArray = returnMap && returnMap->value_type ? returnMap->value_type->collection : nullptr;
    result.valid =
        array && array->kind == VM_REFLECT_COLLECTION_KIND_ARRAY && arrayType.primitive_type == VM_VALUE_TYPE_UNKNOWN && map &&
        map->kind == VM_REFLECT_COLLECTION_KIND_MAP && array->value_type && array->value_type->primitive_type == VM_VALUE_TYPE_STRING &&
        point && std::string_view(point->name) == "Point" && point->slot_count == 1 && mapOfArray &&
        mapOfArray->kind == VM_REFLECT_COLLECTION_KIND_MAP && mapType.primitive_type == VM_VALUE_TYPE_INT && arrayOfStruct &&
        arrayOfStruct->kind == VM_REFLECT_COLLECTION_KIND_ARRAY && packet && std::string_view(packet->name) == "Packet" &&
        packet->slot_count == 2 && packetType && std::string_view(packetType->name) == "Packet" && packetType->field_count == 2 &&
        packetType->slot_count == 2 && packetType->fields[0].slot_count == 1 && packetType->fields[0].type.collection &&
        packetType->fields[0].type.collection->kind == VM_REFLECT_COLLECTION_KIND_ARRAY && packetType->fields[1].slot_index == 1 &&
        packetType->fields[1].slot_count == 1 && lookupMap && lookupMap->kind == VM_REFLECT_COLLECTION_KIND_MAP && lookupArray &&
        lookupArray->kind == VM_REFLECT_COLLECTION_KIND_ARRAY && returnMap && returnMap->kind == VM_REFLECT_COLLECTION_KIND_MAP &&
        func->return_type->primitive_type == VM_VALUE_TYPE_FLOAT && returnArray && returnArray->kind == VM_REFLECT_COLLECTION_KIND_ARRAY &&
        returnArray->value_type && returnArray->value_type->structure == point && func->return_slot_count == 1 &&
        func->params[0].slot_index == 0 && func->params[0].slot_count == 1 && func->params[1].slot_index == 1 &&
        func->params[1].slot_count == 1 && func->params[2].slot_index == 2 && func->params[2].slot_count == 2;
}

void verifyNativeResult(vm_t vm, vm_thread_h, vm_native_h native, vm_uint16_t, vm_data_t data) {
    auto& result = *static_cast<ReflectionResult*>(data);
    result.returned = true;
    result.returnedValue = vm_get_native_arg(vm, native, 0).i32;
}

struct RuntimeLog {
    bool stackOverflow{};
};

void captureRuntimeLog(vm_t, vm_thread_h, vm_uint32_t, vm_utf8_t message, vm_data_t data) {
    if (std::string_view(message) == "Call Stack Overflow in thread") {
        static_cast<RuntimeLog*>(data)->stackOverflow = true;
    }
}

void captureCollectionResult(vm_t vm, vm_thread_h, vm_native_h native, vm_uint16_t, vm_data_t data) {
    static_cast<std::vector<vm_value_t>*>(data)->push_back(vm_get_native_arg(vm, native, 0));
}

void returnNonCanonicalTrue(vm_t vm, vm_thread_h, vm_native_h native, vm_uint16_t, vm_data_t) {
    const vm_value_t value{.type = VM_VALUE_TYPE_BOOL, .b = -1};
    vm_set_native_result(vm, native, 0, &value);
}

TEST(VM, ReflectsNestedNativeParameterAndReturnStructures) {
    constexpr char sourceText[] = "struct Inner { count: int; extra: float; }\n"
                                  "struct Outer { child: Inner; active: bool; }\n"
                                  "native inspect(prefix: int, value: Outer, active: bool): Outer;\n"
                                  "native verify(value: int);\n"
                                  "var value: Outer;\n"
                                  "value.child.count = 42;\n"
                                  "value.child.extra = 1.5;\n"
                                  "value.active = true;\n"
                                  "var result = inspect(7, value, false);\n"
                                  "verify(result.child.count);\n";
    adv_source_t source{"reflection.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;
    ReflectionResult reflection;
    vm_register_native(vm, "inspect", inspectNative, &reflection);
    vm_register_native(vm, "verify", verifyNativeResult, &reflection);

    const auto script = vm_load_script_from_memory(vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    const auto thread = vm_run_thread(vm, script);
    ASSERT_NE(thread.handle, 0);
    for (int i = 0; i < 4; ++i) {
        vm_tick(vm, 16);
    }

    EXPECT_TRUE(reflection.called);
    EXPECT_TRUE(reflection.valid);
    EXPECT_TRUE(reflection.returned);
    EXPECT_EQ(reflection.returnedValue, 1);
}

TEST(VM, ReflectsNestedArrayAndMapTypes) {
    constexpr char sourceText[] =
        "struct Point { x: int; }\n"
        "struct Packet { points: array Point; lookup: map string of array int; }\n"
        "native inspect(items: array map string of Point, keyed: map int of array Packet, packet: Packet): map float of array Point;\n"
        "native trigger();\n"
        "trigger();\n";
    adv_source_t source{"collection-reflection.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    CollectionReflectionResult result;
    result.target = vm_register_native(guard.vm, "inspect", nullptr, nullptr);
    ASSERT_NE(result.target.handle, 0);
    ASSERT_NE(vm_register_native(guard.vm, "trigger", triggerCollectionReflection, &result).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    const auto thread = vm_run_thread(guard.vm, script);
    ASSERT_NE(thread.handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    EXPECT_TRUE(result.valid);
}

TEST(VM, RejectsDynamicNativeReturnThatExceedsStackCapacity) {
    std::string sourceText = "struct Huge {\n";
    for (int i = 0; i < 255; ++i) {
        sourceText += "field" + std::to_string(i) + ": int;\n";
    }
    sourceText += "}\nvar items: array Huge;\nvar item = items get 0;\n";
    adv_source_t source{"overflow.adv", sourceText.data(), static_cast<adv_uint32_t>(sourceText.size())};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    RuntimeLog log;
    vm_set_logger(guard.vm, captureRuntimeLog, &log);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);

    const auto thread = vm_run_thread(guard.vm, script);
    ASSERT_NE(thread.handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    EXPECT_TRUE(log.stackOverflow);
}

TEST(VM, RunsCollectionBuiltins) {
    constexpr char sourceText[] = "native verifyBool(value: bool);\n"
                                  "native verifyInt(value: int);\n"
                                  "var items: array int;\n"
                                  "items set 1 of 22;\n"
                                  "verifyBool(items contains 0);\n"
                                  "verifyBool(items contains 22);\n"
                                  "verifyBool(items contains 1);\n"
                                  "verifyInt(items get 0);\n"
                                  "items set 0 of 11;\n"
                                  "verifyInt(items get 0);\n"
                                  "var valuesCopy = items copy;\n"
                                  "verifyBool(items contains 11);\n"
                                  "verifyBool(items contains 0);\n"
                                  "verifyInt(items length);\n"
                                  "verifyBool(items remove 0);\n"
                                  "verifyBool(items contains 22);\n"
                                  "verifyBool(items contains 11);\n"
                                  "verifyInt(items length);\n"
                                  "verifyInt(items get 0);\n"
                                  "verifyBool(items remove 0);\n"
                                  "verifyBool(valuesCopy contains 11);\n"
                                  "verifyInt(valuesCopy length);\n"
                                  "verifyInt(items length);\n"
                                  "verifyInt(valuesCopy get 1);\n"
                                  "var valuesCopy2 = valuesCopy copy;\n"
                                  "verifyInt(valuesCopy2 length);\n"
                                  "valuesCopy clear;\n"
                                  "verifyInt(valuesCopy length);\n"
                                  "verifyInt(valuesCopy2 length);\n"
                                  "var entries: map string of int;\n"
                                  "entries set \"key\" of 33;\n"
                                  "var entriesCopy = entries copy;\n"
                                  "verifyBool(entries contains \"key\");\n"
                                  "verifyInt(entries length);\n"
                                  "verifyBool(entries remove \"key\");\n"
                                  "verifyBool(entries contains \"key\");\n"
                                  "verifyInt(entries length);\n"
                                  "verifyBool(entriesCopy contains \"key\");\n"
                                  "verifyInt(entriesCopy get \"key\");\n"
                                  "entries set \"other\" of 44;\n"
                                  "entries clear;\n"
                                  "verifyInt(entries length);\n"
                                  "verifyBool(entriesCopy remove \"missing\");\n"
                                  "verifyInt(entriesCopy length);\n";
    adv_source_t source{"collections.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyBool", captureCollectionResult, &results).handle, 0);
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    const auto thread = vm_run_thread(guard.vm, script);
    ASSERT_NE(thread.handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    ASSERT_EQ(results.size(), 31u);
    const std::vector<std::pair<vm_value_type_t, vm_sint32_t>> expected = {
        {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 0}, {VM_VALUE_TYPE_INT, 0},  {VM_VALUE_TYPE_INT, 11},
        {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 0}, {VM_VALUE_TYPE_INT, 2},  {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 1},
        {VM_VALUE_TYPE_BOOL, 0}, {VM_VALUE_TYPE_INT, 1},  {VM_VALUE_TYPE_INT, 22}, {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 1},
        {VM_VALUE_TYPE_INT, 2},  {VM_VALUE_TYPE_INT, 0},  {VM_VALUE_TYPE_INT, 22}, {VM_VALUE_TYPE_INT, 2},  {VM_VALUE_TYPE_INT, 0},
        {VM_VALUE_TYPE_INT, 2},  {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_INT, 1},  {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_BOOL, 0},
        {VM_VALUE_TYPE_INT, 0},  {VM_VALUE_TYPE_BOOL, 1}, {VM_VALUE_TYPE_INT, 33}, {VM_VALUE_TYPE_INT, 0},  {VM_VALUE_TYPE_BOOL, 0},
        {VM_VALUE_TYPE_INT, 1}};
    for (size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(results[i].type, expected[i].first) << "result index " << i;
        if (results[i].type == VM_VALUE_TYPE_BOOL) {
            EXPECT_EQ(results[i].b, expected[i].second != 0) << "result index " << i;
        } else {
            EXPECT_EQ(results[i].i32, expected[i].second) << "result index " << i;
        }
    }
}

TEST(VM, ContainsMatchesAllStructureSlotsAndMapKeys) {
    constexpr char sourceText[] = "struct Item { number: int; text: string; }\n"
                                  "native verifyBool(value: bool);\n"
                                  "var items: array Item;\n"
                                  "var item: Item;\n"
                                  "item.number = 1;\n"
                                  "item.text = \"hello\";\n"
                                  "verifyBool(items contains item);\n"
                                  "items set 0 of item;\n"
                                  "item.text = \"hel\" + \"lo\";\n"
                                  "verifyBool(items contains item);\n"
                                  "item.text = \"different\";\n"
                                  "verifyBool(items contains item);\n"
                                  "item.number = 2;\n"
                                  "item.text = \"hello\";\n"
                                  "verifyBool(items contains item);\n"
                                  "items set 1 of item;\n"
                                  "verifyBool(items contains item);\n"
                                  "var entries: map string of Item;\n"
                                  "entries set \"key\" of item;\n"
                                  "verifyBool(entries contains \"key\");\n"
                                  "verifyBool(entries contains \"missing\");\n"
                                  "var nested: array int;\n"
                                  "var other: array int;\n"
                                  "var arrays: array array int;\n"
                                  "arrays set 0 of nested;\n"
                                  "verifyBool(arrays contains nested);\n"
                                  "verifyBool(arrays contains other);\n"
                                  "verifyBool(items contains item);\n";
    adv_source_t source{"contains.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyBool", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    const bool expected[] = {false, true, false, false, true, true, false, true, false, true};
    ASSERT_EQ(results.size(), std::size(expected));
    for (size_t i = 0; i < results.size(); ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_BOOL) << i;
        EXPECT_EQ(results[i].b != 0, expected[i]) << i;
    }
}

TEST(VM, ContainsAcceptsExplicitItemSlotCount) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto items = vm_value_new_array(guard.vm, 2);
    const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t item[] = {{.type = VM_VALUE_TYPE_INT, .i32 = 4}, {.type = VM_VALUE_TYPE_INT, .i32 = 7}};
    const vm_value_t different[] = {{.type = VM_VALUE_TYPE_INT, .i32 = 4}, {.type = VM_VALUE_TYPE_INT, .i32 = 8}};
    ASSERT_EQ(vm_value_collection_set(guard.vm, &items, &index, item, 2), 2);
    EXPECT_TRUE(vm_value_collection_contains(guard.vm, &items, item, 2));
    EXPECT_FALSE(vm_value_collection_contains(guard.vm, &items, different, 2));
    EXPECT_FALSE(vm_value_collection_contains(guard.vm, &items, item, 1));
    EXPECT_FALSE(vm_value_collection_contains(guard.vm, &items, item, 0));
}

TEST(VM, PreservesNestedCollectionItems) {
    constexpr char sourceText[] = "struct Point { x: int; }\n"
                                  "native verifyInt(value: int);\n"
                                  "var point: Point;\n"
                                  "point.x = 7;\n"
                                  "var points: map string of Point;\n"
                                  "points set \"first\" of point;\n"
                                  "var items: array map string of Point;\n"
                                  "items set 0 of points;\n"
                                  "verifyInt(items length);\n"
                                  "var copiedPoints = items get 0;\n"
                                  "verifyInt(copiedPoints length);\n"
                                  "var copiedPoint = copiedPoints get \"first\";\n"
                                  "verifyInt(copiedPoint.x);\n";
    adv_source_t source{"nested-collections.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    ASSERT_EQ(results.size(), 3u);
    EXPECT_EQ(results[0].i32, 1);
    EXPECT_EQ(results[1].i32, 1);
    EXPECT_EQ(results[2].i32, 7);
}

TEST(VM, RunsMapKeysAndValuesBuiltins) {
    constexpr char sourceText[] = "struct Point { x: int; y: int; }\n"
                                  "native verifyInt(value: int);\n"
                                  "var entries: map int of Point;\n"
                                  "var point: Point;\n"
                                  "point.x = 11; point.y = 22;\n"
                                  "entries set 7 of point;\n"
                                  "var item_keys = entries keys;\n"
                                  "var item_values = entries values;\n"
                                  "entries clear;\n"
                                  "verifyInt(item_keys length);\n"
                                  "verifyInt(item_values length);\n"
                                  "verifyInt(item_keys get 0);\n"
                                  "var copied: Point = item_values get 0;\n"
                                  "verifyInt(copied.x);\n"
                                  "verifyInt(copied.y);\n"
                                  "var nested: array int;\n"
                                  "nested set 0 of 99;\n"
                                  "var nested_map: map string of array int;\n"
                                  "nested_map set \"key\" of nested;\n"
                                  "var nested_values = nested_map values;\n"
                                  "var result_array = nested_values get 0;\n"
                                  "verifyInt(result_array get 0);\n";
    adv_source_t source{"map-items.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }
    ASSERT_EQ(results.size(), 6u);
    const vm_sint32_t expected[] = {1, 1, 7, 11, 22, 99};
    for (size_t i = 0; i < results.size(); ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_INT);
        EXPECT_EQ(results[i].i32, expected[i]);
    }
}

TEST(VM, RunsArraySortBuiltin) {
    constexpr char sourceText[] = "native verifyInt(value: int);\n"
                                  "native verifyBool(value: bool);\n"
                                  "native nonCanonicalTrue(): bool;\n"
                                  "struct Record { flag: bool; number: int; }\n"
                                  "var numbers: array int;\n"
                                  "numbers set 0 of 10;\n"
                                  "numbers set 1 of -1;\n"
                                  "numbers set 2 of 2;\n"
                                  "numbers sort;\n"
                                  "verifyInt(numbers get 0);\n"
                                  "verifyInt(numbers get 1);\n"
                                  "verifyInt(numbers get 2);\n"
                                  "var flags: array bool;\n"
                                  "flags set 0 of true; flags set 1 of false; flags set 2 of nonCanonicalTrue();\n"
                                  "flags sort;\n"
                                  "verifyBool(flags get 0); verifyBool(flags get 1); verifyBool(flags get 2);\n"
                                  "var a: Record; var b: Record; var c: Record;\n"
                                  "a.flag = true; a.number = 1; b.number = 2; c.number = 1;\n"
                                  "var records: array Record;\n"
                                  "records set 0 of a; records set 1 of b; records set 2 of c;\n"
                                  "records sort;\n"
                                  "var first = records get 0; var second = records get 1; var third = records get 2;\n"
                                  "verifyInt(first.number); verifyInt(second.number); verifyInt(third.number);\n"
                                  "verifyBool(third.flag);\n"
                                  "var noncanonical = nonCanonicalTrue();\n"
                                  "verifyBool(false < noncanonical and noncanonical > false and noncanonical == true);\n"
                                  "verifyBool(noncanonical <= true and noncanonical >= true and not (noncanonical < true));\n";
    adv_source_t source{"array-sort.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    ASSERT_NE(vm_register_native(guard.vm, "verifyBool", captureCollectionResult, &results).handle, 0);
    ASSERT_NE(vm_register_native(guard.vm, "nonCanonicalTrue", returnNonCanonicalTrue, nullptr).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    ASSERT_EQ(results.size(), 12u);
    const vm_sint32_t expected[] = {-1, 2, 10};
    for (size_t i = 0; i < 3; ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_INT);
        EXPECT_EQ(results[i].i32, expected[i]);
    }
    for (size_t i = 3; i < 6; ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_BOOL);
        EXPECT_EQ(results[i].b != 0, i != 3);
    }
    const vm_sint32_t expectedRecords[] = {1, 2, 1};
    for (size_t i = 0; i < 3; ++i) {
        EXPECT_EQ(results[i + 6].type, VM_VALUE_TYPE_INT);
        EXPECT_EQ(results[i + 6].i32, expectedRecords[i]);
    }
    for (size_t i = 9; i < results.size(); ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_BOOL);
        EXPECT_TRUE(results[i].b);
    }
}

TEST(VM, RunsArrayReverseBuiltin) {
    constexpr char sourceText[] = "native verifyInt(value: int);\n"
                                  "struct Pair { first: int; second: int; }\n"
                                  "var numbers: array int;\n"
                                  "numbers set 0 of 1; numbers set 1 of 2; numbers set 2 of 3;\n"
                                  "numbers reverse;\n"
                                  "verifyInt(numbers get 0); verifyInt(numbers get 1); verifyInt(numbers get 2);\n"
                                  "var pairs: array Pair;\n"
                                  "var a: Pair; var b: Pair; var c: Pair;\n"
                                  "a.first = 1; a.second = 10;\n"
                                  "b.first = 2; b.second = 20;\n"
                                  "c.first = 3; c.second = 30;\n"
                                  "pairs set 0 of a; pairs set 1 of b; pairs set 2 of c;\n"
                                  "pairs reverse;\n"
                                  "var first = pairs get 0; var middle = pairs get 1; var last = pairs get 2;\n"
                                  "verifyInt(first.first); verifyInt(first.second);\n"
                                  "verifyInt(middle.first); verifyInt(middle.second);\n"
                                  "verifyInt(last.first); verifyInt(last.second);\n";
    adv_source_t source{"array-reverse.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    const vm_sint32_t expected[] = {3, 2, 1, 3, 30, 2, 20, 1, 10};
    ASSERT_EQ(results.size(), std::size(expected));
    for (size_t i = 0; i < results.size(); ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_INT);
        EXPECT_EQ(results[i].i32, expected[i]) << "result index " << i;
    }
}

TEST(VM, RunsArrayLowerboundAndUpperboundBuiltins) {
    constexpr char sourceText[] = "native verifyInt(value: int);\n"
                                  "struct Point { x: int; y: int; }\n"
                                  "var numbers: array int;\n"
                                  "numbers set 0 of 1; numbers set 1 of 2; numbers set 2 of 2; numbers set 3 of 4;\n"
                                  "numbers sort;\n"
                                  "verifyInt(numbers lowerbound 2);\n"
                                  "verifyInt(numbers upperbound 2);\n"
                                  "verifyInt(numbers lowerbound 3);\n"
                                  "verifyInt(numbers upperbound 3);\n"
                                  "verifyInt(numbers lowerbound 0);\n"
                                  "verifyInt(numbers upperbound 9);\n"
                                  "var flags: array bool;\n"
                                  "flags set 0 of true; flags set 1 of false; flags sort;\n"
                                  "verifyInt(flags lowerbound false);\n"
                                  "verifyInt(flags upperbound false);\n"
                                  "verifyInt(flags lowerbound true);\n"
                                  "verifyInt(flags upperbound true);\n"
                                  "var points: array Point;\n"
                                  "var first: Point; var second: Point; var third: Point; var target: Point;\n"
                                  "first.x = 2; first.y = 0;\n"
                                  "second.x = 1; second.y = 9;\n"
                                  "third.x = 1; third.y = 3;\n"
                                  "target.x = 1; target.y = 9;\n"
                                  "points set 0 of first; points set 1 of second; points set 2 of third;\n"
                                  "points sort;\n"
                                  "verifyInt(points lowerbound target);\n"
                                  "verifyInt(points upperbound target);\n"
                                  "target.y = 4;\n"
                                  "verifyInt(points lowerbound target);\n"
                                  "verifyInt(points upperbound target);\n";
    adv_source_t source{"array-bounds.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_value_t> results;
    ASSERT_NE(vm_register_native(guard.vm, "verifyInt", captureCollectionResult, &results).handle, 0);
    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(guard.vm, script).handle, 0);
    while (vm_tick(guard.vm, 16)) {
    }

    const vm_sint32_t expected[] = {1, 3, 3, 3, 0, 4, 0, 1, 1, 2, 1, 2, 1, 1};
    ASSERT_EQ(results.size(), std::size(expected));
    for (size_t i = 0; i < results.size(); ++i) {
        EXPECT_EQ(results[i].type, VM_VALUE_TYPE_INT);
        EXPECT_EQ(results[i].i32, expected[i]) << "result index " << i;
    }
}

TEST(VM, PublicMapKeysAndValuesCreateArraySnapshots) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;
    const vm_value_t index0{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const auto emptyMap = vm_value_new_map(vm, 2);
    const auto emptyKeys = vm_value_map_keys(vm, &emptyMap);
    const auto emptyValues = vm_value_map_values(vm, &emptyMap);
    ASSERT_EQ(emptyKeys.type, VM_VALUE_TYPE_ARRAY);
    ASSERT_EQ(emptyValues.type, VM_VALUE_TYPE_ARRAY);
    EXPECT_EQ(vm_value_collection_length(vm, &emptyKeys), 0);
    EXPECT_EQ(vm_value_collection_length(vm, &emptyValues), 0);

    EXPECT_EQ(vm_value_map_keys(nullptr, &emptyMap).type, VM_VALUE_TYPE_UNKNOWN);
    EXPECT_EQ(vm_value_map_values(vm, nullptr).type, VM_VALUE_TYPE_UNKNOWN);
    EXPECT_EQ(vm_value_map_keys(vm, &emptyKeys).type, VM_VALUE_TYPE_UNKNOWN);
    auto invalidMap = emptyMap;
    invalidMap.map.handle = 0xFFFFFFFF;
    EXPECT_EQ(vm_value_map_values(vm, &invalidMap).type, VM_VALUE_TYPE_UNKNOWN);
    invalidMap.map.handle = emptyKeys.arr.handle;
    EXPECT_EQ(vm_value_map_keys(vm, &invalidMap).type, VM_VALUE_TYPE_UNKNOWN);
    EXPECT_EQ(vm_value_map_values(vm, &invalidMap).type, VM_VALUE_TYPE_UNKNOWN);

    const auto zeroSlotMap = vm_value_new_map(vm, 0);
    const vm_value_t placeholder{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    EXPECT_EQ(vm_value_collection_set(vm, &zeroSlotMap, &index0, &placeholder, 0), 0);
    ASSERT_EQ(vm_value_collection_length(vm, &zeroSlotMap), 1);
    EXPECT_EQ(vm_value_map_keys(vm, &zeroSlotMap).type, VM_VALUE_TYPE_ARRAY);
    EXPECT_EQ(vm_value_map_values(vm, &zeroSlotMap).type, VM_VALUE_TYPE_UNKNOWN);

    for (const vm_uint16_t slots : {vm_uint16_t{1}, vm_uint16_t{17}, vm_uint16_t{33}, vm_uint16_t{65}}) {
        auto map = vm_value_new_map(vm, slots);
        ASSERT_EQ(map.type, VM_VALUE_TYPE_MAP);
        for (vm_sint32_t i = 0; i < 2; ++i) {
            const vm_value_t key{.type = VM_VALUE_TYPE_INT, .i32 = i + 10};
            std::vector<vm_value_t> value(slots, vm_value_t{.type = VM_VALUE_TYPE_INT, .i32 = i + 100});
            ASSERT_EQ(vm_value_collection_set(vm, &map, &key, value.data(), slots), slots);
        }
        const auto keys = vm_value_map_keys(vm, &map);
        const auto values = vm_value_map_values(vm, &map);
        ASSERT_EQ(keys.type, VM_VALUE_TYPE_ARRAY);
        ASSERT_EQ(values.type, VM_VALUE_TYPE_ARRAY);
        EXPECT_EQ(vm_value_collection_length(vm, &keys), 2);
        EXPECT_EQ(vm_value_collection_length(vm, &values), 2);
        vm_value_collection_clear(vm, &map);
        bool seenKeys[2]{};
        bool seenValues[2]{};
        for (vm_sint32_t i = 0; i < 2; ++i) {
            const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
            vm_value_t key{};
            ASSERT_EQ(vm_value_collection_get(vm, &keys, &index, &key, 1), 1);
            ASSERT_EQ(key.type, VM_VALUE_TYPE_INT);
            ASSERT_GE(key.i32, 10);
            ASSERT_LE(key.i32, 11);
            seenKeys[key.i32 - 10] = true;
            std::vector<vm_value_t> value(slots);
            ASSERT_EQ(vm_value_collection_get(vm, &values, &index, value.data(), slots), slots);
            ASSERT_EQ(value[0].type, VM_VALUE_TYPE_INT);
            ASSERT_GE(value[0].i32, 100);
            ASSERT_LE(value[0].i32, 101);
            seenValues[value[0].i32 - 100] = true;
            for (const auto& slot : value) {
                EXPECT_EQ(slot.type, VM_VALUE_TYPE_INT);
                EXPECT_EQ(slot.i32, value[0].i32);
            }
        }
        EXPECT_TRUE(seenKeys[0] && seenKeys[1]);
        EXPECT_TRUE(seenValues[0] && seenValues[1]);
    }

    const auto nested = vm_value_new_array(vm, 1);
    const auto map = vm_value_new_map(vm, 1);
    ASSERT_EQ(vm_value_collection_set(vm, &map, &index0, &nested, 1), 1);
    const auto values = vm_value_map_values(vm, &map);
    vm_value_t copied{};
    ASSERT_EQ(vm_value_collection_get(vm, &values, &index0, &copied, 1), 1);
    ASSERT_EQ(copied.type, VM_VALUE_TYPE_ARRAY);
    EXPECT_EQ(copied.arr.handle, nested.arr.handle);
}

TEST(VM, PublicCollectionApiSlicesArraysAndValidatesItemBuffers) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;

    auto array = vm_value_new_array(vm, 2);
    ASSERT_EQ(array.type, VM_VALUE_TYPE_ARRAY);

    const vm_value_t firstKey{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    EXPECT_EQ(vm_value_collection_set(vm, &array, &firstKey, &firstKey, 1), 0);

    for (vm_sint32_t index = 0; index < 3; ++index) {
        const vm_value_t key{.type = VM_VALUE_TYPE_INT, .i32 = index};
        vm_value_t item[2]{};
        item[0].type = VM_VALUE_TYPE_INT;
        item[0].i32 = index + 10;
        item[1].type = VM_VALUE_TYPE_INT;
        item[1].i32 = index + 20;
        EXPECT_EQ(vm_value_collection_set(vm, &array, &key, item, 2), 2);
    }

    vm_value_t slice = vm_value_array_slice(vm, &array, 1, 2);
    ASSERT_EQ(slice.type, VM_VALUE_TYPE_ARRAY);
    EXPECT_EQ(vm_value_collection_length(vm, &slice), 2);

    vm_value_t output[2]{};
    output[0].type = VM_VALUE_TYPE_INT;
    output[0].i32 = 99;
    EXPECT_EQ(vm_value_collection_get(vm, &slice, &firstKey, output, 1), 0);
    EXPECT_EQ(output[0].i32, 99);
    EXPECT_EQ(vm_value_collection_get(vm, &slice, &firstKey, output, 2), 2);
    EXPECT_EQ(output[0].i32, 11);
    EXPECT_EQ(output[1].i32, 21);

    const vm_value_t sourceKey{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    EXPECT_TRUE(vm_value_collection_remove(vm, &array, &sourceKey));
    EXPECT_EQ(vm_value_collection_get(vm, &array, &sourceKey, output, 2), 0);
    EXPECT_EQ(vm_value_collection_get(vm, &slice, &firstKey, output, 2), 2);
    EXPECT_EQ(output[0].i32, 11);

    const vm_value_t missingKey{.type = VM_VALUE_TYPE_INT, .i32 = 3};
    EXPECT_EQ(vm_value_collection_get(vm, &array, &missingKey, output, 2), 0);

    auto invalidArray = array;
    invalidArray.arr.handle = 0xFFFFFFFF;
    EXPECT_EQ(vm_value_collection_get(vm, &invalidArray, &firstKey, output, 2), 0);
    EXPECT_EQ(vm_value_collection_set(vm, &invalidArray, &firstKey, output, 2), 0);
    EXPECT_EQ(vm_value_collection_copy(vm, &invalidArray).type, VM_VALUE_TYPE_UNKNOWN);

    const auto emptySlice = vm_value_array_slice(vm, &array, 2, 0);
    ASSERT_EQ(emptySlice.type, VM_VALUE_TYPE_ARRAY);
    EXPECT_EQ(vm_value_collection_length(vm, &emptySlice), 0);
    EXPECT_EQ(vm_value_array_slice(vm, &array, 2, 2).type, VM_VALUE_TYPE_ARRAY);

    const auto map = vm_value_new_map(vm, 1);
    ASSERT_EQ(map.type, VM_VALUE_TYPE_MAP);
    EXPECT_EQ(vm_value_array_slice(vm, &map, 0, 0).type, VM_VALUE_TYPE_UNKNOWN);
    EXPECT_EQ(vm_value_new_map(vm, 257).type, VM_VALUE_TYPE_UNKNOWN);

    const vm_value_t mapKeyA{.type = VM_VALUE_TYPE_INT, .i32 = 7};
    const vm_value_t mapKeyB{.type = VM_VALUE_TYPE_INT, .i32 = 9};
    const vm_value_t mapValueA[2] = {{.type = VM_VALUE_TYPE_INT, .i32 = 70}, {.type = VM_VALUE_TYPE_INT, .i32 = 700}};
    const vm_value_t mapValueB[2] = {{.type = VM_VALUE_TYPE_INT, .i32 = 90}, {.type = VM_VALUE_TYPE_INT, .i32 = 900}};
    auto wideMap = vm_value_new_map(vm, 2);
    ASSERT_EQ(wideMap.type, VM_VALUE_TYPE_MAP);
    ASSERT_EQ(vm_value_collection_set(vm, &wideMap, &mapKeyA, mapValueA, 2), 2);
    ASSERT_EQ(vm_value_collection_set(vm, &wideMap, &mapKeyB, mapValueB, 2), 2);

    vm_value_t mapKeys[2] = {{.type = VM_VALUE_TYPE_INT, .i32 = -1}, {.type = VM_VALUE_TYPE_INT, .i32 = -1}};
    EXPECT_EQ(vm_value_map_copy_keys(vm, &wideMap, mapKeys, 1), 0);
    EXPECT_EQ(mapKeys[0].i32, -1);
    EXPECT_EQ(vm_value_map_copy_keys(vm, &wideMap, mapKeys, 2), 2);
    for (const auto& mapKey : mapKeys) {
        vm_value_t mapValue[2]{};
        ASSERT_EQ(vm_value_collection_get(vm, &wideMap, &mapKey, mapValue, 2), 2);
        EXPECT_EQ(mapValue[1].i32, mapValue[0].i32 * 10);
    }
}

TEST(VM, PublicArraySortOrdersValuesAndRejectsUnsupportedSlots) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;

    auto integers = vm_value_new_array(vm, 1);
    const vm_sint32_t numbers[] = {10, -1, 2};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t value{.type = VM_VALUE_TYPE_INT, .i32 = numbers[i]};
        ASSERT_EQ(vm_value_collection_set(vm, &integers, &index, &value, 1), 1);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &integers));
    const vm_sint32_t sortedNumbers[] = {-1, 2, 10};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        vm_value_t value{};
        ASSERT_EQ(vm_value_collection_get(vm, &integers, &index, &value, 1), 1);
        EXPECT_EQ(value.i32, sortedNumbers[i]);
    }

    auto floats = vm_value_new_array(vm, 1);
    const vm_float32_t floatValues[] = {std::numeric_limits<vm_float32_t>::quiet_NaN(), 2.0f, -1.0f};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t value{.type = VM_VALUE_TYPE_FLOAT, .f32 = floatValues[i]};
        ASSERT_EQ(vm_value_collection_set(vm, &floats, &index, &value, 1), 1);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &floats));
    vm_value_t floatValue{};
    const vm_value_t floatIndex0{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    ASSERT_EQ(vm_value_collection_get(vm, &floats, &floatIndex0, &floatValue, 1), 1);
    EXPECT_EQ(floatValue.f32, -1.0f);
    const vm_value_t floatIndex1{.type = VM_VALUE_TYPE_INT, .i32 = 1};
    ASSERT_EQ(vm_value_collection_get(vm, &floats, &floatIndex1, &floatValue, 1), 1);
    EXPECT_EQ(floatValue.f32, 2.0f);
    const vm_value_t floatIndex2{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    ASSERT_EQ(vm_value_collection_get(vm, &floats, &floatIndex2, &floatValue, 1), 1);
    EXPECT_TRUE(std::isnan(floatValue.f32));

    auto strings = vm_value_new_array(vm, 1);
    const char* textValues[] = {"pear", "apple", "orange"};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t value{.type = VM_VALUE_TYPE_STRING, .str = vm_intern_string(vm, textValues[i])};
        ASSERT_NE(value.str.handle, 0);
        ASSERT_EQ(vm_value_collection_set(vm, &strings, &index, &value, 1), 1);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &strings));
    const char* sortedTextValues[] = {"apple", "orange", "pear"};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        vm_value_t value{};
        ASSERT_EQ(vm_value_collection_get(vm, &strings, &index, &value, 1), 1);
        EXPECT_STREQ(vm_get_string(vm, value.str, nullptr), sortedTextValues[i]);
    }

    auto structures = vm_value_new_array(vm, 2);
    const vm_sint32_t structureValues[][2] = {{2, 0}, {1, 9}, {1, 3}};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t value[] = {
            {.type = VM_VALUE_TYPE_INT, .i32 = structureValues[i][0]}, {.type = VM_VALUE_TYPE_INT, .i32 = structureValues[i][1]}};
        ASSERT_EQ(vm_value_collection_set(vm, &structures, &index, value, 2), 2);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &structures));
    const vm_sint32_t sortedStructureValues[][2] = {{1, 3}, {1, 9}, {2, 0}};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        vm_value_t value[2]{};
        ASSERT_EQ(vm_value_collection_get(vm, &structures, &index, value, 2), 2);
        EXPECT_EQ(value[0].i32, sortedStructureValues[i][0]);
        EXPECT_EQ(value[1].i32, sortedStructureValues[i][1]);
    }

    auto sparse = vm_value_new_array(vm, 1);
    const vm_value_t sparseIndex0{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t sparseIndex2{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    const vm_value_t sparseValue0{.type = VM_VALUE_TYPE_INT, .i32 = 9};
    const vm_value_t sparseValue2{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    ASSERT_EQ(vm_value_collection_set(vm, &sparse, &sparseIndex0, &sparseValue0, 1), 1);
    ASSERT_EQ(vm_value_collection_set(vm, &sparse, &sparseIndex2, &sparseValue2, 1), 1);
    ASSERT_TRUE(vm_value_array_sort(vm, &sparse));
    const vm_value_t index0{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t index1{.type = VM_VALUE_TYPE_INT, .i32 = 1};
    const vm_value_t index2{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    EXPECT_TRUE(vm_value_collection_contains(vm, &sparse, &index0, 1));
    EXPECT_FALSE(vm_value_collection_contains(vm, &sparse, &index1, 1));
    EXPECT_TRUE(vm_value_collection_contains(vm, &sparse, &index2, 1));
    vm_value_t sparseValue{};
    ASSERT_EQ(vm_value_collection_get(vm, &sparse, &index1, &sparseValue, 1), 1);
    EXPECT_EQ(sparseValue.i32, 2);
    ASSERT_EQ(vm_value_collection_get(vm, &sparse, &index2, &sparseValue, 1), 1);
    EXPECT_EQ(sparseValue.i32, 9);

    auto booleans = vm_value_new_array(vm, 1);
    const vm_value_t boolValue0{.type = VM_VALUE_TYPE_BOOL, .b = -2};
    const vm_value_t boolValue1{.type = VM_VALUE_TYPE_BOOL, .b = false};
    ASSERT_EQ(vm_value_collection_set(vm, &booleans, &index0, &boolValue0, 1), 1);
    ASSERT_EQ(vm_value_collection_set(vm, &booleans, &index1, &boolValue1, 1), 1);
    ASSERT_TRUE(vm_value_array_sort(vm, &booleans));
    vm_value_t sortedBool{};
    ASSERT_EQ(vm_value_collection_get(vm, &booleans, &index0, &sortedBool, 1), 1);
    EXPECT_EQ(sortedBool.type, VM_VALUE_TYPE_BOOL);
    EXPECT_FALSE(sortedBool.b);
    ASSERT_EQ(vm_value_collection_get(vm, &booleans, &index1, &sortedBool, 1), 1);
    EXPECT_EQ(sortedBool.b, 1);

    auto booleanKeys = vm_value_new_map(vm, 1);
    const vm_value_t canonicalTrue{.type = VM_VALUE_TYPE_BOOL, .b = true};
    ASSERT_EQ(vm_value_collection_set(vm, &booleanKeys, &boolValue0, &sparseValue0, 1), 1);
    EXPECT_TRUE(vm_value_collection_contains(vm, &booleanKeys, &canonicalTrue, 1));
    EXPECT_FALSE(vm_value_collection_contains(vm, &booleanKeys, &canonicalTrue, 0));
    ASSERT_EQ(vm_value_collection_get(vm, &booleanKeys, &canonicalTrue, &sortedBool, 1), 1);
    EXPECT_EQ(sortedBool.i32, sparseValue0.i32);

    auto nested = vm_value_new_array(vm, 1);
    auto arrays = vm_value_new_array(vm, 1);
    const vm_value_t nestedValue{.type = VM_VALUE_TYPE_ARRAY, .arr = nested.arr};
    ASSERT_EQ(vm_value_collection_set(vm, &arrays, &index0, &nestedValue, 1), 1);
    EXPECT_FALSE(vm_value_array_sort(vm, &arrays));
    const auto emptyArray = vm_value_new_array(vm, 1);
    EXPECT_TRUE(vm_value_array_sort(vm, &emptyArray));

    auto invalidArray = integers;
    invalidArray.arr.handle = 0xFFFFFFFF;
    EXPECT_FALSE(vm_value_array_sort(vm, &invalidArray));
    const auto map = vm_value_new_map(vm, 1);
    EXPECT_FALSE(vm_value_array_sort(vm, &map));
}

TEST(VM, PublicArrayReversePreservesItemsAndSparseSlots) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;

    auto array = vm_value_new_array(vm, 2);
    const vm_sint32_t values[][2] = {{1, 10}, {2, 20}, {3, 30}};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t item[] = {{.type = VM_VALUE_TYPE_INT, .i32 = values[i][0]}, {.type = VM_VALUE_TYPE_INT, .i32 = values[i][1]}};
        ASSERT_EQ(vm_value_collection_set(vm, &array, &index, item, 2), 2);
    }
    ASSERT_TRUE(vm_value_array_reverse(vm, &array));
    const vm_sint32_t reversed[][2] = {{3, 30}, {2, 20}, {1, 10}};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        vm_value_t item[2]{};
        ASSERT_EQ(vm_value_collection_get(vm, &array, &index, item, 2), 2);
        EXPECT_EQ(item[0].i32, reversed[i][0]);
        EXPECT_EQ(item[1].i32, reversed[i][1]);
    }

    auto sparse = vm_value_new_array(vm, 1);
    const vm_value_t index0{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t index1{.type = VM_VALUE_TYPE_INT, .i32 = 1};
    const vm_value_t index2{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    const vm_value_t first{.type = VM_VALUE_TYPE_INT, .i32 = 7};
    const vm_value_t last{.type = VM_VALUE_TYPE_INT, .i32 = 9};
    ASSERT_EQ(vm_value_collection_set(vm, &sparse, &index0, &first, 1), 1);
    ASSERT_EQ(vm_value_collection_set(vm, &sparse, &index2, &last, 1), 1);
    ASSERT_TRUE(vm_value_array_reverse(vm, &sparse));
    vm_value_t item{};
    ASSERT_EQ(vm_value_collection_get(vm, &sparse, &index0, &item, 1), 1);
    EXPECT_EQ(item.i32, 9);
    EXPECT_EQ(vm_value_collection_length(vm, &sparse), 3);
    ASSERT_EQ(vm_value_collection_get(vm, &sparse, &index2, &item, 1), 1);
    EXPECT_EQ(item.i32, 7);

    auto nestedFirst = vm_value_new_array(vm, 1);
    auto nestedLast = vm_value_new_array(vm, 1);
    auto nested = vm_value_new_array(vm, 1);
    const vm_value_t nestedFirstValue{.type = VM_VALUE_TYPE_ARRAY, .arr = nestedFirst.arr};
    const vm_value_t nestedLastValue{.type = VM_VALUE_TYPE_ARRAY, .arr = nestedLast.arr};
    ASSERT_EQ(vm_value_collection_set(vm, &nested, &index0, &nestedFirstValue, 1), 1);
    ASSERT_EQ(vm_value_collection_set(vm, &nested, &index1, &nestedLastValue, 1), 1);
    ASSERT_TRUE(vm_value_array_reverse(vm, &nested));
    ASSERT_EQ(vm_value_collection_get(vm, &nested, &index0, &item, 1), 1);
    EXPECT_EQ(item.arr.handle, nestedLast.arr.handle);
    ASSERT_EQ(vm_value_collection_get(vm, &nested, &index1, &item, 1), 1);
    EXPECT_EQ(item.arr.handle, nestedFirst.arr.handle);

    const auto empty = vm_value_new_array(vm, 0);
    EXPECT_TRUE(vm_value_array_reverse(vm, &empty));
    auto invalidArray = array;
    invalidArray.arr.handle = 0xFFFFFFFF;
    EXPECT_FALSE(vm_value_array_reverse(vm, &invalidArray));
    const auto map = vm_value_new_map(vm, 1);
    EXPECT_FALSE(vm_value_array_reverse(vm, &map));
}

TEST(VM, PublicArrayBoundsReturnInsertionPositions) {
    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    const auto vm = guard.vm;

    auto array = vm_value_new_array(vm, 1);
    const vm_sint32_t values[] = {4, 2, 2, 1};
    for (vm_sint32_t i = 0; i < 4; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t value{.type = VM_VALUE_TYPE_INT, .i32 = values[i]};
        ASSERT_EQ(vm_value_collection_set(vm, &array, &index, &value, 1), 1);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &array));

    const vm_value_t two{.type = VM_VALUE_TYPE_INT, .i32 = 2};
    const vm_value_t three{.type = VM_VALUE_TYPE_INT, .i32 = 3};
    const vm_value_t zero{.type = VM_VALUE_TYPE_INT, .i32 = 0};
    const vm_value_t nine{.type = VM_VALUE_TYPE_INT, .i32 = 9};
    EXPECT_EQ(vm_value_array_lowerbound(vm, &array, &two, 1), 1);
    EXPECT_EQ(vm_value_array_upperbound(vm, &array, &two, 1), 3);
    EXPECT_EQ(vm_value_array_lowerbound(vm, &array, &three, 1), 3);
    EXPECT_EQ(vm_value_array_upperbound(vm, &array, &three, 1), 3);
    EXPECT_EQ(vm_value_array_lowerbound(vm, &array, &zero, 1), 0);
    EXPECT_EQ(vm_value_array_upperbound(vm, &array, &nine, 1), 4);
    EXPECT_EQ(vm_value_array_lowerbound(vm, &array, &two, 0), -1);
    EXPECT_EQ(vm_value_array_upperbound(vm, &array, nullptr, 1), -1);

    auto records = vm_value_new_array(vm, 2);
    const vm_sint32_t recordValues[][2] = {{2, 0}, {1, 9}, {1, 3}};
    for (vm_sint32_t i = 0; i < 3; ++i) {
        const vm_value_t index{.type = VM_VALUE_TYPE_INT, .i32 = i};
        const vm_value_t record[] = {
            {.type = VM_VALUE_TYPE_INT, .i32 = recordValues[i][0]}, {.type = VM_VALUE_TYPE_INT, .i32 = recordValues[i][1]}};
        ASSERT_EQ(vm_value_collection_set(vm, &records, &index, record, 2), 2);
    }
    ASSERT_TRUE(vm_value_array_sort(vm, &records));
    const vm_value_t target[] = {{.type = VM_VALUE_TYPE_INT, .i32 = 1}, {.type = VM_VALUE_TYPE_INT, .i32 = 9}};
    EXPECT_EQ(vm_value_array_lowerbound(vm, &records, target, 2), 1);
    EXPECT_EQ(vm_value_array_upperbound(vm, &records, target, 2), 2);
}

TEST(VM, ResumesThreadAfterInstructionBudgetIsExhausted) {
    constexpr char sourceText[] = "native record();\nrecord();\nrecord();\n";
    adv_source_t source{"thread-budget.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS);

    VmGuard guard;
    ASSERT_EQ(vm_create(&guard.vm), VM_RESULT_SUCCESS);
    std::vector<vm_thread_h> calls;
    ASSERT_NE(
        vm_register_native(
            guard.vm,
            "record",
            [](vm_t, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t data) {
        static_cast<std::vector<vm_thread_h>*>(data)->push_back(thread);
    },
            &calls)
            .handle,
        0);
    vm_set_max_iterations_per_step(guard.vm, 1);

    const auto script = vm_load_script_from_memory(guard.vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    const auto firstThread = vm_run_thread(guard.vm, script);
    const auto secondThread = vm_run_thread(guard.vm, script);
    ASSERT_NE(firstThread.handle, 0);
    ASSERT_NE(secondThread.handle, 0);

    bool finished = false;
    for (int i = 0; i < 512; ++i) {
        if (!vm_tick(guard.vm, 16)) {
            finished = true;
            break;
        }
    }

    EXPECT_TRUE(finished);
    ASSERT_EQ(calls.size(), 4u);
    EXPECT_EQ(calls[0].handle, firstThread.handle);
    EXPECT_EQ(calls[1].handle, firstThread.handle);
    EXPECT_EQ(calls[2].handle, secondThread.handle);
    EXPECT_EQ(calls[3].handle, secondThread.handle);
}

} // namespace
