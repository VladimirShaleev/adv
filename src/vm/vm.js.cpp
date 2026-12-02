#include <fmt/format.h>

#include <utils/utils.hpp>
#include <vm/vm.h>

using namespace emscripten;
using namespace utils::embind;

EMSCRIPTEN_DECLARE_VAL_TYPE(String);
EMSCRIPTEN_DECLARE_VAL_TYPE(Bytecode);
EMSCRIPTEN_DECLARE_VAL_TYPE(NativeCallback);
EMSCRIPTEN_DECLARE_VAL_TYPE(ImportCallback);
EMSCRIPTEN_DECLARE_VAL_TYPE(LoggerCallback);

[[nodiscard]] static String version() {
    const auto version = vm_version();
    const auto major = (version >> 24) & 0xFF;
    const auto minor = (version >> 16) & 0xFF;
    const auto micro = (version >> 0) & 0xFFFF;
    const auto str = fmt::format("{}.{}.{}", major, minor, micro);
    return String(val::u8string(str.c_str()));
}

class VM {
public:
    VM() {
        if (auto result = vm_create(&_vm); result != VM_RESULT_SUCCESS) {
            const auto message = vm_result_to_string(result);
            switch (result) {
            case VM_RESULT_ERROR_OUT_OF_MEMORY:
                throwError("RangeError", message);
            case VM_RESULT_ERROR_INVALID_ARG:
                throwError("TypeError", message);
            default:
                throwError("Error", message);
            }
        }
    }

    ~VM() { vm_destroy(_vm); }

    bool tick(vm_uint32_t elapsedMs) { return !!vm_tick(_vm, elapsedMs); }

    [[nodiscard]] std::optional<vm_script_h> loadScript(const Bytecode& code) {
        const auto buffer = readByteBuffer(code);
        auto result = vm_load_script_from_memory(_vm, (const vm_char_t*)buffer.data(), buffer.size());
        return result.handle != 0 ? std::make_optional(result) : std::nullopt;
        return std::nullopt;
    }

    [[nodiscard]] std::optional<vm_thread_h> runThread(vm_script_h script) {
        auto result = vm_run_thread(_vm, script);
        return result.handle != 0 ? std::make_optional(result) : std::nullopt;
    }

    void shutdownThread(vm_thread_h thread) noexcept { vm_shutdown_thread(_vm, thread); }

    [[nodiscard]] vm_thread_state_t getThreadState(vm_thread_h thread) const noexcept {
        return vm_get_thread_state(_vm, thread);
    }

    [[nodiscard]] std::optional<vm_native_h> registerNative(const String& name, NativeCallback callback) {
        const auto argName = name.as<std::string>();
        if (callback.isNull() || callback.isUndefined()) {
            vm_register_native(_vm, argName.c_str(), nullptr, nullptr);
            return std::nullopt;
        }
        if (!isFunction(callback)) {
            throwError("TypeError", "Native callback must be a function");
        }
        auto holder = std::make_unique<NativeCallback>(std::move(callback));
        const auto native = vm_register_native(_vm, argName.c_str(), &VM::nativeCallback, holder.get());
        if (native.handle == 0) {
            throwError("Error", "Failed to register VM native function");
        }
        _nativeCallbacks.insert_or_assign(native.handle, std::move(holder));
        return native;
    }

    void unregisterNative(vm_native_h native) noexcept {
        vm_unregister_native(_vm, native);
        _nativeCallbacks.erase(native.handle);
    }

    [[nodiscard]] ImportCallback getImporter() const noexcept { return _importer; }

    void setImporter(ImportCallback callback) {
        if (callback.isNull() || callback.isUndefined()) {
            _importer = ImportCallback(val::undefined());
            vm_set_importer(_vm, nullptr, nullptr);
            vm_set_release_import(_vm, nullptr, nullptr);
            return;
        }
        if (!isFunction(callback)) {
            throwError("TypeError", "Importer must be a function or undefined");
        }
        _importer = std::move(callback);
        vm_set_importer(_vm, &VM::importCallback, this);
        vm_set_release_import(_vm, &VM::releaseImportCallbackT, this);
    }

    [[nodiscard]] vm_uint32_t getMaxIterationsPerStep() const noexcept { return vm_get_max_iterations_per_step(_vm); }

    void setMaxIterationsPerStep(vm_uint32_t maxIterations) noexcept {
        if (maxIterations <= 0) {
            throwError("RangeError", "Maximum iterations per step must be greater than zero");
        }
        vm_set_max_iterations_per_step(_vm, maxIterations);
    }

    [[nodiscard]] LoggerCallback getLogger() const noexcept { return _logger; }

    void setLogger(LoggerCallback callback) {
        if (callback.isNull() || callback.isUndefined()) {
            _logger = LoggerCallback(val::undefined());
            vm_set_logger(_vm, nullptr, nullptr);
            return;
        }
        if (!isFunction(callback)) {
            throwError("TypeError", "Logger must be a function or undefined");
        }
        _logger = std::move(callback);
        vm_set_logger(_vm, &VM::loggerCallback, this);
    }

private:
    static void nativeCallback(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {
        const auto& callback = *static_cast<val*>(data);
        const auto* func = vm_reflect_native_func(vm, native);
        auto args = val::array();
        args.call<void>("push", thread);
        args.call<void>("push", native);
        if (func) {
            for (vm_uint16_t i = 0; i < func->param_count; ++i) {
                args.call<void>("push", valueToJs(vm, thread, func->params[i].type, func->params[i].slot_index));
            }
        } else {
            for (vm_uint16_t i = 0; i < argCount; ++i) {
                args.call<void>("push", valueToJs(vm, vm_get_thread_arg(vm, thread, i)));
            }
        }
        const auto result = val::global("Reflect").call<val>("apply", callback, val::undefined(), args);
        if (!result.isUndefined()) {
            if (func && func->return_type) {
                valueFromJs(vm, thread, result, *func->return_type, 0);
            }
        }
    }

    [[nodiscard]] static vm_bytecode_t* importCallback(vm_t /* vm */, vm_utf8_t module, vm_data_t data) {
        const auto& self = *static_cast<VM*>(data);
        const auto argModule = String(val::u8string(module));
        auto result = self._importer(argModule);
        if (result.isNull() || result.isUndefined()) {
            return nullptr;
        }
        const auto buffer = readByteBuffer(result);
        auto bytecode = new vm_char_t[buffer.size()];
        memcpy(bytecode, buffer.data(), buffer.size());
        return new vm_bytecode_t{bytecode, static_cast<vm_uint32_t>(buffer.size())};
    }

    static void releaseImportCallbackT(vm_t /* vm */, vm_bytecode_t* bytecode, vm_data_t /* data */) {
        if (bytecode) {
            delete[] bytecode->data;
            delete bytecode;
        }
    }

    static void
    loggerCallback(vm_t vm, vm_thread_h thread, vm_uint32_t instructionPos, vm_utf8_t message, vm_data_t data) {
        const auto& self = *static_cast<VM*>(data);
        auto arg0 = val::object();
        arg0.set("handle", thread.handle);
        auto str = String(val::u8string(message));
        self._logger(thread, instructionPos, str);
    }

    [[nodiscard]] static val valueToJs(vm_t vm, const vm_value_t& value) {
        switch (value.type) {
        case VM_VALUE_TYPE_BOOL:
            return val(value.b != 0);
        case VM_VALUE_TYPE_INT:
            return val(value.i32);
        case VM_VALUE_TYPE_FLOAT:
            return val(value.f32);
        case VM_VALUE_TYPE_STRING:
            return val::u8string(vm_get_string(vm, value.str, nullptr));
        case VM_VALUE_TYPE_UNKNOWN:
        default:
            return val::undefined();
        }
    }

    [[nodiscard]] static val
    valueToJs(vm_t vm, vm_thread_h thread, const vm_reflect_type_t& type, vm_uint32_t baseSlot) {
        if (type.structure) {
            auto object = val::object();
            for (vm_uint16_t i = 0; i < type.structure->field_count; ++i) {
                const auto& field = type.structure->fields[i];
                object.set(field.name, valueToJs(vm, thread, field.type, baseSlot + field.slot_index));
            }
            return object;
        }
        return valueToJs(vm, vm_get_thread_arg(vm, thread, baseSlot));
    }

    [[nodiscard]] static vm_value_t valueFromJs(vm_t vm, const val& value, vm_value_type_t targetType) {
        if (value.isUndefined()) {
            return {};
        }
        if (value.isTrue() || value.isFalse()) {
            return vm_value_t{.type = VM_VALUE_TYPE_BOOL, .b = value.as<bool>()};
        }
        if (value.isNumber()) {
            const auto number = value.as<double>();
            if (targetType == VM_VALUE_TYPE_FLOAT) {
                return vm_value_t{.type = VM_VALUE_TYPE_FLOAT, .f32 = static_cast<vm_float32_t>(number)};
            }
            return vm_value_t{.type = VM_VALUE_TYPE_INT, .i32 = static_cast<vm_sint32_t>(number)};
        }
        if (value.isString()) {
            const auto text = value.as<std::string>();
            const auto string = vm_intern_string(vm, text.c_str());
            if (string.handle == 0) {
                throwError("RangeError", "Failed to intern VM string");
            }
            return vm_value_t{.type = VM_VALUE_TYPE_STRING, .str = string};
        }
        throwError("TypeError", "Native callbacks must return a boolean, number, string, or undefined");
    }

    static void
    valueFromJs(vm_t vm, vm_thread_h thread, const val& value, const vm_reflect_type_t& type, vm_uint32_t baseSlot) {
        if (type.structure) {
            for (vm_uint16_t i = 0; i < type.structure->field_count; ++i) {
                const auto& field = type.structure->fields[i];
                valueFromJs(vm, thread, value[field.name], field.type, baseSlot + field.slot_index);
            }
        } else {
            const auto result = valueFromJs(vm, value, type.primitive_type);
            vm_set_thread_result(vm, thread, baseSlot, &result);
        }
    }

    vm_t _vm{};
    std::unordered_map<vm_uint32_t, std::unique_ptr<NativeCallback>> _nativeCallbacks;
    ImportCallback _importer{val::undefined()};
    LoggerCallback _logger{val::undefined()};
};

EMSCRIPTEN_BINDINGS(adv_vm) {
    register_type<String>("string");
    register_type<Bytecode>("Bytecode", "ArrayBuffer|Uint8Array|Uint8ClampedArray|Int8Array|string");
    register_type<NativeCallback>("NativeCallback", "(thread: Thread, native: Native, ...args: any[]) => void");
    register_type<ImportCallback>("ImportCallback", "(module: string) => Bytecode");
    register_type<LoggerCallback>(
        "LoggerCallback", "(thread: Thread, instructionPos: number, message: string) => void");

    register_optional<vm_script_h>();
    register_optional<vm_thread_h>();
    register_optional<vm_native_h>();

    enum_<vm_thread_state_t>("ThreadState")
        .value("DEAD", VM_THREAD_STATE_DEAD)
        .value("RUNNING", VM_THREAD_STATE_RUNNING)
        .value("WAITING", VM_THREAD_STATE_WAITING);

    function("version", &version);

    value_object<vm_script_h>("Script").field("handle", &vm_script_h::handle);
    value_object<vm_thread_h>("Thread").field("handle", &vm_thread_h::handle);
    value_object<vm_native_h>("Native").field("handle", &vm_native_h::handle);

    class_<VM>("VM")
        .constructor<>()
        .function("tick(elapsedMs)", &VM::tick)
        .function("loadScript(code)", &VM::loadScript)
        .function("runThread(script)", &VM::runThread)
        .function("shutdownThread(thread)", &VM::shutdownThread)
        .function("getThreadState(thread)", &VM::getThreadState)
        .function("registerNative(name, func)", &VM::registerNative)
        .function("unregisterNative(native)", &VM::unregisterNative)
        .property("importer", &VM::getImporter, &VM::setImporter)
        .property("maxIterationsPerStep", &VM::getMaxIterationsPerStep, &VM::setMaxIterationsPerStep)
        .property("logger", &VM::getLogger, &VM::setLogger);
}
