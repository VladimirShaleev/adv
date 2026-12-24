#include <fmt/format.h>

#include <cmath>
#include <limits>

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

    ~VM() {
        vm_destroy(_vm);
    }

    bool tick(vm_uint32_t elapsedMs) {
        return !!vm_tick(_vm, elapsedMs);
    }

    [[nodiscard]] std::optional<vm_script_h> loadScript(const Bytecode& code) {
        const auto buffer = readByteBuffer(code);
        auto result = vm_load_script_from_memory(_vm, (const vm_char_t*)buffer.data(), buffer.size());
        return result.handle != 0 ? std::make_optional(result) : std::nullopt;
    }

    [[nodiscard]] std::optional<vm_thread_h> runThread(vm_script_h script) {
        auto result = vm_run_thread(_vm, script);
        return result.handle != 0 ? std::make_optional(result) : std::nullopt;
    }

    void shutdownThread(vm_thread_h thread) noexcept {
        vm_shutdown_thread(_vm, thread);
    }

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

    [[nodiscard]] ImportCallback getImporter() const noexcept {
        return _importer;
    }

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

    [[nodiscard]] vm_uint32_t getMaxIterationsPerStep() const noexcept {
        return vm_get_max_iterations_per_step(_vm);
    }

    void setMaxIterationsPerStep(vm_uint32_t maxIterations) noexcept {
        if (maxIterations <= 0) {
            throwError("RangeError", "Maximum iterations per step must be greater than zero");
        }
        vm_set_max_iterations_per_step(_vm, maxIterations);
    }

    [[nodiscard]] vm_uint32_t getGcInterval() const noexcept {
        return vm_get_gc_interval(_vm);
    }

    void setGcInterval(vm_uint32_t interval) noexcept {
        vm_set_gc_interval(_vm, interval);
    }

    [[nodiscard]] bool getGcMultithreaded() const noexcept {
        return vm_get_gc_multithreaded(_vm) != 0;
    }

    void setGcMultithreaded(bool enabled) noexcept {
        vm_set_gc_multithreaded(_vm, enabled);
    }

    [[nodiscard]] vm_statistics_t getStatistics() const noexcept {
        vm_statistics_t statistics{};
        vm_get_statistics(_vm, &statistics);
        return statistics;
    }

    [[nodiscard]] LoggerCallback getLogger() const noexcept {
        return _logger;
    }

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
                const auto& param = func->params[i];
                std::vector<vm_value_t> slots(param.slot_count);
                for (vm_uint16_t slot = 0; slot < param.slot_count; ++slot) {
                    slots[slot] = vm_get_native_arg(vm, native, param.slot_index + slot);
                }
                args.call<void>("push", valueToJs(vm, slots.data(), param.type));
            }
        } else {
            for (vm_uint16_t i = 0; i < argCount; ++i) {
                args.call<void>("push", valueToJs(vm, vm_get_native_arg(vm, native, i)));
            }
        }
        const auto result = val::global("Reflect").call<val>("apply", callback, val::undefined(), args);
        if (!result.isUndefined()) {
            if (func && func->return_type) {
                validateValueFromJs(result, *func->return_type);
                const auto slots = valueFromJs(vm, result, *func->return_type);
                if (slots.size() != func->return_slot_count) {
                    throwError("TypeError", "Native callback return value does not match its reflected slot layout");
                }
                for (vm_uint16_t i = 0; i < func->return_slot_count; ++i) {
                    vm_set_native_result(vm, native, i, &slots[i]);
                }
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

    static void loggerCallback(vm_t vm, vm_thread_h thread, vm_uint32_t instructionPos, vm_utf8_t message, vm_data_t data) {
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

    [[nodiscard]] static vm_uint16_t slotCount(const vm_reflect_type_t& type) {
        if (type.structure) {
            return type.structure->slot_count;
        }
        if (type.collection || type.primitive_type != VM_VALUE_TYPE_UNKNOWN) {
            return 1;
        }
        return 0;
    }

    [[nodiscard]] static bool isJsObject(const val& value) {
        if (value.isNull()) {
            return false;
        }
        const auto tag = val::global("Object")["prototype"]["toString"].call<val>("call", value).as<std::string>();
        return tag == "[object Object]";
    }

    [[nodiscard]] static val valueToJs(vm_t vm, const vm_value_t* slots, const vm_reflect_type_t& type) {
        if (type.structure) {
            auto object = val::object();
            for (vm_uint16_t i = 0; i < type.structure->field_count; ++i) {
                const auto& field = type.structure->fields[i];
                object.set(field.name, valueToJs(vm, slots + field.slot_index, field.type));
            }
            return object;
        }

        if (slotCount(type) == 0) {
            return val::undefined();
        }

        if (type.collection) {
            if (!type.collection->value_type) {
                throwError("TypeError", "Reflected collection is missing its value type");
            }
            if (slots[0].type == VM_VALUE_TYPE_UNKNOWN) {
                return val::undefined();
            }
            const auto& collection = slots[0];
            const vm_uint16_t itemSlots = slotCount(*type.collection->value_type);
            if (itemSlots == 0) {
                throwError("TypeError", "Collection item type has no VM slots");
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_ARRAY) {
                if (collection.type != VM_VALUE_TYPE_ARRAY) {
                    throwError("TypeError", "Reflected array value is not a VM array");
                }
                const auto itemCount = vm_value_collection_length(vm, &collection);
                auto result = val::array();
                std::vector<vm_value_t> item(itemSlots);
                for (vm_uint32_t i = 0; i < itemCount; ++i) {
                    const vm_value_t key{.type = VM_VALUE_TYPE_INT, .i32 = static_cast<vm_sint32_t>(i)};
                    if (vm_value_collection_get(vm, &collection, &key, item.data(), itemSlots) == 0) {
                        result.call<void>("push", val::undefined());
                    } else {
                        result.call<void>("push", valueToJs(vm, item.data(), *type.collection->value_type));
                    }
                }
                return result;
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MAP) {
                if (collection.type != VM_VALUE_TYPE_MAP) {
                    throwError("TypeError", "Reflected map value is not a VM map");
                }
                const auto keyCount = vm_value_collection_length(vm, &collection);
                std::vector<vm_value_t> keys(keyCount);
                if (keyCount != 0 && vm_value_map_copy_keys(vm, &collection, keys.data(), keyCount) != keyCount) {
                    throwError("TypeError", "Failed to read VM map keys");
                }
                auto result = val::global("Map").new_();
                std::vector<vm_value_t> item(itemSlots);
                for (const auto& key : keys) {
                    if (vm_value_collection_get(vm, &collection, &key, item.data(), itemSlots) == 0) {
                        throwError("TypeError", "Failed to read VM map value");
                    }
                    result.call<void>("set", valueToJs(vm, key), valueToJs(vm, item.data(), *type.collection->value_type));
                }
                return result;
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MONO) {
                // TODO
                if (collection.type != VM_VALUE_TYPE_MONO) {
                    throwError("TypeError", "Reflected mono value is not a VM mono");
                }
                return valueToJs(vm, &collection, *type.collection->value_type);
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_FUTURE) {
                if (collection.type != VM_VALUE_TYPE_FUTURE) {
                    throwError("TypeError", "Reflected future value is not a VM future");
                }
                // TODO:
            }

            throwError("TypeError", "Unsupported collection kind");
        }

        return valueToJs(vm, slots[0]);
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

    static void validateValueFromJs(const val& value, const vm_reflect_type_t& type) {
        if (value.isUndefined()) {
            return;
        }
        if (type.structure) {
            if (!isJsObject(value)) {
                throwError("TypeError", "Native callback structure values must be objects");
            }
            for (vm_uint16_t i = 0; i < type.structure->field_count; ++i) {
                const auto& field = type.structure->fields[i];
                validateValueFromJs(value[field.name], field.type);
            }
            return;
        }

        if (type.collection) {
            if (!type.collection->value_type) {
                throwError("TypeError", "Reflected collection is missing its value type");
            }
            const auto itemSlots = slotCount(*type.collection->value_type);
            if (itemSlots == 0) {
                throwError("TypeError", "Collection item type has no VM slots");
            }
            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MAP && itemSlots > 256) {
                throwError("RangeError", "VM map values cannot exceed 256 slots");
            }
            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MAP) {
                if (!value.instanceof(val::global("Map"))) {
                    throwError("TypeError", "Native callback map values must be JavaScript Map instances");
                }
                const auto keys = val::global("Array").call<val>("from", value.call<val>("keys"));
                const auto keyCount = keys["length"].as<vm_uint32_t>();
                for (vm_uint32_t i = 0; i < keyCount; ++i) {
                    validateValueFromJs(keys[i], vm_reflect_type_t{.primitive_type = type.primitive_type});
                    validateValueFromJs(value.call<val>("get", keys[i]), *type.collection->value_type);
                }
            } else if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_ARRAY) {
                if (!value.isArray()) {
                    throwError("TypeError", "Native callback array values must be JavaScript arrays");
                }
                const auto itemCount = value["length"].as<vm_uint32_t>();
                if (itemCount > static_cast<vm_uint32_t>(std::numeric_limits<vm_sint32_t>::max())) {
                    throwError("RangeError", "Native callback array exceeds the VM index range");
                }
                for (vm_uint32_t i = 0; i < itemCount; ++i) {
                    validateValueFromJs(value[i], *type.collection->value_type);
                }
            } else if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_FUTURE) {
                // TODO
            } else if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MONO) {
                // TODO
            } else {
                throwError("TypeError", "Unsupported collection kind");
            }
            return;
        }

        switch (type.primitive_type) {
        case VM_VALUE_TYPE_BOOL:
            if (!value.isTrue() && !value.isFalse()) {
                throwError("TypeError", "Native callback boolean values must be booleans");
            }
            break;
        case VM_VALUE_TYPE_INT:
        case VM_VALUE_TYPE_FLOAT:
            if (!value.isNumber()) {
                throwError("TypeError", "Native callback numeric values must be numbers");
            }
            if (type.primitive_type == VM_VALUE_TYPE_INT) {
                const auto number = value.as<double>();
                if (!std::isfinite(number) || number < std::numeric_limits<vm_sint32_t>::min() ||
                    number > std::numeric_limits<vm_sint32_t>::max()) {
                    throwError("RangeError", "Native callback integer value is outside the VM integer range");
                }
            }
            break;
        case VM_VALUE_TYPE_STRING:
            if (!value.isString()) {
                throwError("TypeError", "Native callback string values must be strings");
            }
            break;
        default:
            throwError("TypeError", "Native callback value has an unsupported reflected type");
        }
    }

    [[nodiscard]] static std::vector<vm_value_t> valueFromJs(vm_t vm, const val& value, const vm_reflect_type_t& type) {
        std::vector<vm_value_t> slots(slotCount(type));
        if (value.isUndefined()) {
            return slots;
        }

        if (type.structure) {
            for (vm_uint16_t i = 0; i < type.structure->field_count; ++i) {
                const auto& field = type.structure->fields[i];
                const auto fieldSlots = valueFromJs(vm, value[field.name], field.type);
                std::copy(fieldSlots.begin(), fieldSlots.end(), slots.begin() + field.slot_index);
            }
            return slots;
        }

        if (type.collection) {
            const auto itemSlots = slotCount(*type.collection->value_type);
            if (itemSlots == 0) {
                throwError("TypeError", "Collection item type has no VM slots");
            }
            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_ARRAY) {
                auto array = vm_value_new_array(vm, itemSlots);
                if (array.type != VM_VALUE_TYPE_ARRAY) {
                    throwError("RangeError", "Failed to create VM array");
                }
                const auto itemCount = value["length"].as<vm_uint32_t>();
                for (vm_uint32_t i = 0; i < itemCount; ++i) {
                    auto item = valueFromJs(vm, value[i], *type.collection->value_type);
                    const vm_value_t key{.type = VM_VALUE_TYPE_INT, .i32 = static_cast<vm_sint32_t>(i)};
                    if (vm_value_collection_set(vm, &array, &key, item.data(), itemSlots) != itemSlots) {
                        throwError("RangeError", "Failed to write VM array item");
                    }
                }
                slots[0] = array;
                return slots;
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MAP) {
                if (itemSlots > 256) {
                    throwError("RangeError", "VM map values cannot exceed 256 slots");
                }
                auto map = vm_value_new_map(vm, itemSlots);
                if (map.type != VM_VALUE_TYPE_MAP) {
                    throwError("RangeError", "Failed to create VM map");
                }
                const auto keys = val::global("Array").call<val>("from", value.call<val>("keys"));
                const auto keyCount = keys["length"].as<vm_uint32_t>();
                for (vm_uint32_t i = 0; i < keyCount; ++i) {
                    const auto jsKey = keys[i];
                    const auto key = valueFromJs(vm, jsKey, type.primitive_type);
                    const auto item = valueFromJs(vm, value.call<val>("get", jsKey), *type.collection->value_type);
                    if (key.type == VM_VALUE_TYPE_UNKNOWN || vm_value_collection_set(vm, &map, &key, item.data(), itemSlots) != itemSlots) {
                        throwError("RangeError", "Failed to write VM map entry");
                    }
                }
                slots[0] = map;
                return slots;
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_FUTURE) {
                // TODO
            }

            if (type.collection->kind == VM_REFLECT_COLLECTION_KIND_MONO) {
                // TODO
            }

            throwError("TypeError", "Unsupported collection kind");
        }

        slots[0] = valueFromJs(vm, value, type.primitive_type);
        return slots;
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
    register_type<LoggerCallback>("LoggerCallback", "(thread: Thread, instructionPos: number, message: string) => void");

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
    value_object<vm_statistics_t>("Statistics")
        .field(
            "gcHeapHasStatistics",
            +[](const vm_statistics_t& s) { return s.gc_heap_has_statistics != 0; },
            +[](vm_statistics_t&, bool) { throwReadOnly(); })
        .field(
            "gcHeapReservedBytes",
            +[](const vm_statistics_t& s) { return s.gc_heap_reserved_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "gcHeapUsedBytes",
            +[](const vm_statistics_t& s) { return s.gc_heap_used_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "gcHeapFreedBytes",
            +[](const vm_statistics_t& s) { return s.gc_heap_freed_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "gcMarkTimeNs",
            +[](const vm_statistics_t& s) { return s.gc_mark_time_ns; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "gcSweepTimeNs",
            +[](const vm_statistics_t& s) { return s.gc_sweep_time_ns; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "moduleCount",
            +[](const vm_statistics_t& s) { return s.module_count; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "moduleBytecodeBytes",
            +[](const vm_statistics_t& s) { return s.module_bytecode_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "threadCapacity",
            +[](const vm_statistics_t& s) { return s.thread_capacity; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "threadLiveCount",
            +[](const vm_statistics_t& s) { return s.thread_live_count; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "stackReservedBytes",
            +[](const vm_statistics_t& s) { return s.stack_reserved_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field(
            "stackUsedBytes",
            +[](const vm_statistics_t& s) { return s.stack_used_bytes; },
            +[](vm_statistics_t&, vm_uint64_t) { throwReadOnly(); })
        .field("globalsBytes", +[](const vm_statistics_t& s) { return s.globals_bytes; }, +[](vm_statistics_t&, vm_uint64_t) {
        throwReadOnly();
    }).field("reflectionBytes", +[](const vm_statistics_t& s) { return s.reflection_bytes; }, +[](vm_statistics_t&, vm_uint64_t) {
        throwReadOnly();
    });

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
        .property("gcInterval", &VM::getGcInterval, &VM::setGcInterval)
        .property("gcMultithreaded", &VM::getGcMultithreaded, &VM::setGcMultithreaded)
        .property("statistics", &VM::getStatistics)
        .property("logger", &VM::getLogger, &VM::setLogger);
}
