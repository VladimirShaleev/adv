#include <adv/adv.h>
#include <vm/vm.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace {

void captureOutput(const adv_source_t* source, adv_data_t data) {
    auto& output = *static_cast<std::string*>(data);
    output.assign(source->data, source->size);
}

struct ReturnCheck {
    bool called{};
    vm_value_t firstValue{};
    vm_value_t value{};
    size_t callCount{};
};

void verifyReturnedStructureField(vm_t vm, vm_thread_h, vm_native_h native, vm_uint16_t, vm_data_t data) {
    auto& result = *static_cast<ReturnCheck*>(data);
    result.called = true;
    result.value = vm_get_native_arg(vm, native, 0);
    if (result.callCount++ == 0) {
        result.firstValue = result.value;
    }
}

TEST(Compiler, GeneratesTextForRecursiveNestedFunctionAfterImport) {
    constexpr char sourceText[] = "import \"dependency.adv\";\n"
                                  "function outer() {\n"
                                  "    var captured: int = 0;\n"
                                  "    function inner(remaining: int) {\n"
                                  "        if (remaining > 0) {\n"
                                  "            captured = captured + 1;\n"
                                  "            inner(remaining - 1);\n"
                                  "        }\n"
                                  "    }\n"
                                  "    inner(2);\n"
                                  "}\n"
                                  "outer();\n";
    constexpr char importedSourceText[] = "var imported: int;\n";
    adv_source_t sources[] = {
        {"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)},
        {"dependency.adv", importedSourceText, static_cast<adv_uint32_t>(sizeof(importedSourceText) - 1)}};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 2, sources, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    EXPECT_NE(output.find("import dependency"), std::string::npos);
    EXPECT_NE(output.find(".function @function"), std::string::npos);
    EXPECT_NE(output.find("call @function"), std::string::npos);
    EXPECT_NE(output.find("push_outer 1 0"), std::string::npos);
    EXPECT_NE(output.find("pop_outer 1 0"), std::string::npos);
}

TEST(Compiler, GeneratesVariableAccessesForRootAndNestedCaptures) {
    constexpr char sourceText[] = "var globalValue: int;\n"
                                  "{\n"
                                  "    var rootValue: int;\n"
                                  "    function outer() {\n"
                                  "        var outerValue: int;\n"
                                  "        function middle() {\n"
                                  "            var middleValue: int;\n"
                                  "            function inner() {\n"
                                  "                globalValue = globalValue + 1;\n"
                                  "                rootValue = rootValue + 1;\n"
                                  "                outerValue = outerValue + 1;\n"
                                  "                middleValue = middleValue + 1;\n"
                                  "            }\n"
                                  "            inner();\n"
                                  "        }\n"
                                  "        middle();\n"
                                  "    }\n"
                                  "    outer();\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    EXPECT_NE(output.find("push_global globalValue"), std::string::npos);
    EXPECT_NE(output.find("pop_global globalValue"), std::string::npos);
    EXPECT_NE(output.find("push_outer 1 0"), std::string::npos);
    EXPECT_NE(output.find("pop_outer 1 0"), std::string::npos);
    EXPECT_NE(output.find("push_outer 2 0"), std::string::npos);
    EXPECT_NE(output.find("pop_outer 2 0"), std::string::npos);
    EXPECT_NE(output.find("push_outer 3 0"), std::string::npos);
    EXPECT_NE(output.find("pop_outer 3 0"), std::string::npos);
}

TEST(Compiler, ExportsOnlyGlobalStructures) {
    constexpr char sourceText[] = "struct Child { value: int; }\n"
                                  "struct Global { child: Child; }\n"
                                  "function func() {\n"
                                  "    struct Local { value: int; }\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    EXPECT_NE(output.find("struct Global { child: Child; }"), std::string::npos);
    EXPECT_EQ(output.find("struct Local"), std::string::npos);
}

TEST(Compiler, GeneratesMapGetAndSetForPrimitiveKeyTypes) {
    constexpr char sourceText[] = "struct Point { x: int; y: int; }\n"
                                  "var bool_values: map bool of int;\n"
                                  "var int_values: map int of int;\n"
                                  "var float_values: map float of int;\n"
                                  "var string_values: map string of Point;\n"
                                  "var array_values: array int;\n"
                                  "var bool_key: bool;\n"
                                  "var int_key: int;\n"
                                  "var float_key: float;\n"
                                  "var string_key: string = \"key\";\n"
                                  "var array_value: int = array_values get 0;\n"
                                  "array_values set 0 of array_value;\n"
                                  "var bool_value: int = bool_values get bool_key;\n"
                                  "var int_value: int = int_values get int_key;\n"
                                  "var float_value: int = float_values get float_key;\n"
                                  "var point: Point = string_values get string_key;\n"
                                  "string_values set string_key of point;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto arrayGetCollection = output.find("push_global array_values");
    const auto arrayGetCall = output.find("call_native __builtin_collection_get", arrayGetCollection);
    const auto arraySetCollection = output.find("push_global array_values", arrayGetCall);
    const auto arraySetCall = output.find("call_native __builtin_collection_set", arraySetCollection);
    const auto getCollection = output.find("push_global string_values");
    const auto getKey = output.find("push_global string_key", getCollection);
    const auto getCall = output.find("call_native __builtin_collection_get", getKey);
    const auto storeY = output.find("pop_global point.y", getCall);
    const auto storeX = output.find("pop_global point.x", storeY);
    const auto setX = output.find("push_global point.x", storeX);
    const auto setY = output.find("push_global point.y", setX);
    const auto setCollection = output.find("push_global string_values", setY);
    const auto setKey = output.find("push_global string_key", setCollection);
    const auto setCall = output.find("call_native __builtin_collection_set", setKey);
    EXPECT_NE(output.find("call_native __builtin_collection_get"), std::string::npos);
    ASSERT_NE(arrayGetCollection, std::string::npos);
    ASSERT_NE(arrayGetCall, std::string::npos);
    ASSERT_NE(arraySetCollection, std::string::npos);
    EXPECT_NE(arraySetCall, std::string::npos);
    ASSERT_NE(getCollection, std::string::npos);
    ASSERT_NE(getKey, std::string::npos);
    ASSERT_NE(getCall, std::string::npos);
    ASSERT_NE(storeY, std::string::npos);
    ASSERT_NE(storeX, std::string::npos);
    ASSERT_NE(setCollection, std::string::npos);
    ASSERT_NE(setKey, std::string::npos);
    ASSERT_NE(setX, std::string::npos);
    ASSERT_NE(setY, std::string::npos);
    EXPECT_NE(setCall, std::string::npos);
}

TEST(Compiler, DoesNotReserveSlotsForDirectStructureCollectionGet) {
    constexpr char sourceText[] = "struct Point { x: float; y: float; }\n"
                                  "struct Sample { point: Point; items: map string of int; }\n"
                                  "var items: array Sample;\n"
                                  "var item: Sample;\n"
                                  "var result = items get 0;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    EXPECT_NE(output.find("module test 0"), std::string::npos);
}

TEST(Compiler, GeneratesCollectionLengthWithHighPrecedence) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var index: int;\n"
                                  "var map_values: map string of int;\n"
                                  "var array_size: int = items length;\n"
                                  "var map_size: int = map_values length;\n"
                                  "if (index < items length) {\n"
                                  "    array_size = map_values length;\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstLengthCall = output.find("call_native __builtin_collection_length");
    const auto secondLengthCall = output.find("call_native __builtin_collection_length", firstLengthCall + 1);
    const auto thirdLengthCall = output.find("call_native __builtin_collection_length", secondLengthCall + 1);
    const auto fourthLengthCall = output.find("call_native __builtin_collection_length", thirdLengthCall + 1);
    ASSERT_NE(firstLengthCall, std::string::npos);
    ASSERT_NE(secondLengthCall, std::string::npos);
    ASSERT_NE(thirdLengthCall, std::string::npos);
    ASSERT_NE(fourthLengthCall, std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_length", fourthLengthCall + 1), std::string::npos);
    EXPECT_NE(
        output.find(
            "push_global index\n    push_global items\n    call_native __builtin_collection_length\n"
            "    less"),
        std::string::npos);
}

TEST(Compiler, RejectsLengthOnNonCollection) {
    constexpr char sourceText[] = "var size: int = 1 length;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3054; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesMapKeysAndValuesWithResolvedArrayTypes) {
    constexpr char sourceText[] = "struct Point { x: int; }\n"
                                  "var dict: map string of Point;\n"
                                  "var nested: map int of array Point;\n"
                                  "var flags: map bool of float;\n"
                                  "var key_list: array string = dict keys;\n"
                                  "var point_list: array Point = dict values;\n"
                                  "var nested_list: array array Point = nested values;\n"
                                  "var bool_keys: array bool = flags keys;\n"
                                  "var float_items: array float = flags values;\n"
                                  "var inferred = dict keys;\n"
                                  "var first_key: string = inferred get 0;\n"
                                  "var first_point: Point = dict values get 0;\n"
                                  "var count: int = dict keys length + 1;\n"
                                  "{ var local_keys: array int = nested keys; }\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    std::string output;
    adv_options_set_writer(options, captureOutput, &output);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
    EXPECT_NE(output.find("call_native __builtin_map_keys"), std::string::npos);
    EXPECT_NE(output.find("call_native __builtin_map_values"), std::string::npos);
    EXPECT_NE(output.find("call_native __builtin_map_keys\n    call_native __builtin_collection_length"), std::string::npos);
    EXPECT_NE(
        output.find(
            "call_native __builtin_map_values\n    push 0\n"
            "    call_native __builtin_collection_get"),
        std::string::npos);
}

TEST(Compiler, ResolvesMapFieldValuesAcrossScopes) {
    constexpr char sourceText[] = "struct Holder { data: map string of int; }\n"
                                  "var holder: Holder;\n"
                                  "var result: array int = holder.data values;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    for (const auto& message : messages) {
        if (message.is_error) {
            ADD_FAILURE() << "E" << message.status << ": " << message.message;
        }
    }
    EXPECT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, CanonicalizesCompositeTypesAcrossScopes) {
    constexpr char sourceText[] = "struct S { x: int; }\n"
                                  "struct Holder { data: map string of array S; }\n"
                                  "var holder: Holder;\n"
                                  "var global: array map string of array S;\n"
                                  "function use(value: array map string of array S) {}\n"
                                  "function test() {\n"
                                  "    var local: array map string of array S = global;\n"
                                  "    var item_values: array array S = holder.data values;\n"
                                  "    { var nested: array map string of array S = local; use(nested); }\n"
                                  "    global = local;\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
    ASSERT_NE(compilationResult, nullptr);
    const auto scope = adv_compilation_result_get_global_scope(compilationResult);
    const auto type = adv_compilation_result_lookup_symbol(compilationResult, scope, "array map string of array S");
    const auto global = adv_compilation_result_lookup_symbol(compilationResult, scope, "global");
    const auto symbol = adv_compilation_result_get_symbol(compilationResult, global);
    ASSERT_NE(symbol, nullptr);
    EXPECT_NE(type.handle, 0u);
    EXPECT_EQ(type.handle, symbol->type.handle);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, DistinguishesCompositeTypesWithShadowedStructureNames) {
    constexpr char sourceText[] = "struct S { x: int; }\n"
                                  "var outer: array S;\n"
                                  "var outer_map: map string of array S;\n"
                                  "function test() {\n"
                                  "    struct S { x: int; }\n"
                                  "    var inner: array S;\n"
                                  "    var inner_map: map string of array S;\n"
                                  "    var same: array S = inner;\n"
                                  "    var element: S;\n"
                                  "    inner set 0 of element;\n"
                                  "    inner_map set \"key\" of inner;\n"
                                  "    inner = outer;\n"
                                  "    inner_map = outer_map;\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3024; }), 2);
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.is_error; }), 2);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, CanonicalizesCompositeTypesImportedFromBinary) {
    constexpr char dependencyText[] = "struct S { x: int; }\n"
                                      "struct Holder { data: map string of array S; }\n"
                                      "var exported: array map string of array S;\n"
                                      "function echo(value: array map string of array S): array map string of array S { return value; }\n";
    adv_source_t dependency{"dependency.adv", dependencyText, static_cast<adv_uint32_t>(sizeof(dependencyText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    std::string text;
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    adv_options_set_writer(options, captureOutput, &text);
    ASSERT_EQ(adv_compiler_compile(compiler, nullptr, 1, &dependency, options, nullptr), ADV_RESULT_SUCCESS);
    EXPECT_NE(text.find("var exported: array map string of array S"), std::string::npos);
    EXPECT_NE(text.find("data: map string of array S"), std::string::npos);

    std::string binary;
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    adv_options_set_writer(options, captureOutput, &binary);
    ASSERT_EQ(adv_compiler_compile(compiler, nullptr, 1, &dependency, options, nullptr), ADV_RESULT_SUCCESS);
    constexpr char sourceText[] = "import \"dependency.adb\";\n"
                                  "var holder: Holder;\n"
                                  "var items: array map string of array S = exported;\n"
                                  "var item_values: array array S = holder.data values;\n"
                                  "items = echo(items);\n";
    adv_source_t sources[] = {
        {"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)},
        {"dependency.adb", binary.data(), static_cast<adv_uint32_t>(binary.size())}};
    std::string output;
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    adv_options_set_writer(options, captureOutput, &output);
    const auto result = adv_compiler_compile(compiler, nullptr, 2, sources, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    EXPECT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
}

TEST(Compiler, RejectsKeysAndValuesOnNonMaps) {
    constexpr char sourceText[] = "var arr: array int;\n"
                                  "var invalid_keys = arr keys;\n"
                                  "var invalid_values = 1 values;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3060; }), 2);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsMapKeysAndValuesWithMismatchedArrayTypes) {
    constexpr char sourceText[] = "var dict: map string of int;\n"
                                  "var bad_keys: array int = dict keys;\n"
                                  "var bad_values: array string = dict values;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3027; }), 2);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesCollectionCopyWithHighPrecedenceAndResolvedType) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var map_values: map string of int;\n"
                                  "var array_copy = items copy;\n"
                                  "var typed_array_copy: array int = items copy;\n"
                                  "var map_copy = map_values copy;\n"
                                  "var typed_map_copy: map string of int = map_values copy;\n"
                                  "var copy_length: int = items copy length;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstCopy = output.find("call_native __builtin_collection_copy");
    const auto secondCopy = output.find("call_native __builtin_collection_copy", firstCopy + 1);
    const auto thirdCopy = output.find("call_native __builtin_collection_copy", secondCopy + 1);
    const auto fourthCopy = output.find("call_native __builtin_collection_copy", thirdCopy + 1);
    const auto fifthCopy = output.find("call_native __builtin_collection_copy", fourthCopy + 1);
    ASSERT_NE(firstCopy, std::string::npos);
    ASSERT_NE(secondCopy, std::string::npos);
    ASSERT_NE(thirdCopy, std::string::npos);
    ASSERT_NE(fourthCopy, std::string::npos);
    ASSERT_NE(fifthCopy, std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_copy", fifthCopy + 1), std::string::npos);
    EXPECT_NE(output.find("call_native __builtin_collection_copy\n    call_native __builtin_collection_length"), std::string::npos);
}

TEST(Compiler, RejectsCopyOnNonCollection) {
    constexpr char sourceText[] = "var value: int = 1 copy;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3058; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsCollectionCopyWithMismatchedDeclaredType) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var bad_copy: array float = items copy;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3027; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesCollectionClearForArraysAndMaps) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var dict: map string of int;\n"
                                  "items clear;\n"
                                  "dict clear;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstClear = output.find("call_native __builtin_collection_clear");
    const auto secondClear = output.find("call_native __builtin_collection_clear", firstClear + 1);
    ASSERT_NE(firstClear, std::string::npos);
    ASSERT_NE(secondClear, std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_clear", secondClear + 1), std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_clear\n    pop"), std::string::npos);
}

TEST(Compiler, RejectsClearOnNonCollection) {
    constexpr char sourceText[] = "var value: int = 1;\n"
                                  "value clear;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3059; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesArraySortAndBounds) {
    constexpr char sourceText[] = "struct Point { x: int; y: int; }\n"
                                  "struct Holder { point: Point; }\n"
                                  "var numbers: array int;\n"
                                  "var floats: array float;\n"
                                  "var points: array Point;\n"
                                  "var bools: array bool;\n"
                                  "struct WithBool { flag: bool; }\n"
                                  "var bool_structs: array WithBool;\n"
                                  "var bool_item: WithBool;\n"
                                  "var holder: Holder;\n"
                                  "function get_points(): array Point { return points; }\n"
                                  "function make_point(): Point { var point: Point; return point; }\n"
                                  "numbers sort;\n"
                                  "numbers reverse;\n"
                                  "bools sort; bool_structs sort;\n"
                                  "var bool_low = bools lowerbound true;\n"
                                  "var bool_high = bool_structs upperbound bool_item;\n"
                                  "var low: int = numbers lowerbound 2 + 3;\n"
                                  "var high: int = (numbers upperbound 3) + 1;\n"
                                  "var converted: int = floats lowerbound 2;\n"
                                  "var narrowed: int = numbers upperbound 1.5;\n"
                                  "var point_low: int = points lowerbound holder.point;\n"
                                  "var point_high: int = points upperbound (points get 0);\n"
                                  "var from_functions = get_points() lowerbound make_point();\n"
                                  "(points lowerbound holder.point);\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    std::string output;
    adv_options_set_writer(options, captureOutput, &output);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    std::string binary;
    adv_options_set_output_format(options, ADV_FORMAT_BINARY);
    adv_options_set_writer(options, captureOutput, &binary);
    const auto binaryResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
    EXPECT_EQ(binaryResult, ADV_RESULT_SUCCESS) << adv_result_to_string(binaryResult);
    EXPECT_FALSE(binary.empty());
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_W2007; }), 1);
    adv_compilation_result_destroy(compilationResult);

    EXPECT_NE(output.find("push_global numbers\n    call_native __builtin_array_sort"), std::string::npos);
    EXPECT_NE(output.find("push_global numbers\n    call_native __builtin_array_reverse"), std::string::npos);
    EXPECT_NE(output.find("push_global bools\n    call_native __builtin_array_sort"), std::string::npos);
    EXPECT_NE(output.find("push_global bool_structs\n    call_native __builtin_array_sort"), std::string::npos);
    EXPECT_NE(output.find("push true\n    push_global bools\n    call_native __builtin_array_lowerbound"), std::string::npos);
    EXPECT_NE(
        output.find(
            "push 2\n    push 3\n    add\n    push_global numbers\n"
            "    call_native __builtin_array_lowerbound"),
        std::string::npos);
    EXPECT_NE(
        output.find(
            "push 3\n    push_global numbers\n    call_native __builtin_array_upperbound\n"
            "    push 1\n    add"),
        std::string::npos);
    EXPECT_NE(output.find("push 2\n    itof\n    push_global floats\n    call_native __builtin_array_lowerbound"), std::string::npos);
    EXPECT_NE(output.find("push 1.5\n    ftoi\n    push_global numbers\n    call_native __builtin_array_upperbound"), std::string::npos);
    EXPECT_NE(
        output.find(
            "push_global holder.point.x\n    push_global holder.point.y\n    push_global points\n"
            "    call_native __builtin_array_lowerbound"),
        std::string::npos);
    EXPECT_NE(
        output.find(
            "push_global points\n    push 0\n    call_native __builtin_collection_get\n"
            "    push_global points\n    call_native __builtin_array_upperbound"),
        std::string::npos);
    EXPECT_NE(output.find("call make_point\n    call get_points\n    call_native __builtin_array_lowerbound"), std::string::npos);
    EXPECT_NE(output.find("call_native __builtin_array_lowerbound\n    pop\n"), std::string::npos);
}

TEST(Compiler, RejectsInvalidArraySortAndBounds) {
    constexpr char sourceText[] = "struct Point { x: int; }\n"
                                  "struct Other { x: int; }\n"
                                  "var numbers: array int;\n"
                                  "var points: array Point;\n"
                                  "var other: Other;\n"
                                  "var dict: map string of int;\n"
                                  "dict sort;\n"
                                  "1 sort;\n"
                                  "dict reverse;\n"
                                  "1 reverse;\n"
                                  "var a = dict lowerbound 1;\n"
                                  "var b = 1 upperbound 1;\n"
                                  "var c = numbers lowerbound \"invalid\";\n"
                                  "var d = points upperbound other;\n"
                                  "var e = numbers sort;\n"
                                  "var f = numbers reverse;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3061; }), 6);
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3062; }), 2);
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3063; }), 2);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsNonOrderableArrayElementTypes) {
    constexpr char sourceText[] = "struct Inner { entries: map string of int; }\n"
                                  "struct Nested { inner: Inner; }\n"
                                  "var nested: array Nested;\n"
                                  "var arrays: array array int;\n"
                                  "var maps: array map string of int;\n"
                                  "var item: Nested;\n"
                                  "nested reverse;\n"
                                  "arrays reverse;\n"
                                  "maps reverse;\n"
                                  "nested sort;\n"
                                  "arrays sort;\n"
                                  "maps sort;\n"
                                  "var high: int = nested upperbound item;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3065; }), 4);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesCollectionContainsWithHighPrecedence) {
    constexpr char sourceText[] = "var b_var: bool;\n"
                                  "var m: map string of int;\n"
                                  "var items: array int;\n"
                                  "var indices: map int of int;\n"
                                  "var i: int = 2;\n"
                                  "var found: bool = indices contains i + 1;\n"
                                  "if (b_var and m contains \"key0\") {\n"
                                  "    b_var = items contains 0;\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstContains = output.find("call_native __builtin_collection_contains");
    const auto secondContains = output.find("call_native __builtin_collection_contains", firstContains + 1);
    const auto thirdContains = output.find("call_native __builtin_collection_contains", secondContains + 1);
    ASSERT_NE(firstContains, std::string::npos);
    ASSERT_NE(secondContains, std::string::npos);
    ASSERT_NE(thirdContains, std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_contains", thirdContains + 1), std::string::npos);
    EXPECT_NE(output.find("push_global b_var\n    jfalse"), std::string::npos);
    EXPECT_NE(output.find("push_global m"), std::string::npos);
    EXPECT_NE(output.find("push \"key0\""), std::string::npos);
    EXPECT_NE(output.find("push_global items"), std::string::npos);
    const auto keyCollection = output.find("push_global indices");
    const auto keyStart = output.find("push_global i\n", keyCollection);
    const auto keyValue = output.find("push 1", keyStart);
    const auto keyAddition = output.find("add", keyValue);
    const auto keyContains = output.find("call_native __builtin_collection_contains", keyAddition);
    ASSERT_NE(keyStart, std::string::npos);
    ASSERT_NE(keyCollection, std::string::npos);
    ASSERT_NE(keyValue, std::string::npos);
    ASSERT_NE(keyAddition, std::string::npos);
    ASSERT_NE(keyContains, std::string::npos);
}

TEST(Compiler, RejectsInvalidCollectionContainsOperands) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var map_values: map string of int;\n"
                                  "struct Item { value: int; }\n"
                                  "var item: Item;\n"
                                  "var struct_items: array Item;\n"
                                  "var bad_array: bool = items contains \"key\";\n"
                                  "var bad_struct_array: bool = items contains item;\n"
                                  "var bad_index: bool = struct_items contains 0;\n"
                                  "var bad_map: bool = map_values contains 0;\n"
                                  "var bad_receiver: bool = 1 contains 0;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3055; }));
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3056; }), 3);
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3053; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, GeneratesCollectionContainsWithStructureItemSlots) {
    constexpr char sourceText[] = "struct Item { first: int; second: string; }\n"
                                  "var items: array Item;\n"
                                  "var item: Item;\n"
                                  "var found: bool = items contains item;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstItemSlot = output.find("push_global item.first");
    const auto secondItemSlot = output.find("push_global item.second", firstItemSlot);
    const auto collection = output.find("push_global items", secondItemSlot);
    const auto contains = output.find("call_native __builtin_collection_contains", collection);
    ASSERT_NE(collection, std::string::npos);
    ASSERT_NE(firstItemSlot, std::string::npos);
    ASSERT_NE(secondItemSlot, std::string::npos);
    EXPECT_NE(contains, std::string::npos);
}

TEST(Compiler, GeneratesCollectionRemoveAndDiscardsUnusedResults) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var map_values: map string of int;\n"
                                  "var removed_array: bool = items remove 0;\n"
                                  "var removed_map: bool = map_values remove \"key0\";\n"
                                  "items remove 1;\n"
                                  "map_values remove \"key1\";\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstRemove = output.find("call_native __builtin_collection_remove");
    const auto secondRemove = output.find("call_native __builtin_collection_remove", firstRemove + 1);
    const auto thirdRemove = output.find("call_native __builtin_collection_remove", secondRemove + 1);
    const auto fourthRemove = output.find("call_native __builtin_collection_remove", thirdRemove + 1);
    ASSERT_NE(firstRemove, std::string::npos);
    ASSERT_NE(secondRemove, std::string::npos);
    ASSERT_NE(thirdRemove, std::string::npos);
    ASSERT_NE(fourthRemove, std::string::npos);
    EXPECT_EQ(output.find("call_native __builtin_collection_remove", fourthRemove + 1), std::string::npos);
    EXPECT_NE(output.find("push_global items\n    push 0\n    call_native __builtin_collection_remove"), std::string::npos);
    EXPECT_NE(output.find("push_global map_values\n    push \"key0\"\n    call_native __builtin_collection_remove"), std::string::npos);

    const auto firstDiscard = output.find("call_native __builtin_collection_remove\n    pop");
    const auto secondDiscard = output.find("call_native __builtin_collection_remove\n    pop", firstDiscard + 1);
    ASSERT_NE(firstDiscard, std::string::npos);
    EXPECT_NE(secondDiscard, std::string::npos);
}

TEST(Compiler, RejectsInvalidCollectionRemoveOperands) {
    constexpr char sourceText[] = "var items: array int;\n"
                                  "var map_values: map string of int;\n"
                                  "items remove \"key\";\n"
                                  "map_values remove 0;\n"
                                  "1 remove 0;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3051; }));
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3053; }));
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3057; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsMapKeysWithMismatchedTypes) {
    constexpr char sourceText[] = "var items: map string of int;\n"
                                  "var value: int = items get 0;\n"
                                  "items set 0 of value;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3053; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsNonPrimitiveMapKeyExpressions) {
    constexpr char sourceText[] = "struct Point { x: int; }\n"
                                  "var points: array Point;\n"
                                  "var items: map int of int;\n"
                                  "var value: int = items get (points get 0);\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_compilation_result_t compilationResult{};
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t messageCount = 0;
    adv_compilation_result_get_messages(compilationResult, &messageCount, nullptr);
    std::vector<adv_message_t> messages(messageCount);
    adv_compilation_result_get_messages(compilationResult, &messageCount, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3052; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, FlattensAssignmentsToStructsImportedFromBinary) {
    constexpr char dependencyText[] = "struct Point { x: float; y: float; }\n";
    adv_source_t dependencySource{"geometry.adv", dependencyText, static_cast<adv_uint32_t>(sizeof(dependencyText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    std::string dependencyBytecode;
    adv_options_set_writer(options, captureOutput, &dependencyBytecode);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    const auto dependencyResult = adv_compiler_compile(compiler, nullptr, 1, &dependencySource, options, nullptr);
    ASSERT_EQ(dependencyResult, ADV_RESULT_SUCCESS) << adv_result_to_string(dependencyResult);

    constexpr char operationsText[] = "import \"geometry.adt\";\n"
                                      "function add_points(origin: Point, offset: Point): Point { return origin; }\n"
                                      "function print_point(point: Point) {}\n";
    adv_source_t operationsSources[] = {
        {"operations.adv", operationsText, static_cast<adv_uint32_t>(sizeof(operationsText) - 1)},
        {"geometry.adt", dependencyBytecode.data(), static_cast<adv_uint32_t>(dependencyBytecode.size())}};

    std::string operationsBytecode;
    adv_options_set_writer(options, captureOutput, &operationsBytecode);
    const auto operationsResult = adv_compiler_compile(compiler, nullptr, 2, operationsSources, options, nullptr);
    ASSERT_EQ(operationsResult, ADV_RESULT_SUCCESS) << adv_result_to_string(operationsResult);

    constexpr char sourceText[] = "import \"operations.adb\";\n"
                                  "var origin: Point;\n"
                                  "var offset: Point;\n"
                                  "var combined: Point;\n"
                                  "combined = add_points(origin, offset);\n"
                                  "print_point(combined);\n";
    adv_source_t sources[] = {
        {"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)},
        {"operations.adb", operationsBytecode.data(), static_cast<adv_uint32_t>(operationsBytecode.size())},
        {"geometry.adb", dependencyBytecode.data(), static_cast<adv_uint32_t>(dependencyBytecode.size())}};

    std::string output;
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    adv_options_set_writer(options, captureOutput, &output);

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 3, sources, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto call = output.find("call add_points");
    const auto storeY = output.find("pop_global combined.y", call);
    const auto storeX = output.find("pop_global combined.x", storeY);
    const auto loadX = output.find("push_global combined.x", storeX);
    const auto loadY = output.find("push_global combined.y", loadX);
    const auto nextCall = output.find("call print_point", loadY);
    EXPECT_NE(call, std::string::npos);
    EXPECT_NE(storeY, std::string::npos);
    EXPECT_NE(storeX, std::string::npos);
    EXPECT_NE(loadX, std::string::npos);
    EXPECT_NE(loadY, std::string::npos);
    EXPECT_NE(nextCall, std::string::npos);
    EXPECT_EQ(output.find("pop_global combined\n"), std::string::npos) << output;
}

TEST(Compiler, GeneratesStructureFieldAccess) {
    constexpr char sourceText[] = "struct Point { x: float; y: float; }\n"
                                  "struct Sample { name: string; p: Point; }\n"
                                  "var global: Sample;\n"
                                  "global.p.y = 3.5;\n"
                                  "var value: float;\n"
                                  "value = global.p.y;\n"
                                  "function outer() {\n"
                                  "    var local: Sample;\n"
                                  "    local.p.y = 1.5;\n"
                                  "    value = local.p.y;\n"
                                  "    function inner() {\n"
                                  "        local.p.y = 2.5;\n"
                                  "        value = local.p.y;\n"
                                  "    }\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    EXPECT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    EXPECT_NE(output.find("pop_global global.p.y"), std::string::npos);
    EXPECT_NE(output.find("push_global global.p.y"), std::string::npos);
    EXPECT_NE(output.find("pop_local 2"), std::string::npos);
    EXPECT_NE(output.find("push_local 2"), std::string::npos);
    EXPECT_NE(output.find("pop_outer 1 2"), std::string::npos);
    EXPECT_NE(output.find("push_outer 1 2"), std::string::npos);
}

TEST(Compiler, InitializesStructureFieldsByDefault) {
    constexpr char sourceText[] =
        "struct Inner { enabled: bool; count: int; }\n"
        "struct Sample { id: int; inner: Inner; text: string; items: array Inner; lookup: map string of Inner; }\n"
        "var global: Sample;\n"
        "function initializeLocal() {\n"
        "    var local: Sample;\n"
        "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    auto position = output.find("push 0");
    ASSERT_NE(position, std::string::npos);
    position = output.find("push false", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("push 0", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("push 2", position);
    ASSERT_NE(position, std::string::npos) << output;
    position = output.find("call_native __builtin_new_array", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("push 2", position);
    ASSERT_NE(position, std::string::npos) << output;
    position = output.find("call_native __builtin_new_map", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.lookup", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.items", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.text", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.inner.count", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.inner.enabled", position);
    ASSERT_NE(position, std::string::npos);
    position = output.find("pop_global global.id", position);
    EXPECT_NE(position, std::string::npos);
    EXPECT_NE(output.find("pop_local 5"), std::string::npos);
    EXPECT_NE(output.find("pop_local 0"), std::string::npos);
}

TEST(Compiler, FlattensStructureArgumentsForCalls) {
    constexpr char sourceText[] = "struct Point { x: int; y: int; }\n"
                                  "struct Sample { id: int; point: Point; }\n"
                                  "var source: Sample;\n"
                                  "function consume(before: int, value: Sample, after: float) {}\n"
                                  "native native_consume(value: Sample);\n"
                                  "consume(555, source, 3.5);\n"
                                  "native_consume(source);\n"
                                  "function outer() {\n"
                                  "    var local: Sample;\n"
                                  "    function inner() {\n"
                                  "        consume(555, local, 3.5);\n"
                                  "    }\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto firstArg = output.find("push 555");
    const auto firstField = output.find("push_global source.id", firstArg);
    const auto secondField = output.find("push_global source.point.x", firstField);
    const auto thirdField = output.find("push_global source.point.y", secondField);
    const auto lastArg = output.find("push 3.5", thirdField);
    const auto functionCall = output.find("call consume", lastArg);
    ASSERT_NE(firstArg, std::string::npos);
    ASSERT_NE(firstField, std::string::npos);
    ASSERT_NE(secondField, std::string::npos);
    ASSERT_NE(thirdField, std::string::npos);
    ASSERT_NE(lastArg, std::string::npos);
    ASSERT_NE(functionCall, std::string::npos);

    const auto nativeFirstField = output.find("push_global source.id", functionCall);
    const auto nativeSecondField = output.find("push_global source.point.x", nativeFirstField);
    const auto nativeThirdField = output.find("push_global source.point.y", nativeSecondField);
    const auto nativeCall = output.find("call_native native_consume", nativeThirdField);
    EXPECT_NE(nativeFirstField, std::string::npos);
    EXPECT_NE(nativeSecondField, std::string::npos);
    EXPECT_NE(nativeThirdField, std::string::npos);
    EXPECT_NE(nativeCall, std::string::npos);

    EXPECT_NE(output.find("push_outer 1 0"), std::string::npos);
    EXPECT_NE(output.find("push_outer 1 1"), std::string::npos);
    EXPECT_NE(output.find("push_outer 1 2"), std::string::npos);
}

TEST(Compiler, CopiesStructureSlotsInDeclarationsAndAssignments) {
    constexpr char sourceText[] = "struct Inner { first: int; second: int; }\n"
                                  "struct Sample { id: int; inner: Inner; }\n"
                                  "var source: Sample;\n"
                                  "var copied = source;\n"
                                  "var copy_2: Sample;\n"
                                  "copy_2 = source;\n"
                                  "function copyLocals() {\n"
                                  "    var local: Sample;\n"
                                  "    var localCopy = local;\n"
                                  "    var localCopy_2: Sample;\n"
                                  "    localCopy_2 = local;\n"
                                  "}\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);

    std::string output;
    adv_options_set_writer(options, captureOutput, &output);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);

    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);
    const auto globalSource0 = output.find("push_global source.id");
    const auto globalSource1 = output.find("push_global source.inner.first", globalSource0);
    const auto globalSource2 = output.find("push_global source.inner.second", globalSource1);
    const auto globalDest2 = output.find("pop_global copied.inner.second", globalSource2);
    const auto globalDest1 = output.find("pop_global copied.inner.first", globalDest2);
    const auto globalDest0 = output.find("pop_global copied.id", globalDest1);
    ASSERT_NE(globalSource0, std::string::npos);
    ASSERT_NE(globalSource1, std::string::npos);
    ASSERT_NE(globalSource2, std::string::npos);
    ASSERT_NE(globalDest2, std::string::npos);
    ASSERT_NE(globalDest1, std::string::npos);
    ASSERT_NE(globalDest0, std::string::npos);

    const auto assignmentSource0 = output.find("push_global source.id", globalDest0);
    const auto assignmentSource1 = output.find("push_global source.inner.first", assignmentSource0);
    const auto assignmentSource2 = output.find("push_global source.inner.second", assignmentSource1);
    const auto assignmentDest2 = output.find("pop_global copy_2.inner.second", assignmentSource2);
    const auto assignmentDest1 = output.find("pop_global copy_2.inner.first", assignmentDest2);
    const auto assignmentDest0 = output.find("pop_global copy_2.id", assignmentDest1);
    ASSERT_NE(assignmentSource0, std::string::npos);
    ASSERT_NE(assignmentSource1, std::string::npos);
    ASSERT_NE(assignmentSource2, std::string::npos);
    ASSERT_NE(assignmentDest2, std::string::npos);
    ASSERT_NE(assignmentDest1, std::string::npos);
    ASSERT_NE(assignmentDest0, std::string::npos);

    const auto localSource0 = output.find("push_local 0", assignmentDest0);
    const auto localSource1 = output.find("push_local 1", localSource0);
    const auto localSource2 = output.find("push_local 2", localSource1);
    const auto localDest2 = output.find("pop_local 5", localSource2);
    const auto localDest1 = output.find("pop_local 4", localDest2);
    const auto localDest0 = output.find("pop_local 3", localDest1);
    EXPECT_NE(localSource0, std::string::npos);
    EXPECT_NE(localSource1, std::string::npos);
    EXPECT_NE(localSource2, std::string::npos);
    EXPECT_NE(localDest2, std::string::npos);
    EXPECT_NE(localDest1, std::string::npos);
    EXPECT_NE(localDest0, std::string::npos);

    const auto localAssignmentSource0 = output.find("push_local 0", localDest0);
    const auto localAssignmentSource1 = output.find("push_local 1", localAssignmentSource0);
    const auto localAssignmentSource2 = output.find("push_local 2", localAssignmentSource1);
    const auto localAssignmentDest2 = output.find("pop_local 8", localAssignmentSource2);
    const auto localAssignmentDest1 = output.find("pop_local 7", localAssignmentDest2);
    const auto localAssignmentDest0 = output.find("pop_local 6", localAssignmentDest1);
    EXPECT_NE(localAssignmentSource0, std::string::npos);
    EXPECT_NE(localAssignmentSource1, std::string::npos);
    EXPECT_NE(localAssignmentSource2, std::string::npos);
    EXPECT_NE(localAssignmentDest2, std::string::npos);
    EXPECT_NE(localAssignmentDest1, std::string::npos);
    EXPECT_NE(localAssignmentDest0, std::string::npos);
}

TEST(Compiler, ComparesStructuresLexicographically) {
    constexpr char sourceText[] = "struct Inner { first: int; second: int; }\n"
                                  "struct Sample { id: int; inner: Inner; }\n"
                                  "struct Mixed { number: float; text: string; }\n"
                                  "var a: Sample; var b: Sample;\n"
                                  "native verify(value: int);\n"
                                  "function select(flag: bool, value: int): int { if (flag) { return value; } return 0; }\n"
                                  "function check(): int {\n"
                                  "    var x: Sample; var y: Sample;\n"
                                  "    var p: Mixed; var q: Mixed;\n"
                                  "    var result: int = 0;\n"
                                  "    x.id = 1; y.id = 1;\n"
                                  "    x.inner.first = 2; y.inner.first = 2;\n"
                                  "    x.inner.second = 3; y.inner.second = 4;\n"
                                  "    if (x != y) { result = result + 1; }\n"
                                  "    if (x < y) { result = result + 2; }\n"
                                  "    if (x <= y) { result = result + 4; }\n"
                                  "    if (y > x) { result = result + 8; }\n"
                                  "    if (y >= x) { result = result + 16; }\n"
                                  "    if (x >= y) { result = result + 100; }\n"
                                  "    if (y <= x) { result = result + 100; }\n"
                                  "    y.inner.second = 3;\n"
                                  "    if (x == y) { result = result + 32; }\n"
                                  "    if (x <= y) { result = result + 64; }\n"
                                  "    if (x >= y) { result = result + 128; }\n"
                                  "    if (x != y or x < y or x > y) { result = result + 1000; }\n"
                                  "    y.id = 2; y.inner.second = 0;\n"
                                  "    if (x < y and x <= y and y > x and y >= x) { result = result + 256; }\n"
                                  "    if (x >= y or y <= x) { result = result + 1000; }\n"
                                  "    function captured(): bool { return x < y; }\n"
                                  "    if (captured()) { result = result + 512; }\n"
                                  "    result = result + select(x < y, 1024);\n"
                                  "    p.number = 1.5; q.number = 1.5; p.text = \"a\"; q.text = \"b\";\n"
                                  "    if (p < q and q > p and p != q) { result = result + 2048; }\n"
                                  "    return result;\n"
                                  "}\n"
                                  "a.id = 1; b.id = 1; a.inner.second = 5; b.inner.second = 6;\n"
                                  "if (a < b and b > a) { verify(check()); }\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);

    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    ReturnCheck result{};
    ASSERT_NE(vm_register_native(vm, "verify", verifyReturnedStructureField, &result).handle, 0);
    const auto script = vm_load_script_from_memory(vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    vm_tick(vm, 16);
    vm_tick(vm, 16);
    vm_destroy(vm);
    ASSERT_TRUE(result.called);
    EXPECT_EQ(result.value.type, VM_VALUE_TYPE_INT);
    EXPECT_EQ(result.value.i32, 4095);
}

TEST(Compiler, ComparesEmptyAndBooleanStructures) {
    constexpr char sourceText[] =
        "struct Empty { }\n"
        "struct Flag { value: bool; }\n"
        "struct Holder { flag: Flag; }\n"
        "var a: Empty; var b: Empty;\n"
        "var x: Holder; var y: Holder;\n"
        "native verify(value: int);\n"
        "var result: int = 0;\n"
        "if (a == b and a <= b and a >= b) { result = result + 1; }\n"
        "if (a != b or a < b or a > b) { result = result + 100; }\n"
        "if (x.flag == y.flag) { result = result + 2; }\n"
        "if (x.flag <= y.flag and x.flag >= y.flag and not (x.flag < y.flag) and not (x.flag > y.flag)) { result = "
        "result + 16; }\n"
        "y.flag.value = true;\n"
        "if (x.flag != y.flag) { result = result + 4; }\n"
        "if (x.flag < y.flag and x.flag <= y.flag and y.flag > x.flag and y.flag >= x.flag) { result = result + 32; }\n"
        "if (x.flag > y.flag or x.flag >= y.flag or y.flag < x.flag or y.flag <= x.flag) { result = result + 100; }\n"
        "if (x.flag == y.flag or y.flag == x.flag) { result = result + 100; }\n"
        "if (y.flag != x.flag) { result = result + 8; }\n"
        "verify(result);\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);

    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    ReturnCheck result{};
    ASSERT_NE(vm_register_native(vm, "verify", verifyReturnedStructureField, &result).handle, 0);
    const auto script = vm_load_script_from_memory(vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    vm_tick(vm, 16);
    vm_tick(vm, 16);
    vm_destroy(vm);
    ASSERT_TRUE(result.called);
    EXPECT_EQ(result.value.type, VM_VALUE_TYPE_INT);
    EXPECT_EQ(result.value.i32, 63);
}

TEST(Compiler, RejectsUnsupportedStructureComparisons) {
    constexpr char sourceText[] = "struct S { x: int; }\n"
                                  "struct Other { x: int; }\n"
                                  "struct WithArray { items: array int; }\n"
                                  "var a: S; var b: Other;\n"
                                  "var c: WithArray; var d: WithArray;\n"
                                  "function make(): S { return a; }\n"
                                  "var badTypes = a == b;\n"
                                  "var badOperator = a + a;\n"
                                  "var badArray = c == d;\n"
                                  "var badOperand = make() == a;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3064; }), 3);
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3019; }), 1);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, RejectsRecursiveStructureComparison) {
    constexpr char sourceText[] = "struct Recursive { child: Recursive; }\n"
                                  "var a: Recursive; var b: Recursive;\n"
                                  "var result = a == b;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    ASSERT_NE(compilationResult, nullptr);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_TRUE(std::any_of(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3064; }));
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, ReturnsStructureSlotsAndSelectsCallFields) {
    constexpr char sourceText[] = "struct Inner { first: int; second: int; }\n"
                                  "struct Sample { id: int; inner: Inner; }\n"
                                  "struct Tiny { value: int; }\n"
                                  "var global_source: Sample;\n"
                                  "global_source.id = 1;\n"
                                  "global_source.inner.first = 2;\n"
                                  "global_source.inner.second = 9;\n"
                                  "function make(value: Sample): Sample { return value; }\n"
                                  "function makeTiny(): Tiny { var value: Tiny; value.value = 4; return value; }\n"
                                  "var global_result = make(global_source).inner.second;\n"
                                  "function getValue(): int {\n"
                                  "    var source: Sample;\n"
                                  "    source.id = 1;\n"
                                  "    source.inner.first = 2;\n"
                                  "    source.inner.second = 3;\n"
                                  "    var copied = make(source);\n"
                                  "    var tiny_value = makeTiny().value;\n"
                                  "    return make(copied).inner.second;\n"
                                  "}\n"
                                  "native verify(value: int);\n"
                                  "verify(global_result);\n"
                                  "verify(getValue());\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};

    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);

    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);

    adv_compiler_t compiler{};
    const auto createResult = adv_compiler_create(&compiler);
    if (createResult != ADV_RESULT_SUCCESS) {
        adv_options_destroy(options);
        FAIL() << adv_result_to_string(createResult);
    }

    const auto compileResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(compileResult, ADV_RESULT_SUCCESS) << adv_result_to_string(compileResult);

    vm_script_export_native_t nativeExport{};
    ASSERT_NE(vm_read_script_export_native(bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()), 0, &nativeExport), nullptr);
    EXPECT_EQ(nativeExport.param_count, 1);
    vm_script_export_param_t nativeParam{};
    ASSERT_NE(vm_read_script_export_native_param(bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()), 0, 0, &nativeParam), nullptr);
    EXPECT_EQ(nativeParam.type, VM_VALUE_TYPE_INT);
    vm_script_export_t scriptExport{};
    ASSERT_NE(vm_read_script_export(bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()), &scriptExport), nullptr);
    EXPECT_EQ(scriptExport.root_frame_slots, 3);

    vm_t vm{};
    ASSERT_EQ(vm_create(&vm), VM_RESULT_SUCCESS);
    ReturnCheck result{};
    ASSERT_NE(vm_register_native(vm, "verify", verifyReturnedStructureField, &result).handle, 0);
    const auto script = vm_load_script_from_memory(vm, bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()));
    ASSERT_NE(script.handle, 0);
    ASSERT_NE(vm_run_thread(vm, script).handle, 0);
    vm_tick(vm, 16);
    vm_tick(vm, 16);
    vm_destroy(vm);

    ASSERT_TRUE(result.called);
    EXPECT_EQ(result.callCount, 2);
    EXPECT_EQ(result.firstValue.type, VM_VALUE_TYPE_INT);
    EXPECT_EQ(result.firstValue.i32, 9);
    EXPECT_EQ(result.value.type, VM_VALUE_TYPE_INT);
    EXPECT_EQ(result.value.i32, 3);
}

TEST(Compiler, CompilesCoroutinesAndFutures) {
    constexpr char sourceText[] = "function work(a: int): int { return a; }\n"
                                  "function idle() { }\n"
                                  "var fut: future int = work[1];\n"
                                  "var bare: future = idle[];\n"
                                  "var futs: array future int;\n"
                                  "var r: int = await fut;\n"
                                  "await bare;\n"
                                  "work[2];\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    EXPECT_EQ(result, ADV_RESULT_SUCCESS);
    adv_compilation_result_destroy(compilationResult);
}

TEST(Compiler, CompilesAwaitOfStructure) {
    constexpr char sourceText[] = "struct Point { x: float; y: float; }\n"
                                  "struct Shape { point: Point; }\n"
                                  "function make(arg: Point): Point { return arg; }\n"
                                  "function use(arg: Point) { }\n"
                                  "function waitPoint(f: future Point): Point { return await f; }\n"
                                  "var point: Point;\n"
                                  "var result1 = make(point);\n"
                                  "var future2 = make[point];\n"
                                  "var result2 = await future2;\n"
                                  "result2 = await future2;\n"
                                  "use(await future2);\n"
                                  "var x = (await future2).x;\n"
                                  "var shape: future Shape;\n"
                                  "var nested = (await shape).point;\n"
                                  "function local(f: future Point): float { return (await f).y; }\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    std::string bytecode;
    adv_options_set_writer(options, captureOutput, &bytecode);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_SUCCESS) << adv_result_to_string(result);
    vm_script_export_t scriptExport{};
    ASSERT_NE(vm_read_script_export(bytecode.data(), static_cast<vm_uint32_t>(bytecode.size()), &scriptExport), nullptr);
    EXPECT_EQ(scriptExport.root_frame_slots, 2);

    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_options_set_output_format(options, ADV_FORMAT_TEXT);
    std::string output;
    adv_options_set_writer(options, captureOutput, &output);
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    const auto textResult = adv_compiler_compile(compiler, nullptr, 1, &source, options, nullptr);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(textResult, ADV_RESULT_SUCCESS) << adv_result_to_string(textResult);
    const auto futureLoad = output.find("push_global future2");
    ASSERT_NE(futureLoad, std::string::npos);
    const auto await = output.find("await", futureLoad);
    ASSERT_NE(await, std::string::npos);
    const auto storeY = output.find("pop_global result2.y", await);
    ASSERT_NE(storeY, std::string::npos);
    EXPECT_NE(output.find("pop_global result2.x", storeY), std::string::npos);
}

TEST(Compiler, RejectsAwaitOnNonFuture) {
    constexpr char sourceText[] = "var x: int = 1;\n"
                                  "var y: int = await x;\n";
    adv_source_t source{"test.adv", sourceText, static_cast<adv_uint32_t>(sizeof(sourceText) - 1)};
    adv_options_t options{};
    ASSERT_EQ(adv_options_create(&options), ADV_RESULT_SUCCESS);
    adv_options_set_standard_library(options, 0);
    adv_compiler_t compiler{};
    ASSERT_EQ(adv_compiler_create(&compiler), ADV_RESULT_SUCCESS);
    adv_compilation_result_t compilationResult{};
    const auto result = adv_compiler_compile(compiler, nullptr, 1, &source, options, &compilationResult);
    adv_compiler_destroy(compiler);
    adv_options_destroy(options);
    ASSERT_EQ(result, ADV_RESULT_COMPILATION_FAILED);
    adv_uint32_t count = 0;
    adv_compilation_result_get_messages(compilationResult, &count, nullptr);
    std::vector<adv_message_t> messages(count);
    adv_compilation_result_get_messages(compilationResult, &count, messages.data());
    EXPECT_EQ(std::count_if(messages.begin(), messages.end(), [](const auto& message) { return message.status == ADV_STATUS_E3067; }), 1);
    adv_compilation_result_destroy(compilationResult);
}

} // namespace
