#ifndef VM_NATIVE_MANAGER_HPP
#define VM_NATIVE_MANAGER_HPP

#include "cache.hpp"

namespace vm {

typedef std::pair<vm_uint16_t, vm_uint16_t> (*CalcSlotsCallback)(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);

struct Native {
    vm_string_h name;
    vm_script_h script;
    vm_native_callback_t func;
    CalcSlotsCallback calcSlots;
    vm_data_t data;
    vm_uint16_t paramSlotCount;
    vm_uint16_t returnSlotCount;
};

class NativeManager {
public:
    NativeManager(Cache& cache) noexcept;

    void addNatives(vm_script_h script, std::span<const uint8_t> bytecode);

    [[nodiscard]] const Native* func(vm_native_h native) const noexcept;

    [[nodiscard]] vm_native_h find(std::string_view name) const noexcept;

    [[nodiscard]] vm_native_h registerFunc(
        std::string_view name,
        vm_native_callback_t func,
        vm_data_t data,
        CalcSlotsCallback calcSlots = nullptr) noexcept;

    [[nodiscard]] vm_script_h script(vm_native_h native) const noexcept;

    [[nodiscard]] const vm_reflect_func_t* reflect(vm_native_h native, std::span<const uint8_t> bytecode);

    void unregisterFunc(vm_native_h native) noexcept;

    void fetchStatistics(vm_memory_statistics_t& statistics) const noexcept;

private:
    void addNative(vm_script_h script, std::string_view name, vm_uint16_t paramSlotCount, vm_uint16_t returnSlotCount);

    struct FuncReflect : vm_reflect_func_t {
        struct StructReflect {
            vm_reflect_struct_t info{};
            std::string name;
            std::vector<std::string> fieldNames;
            std::vector<vm_reflect_field_t> fields;
            std::vector<vm_uint32_t> fieldTypes;
        };

        struct CollectionReflect {
            vm_reflect_collection_t info{};
            vm_reflect_type_t valueType{};
        };

        std::string nameFunc;
        std::vector<StructReflect> structures;
        std::vector<std::unique_ptr<CollectionReflect>> collections;
        std::vector<std::string> linearParamNames;
        std::vector<vm_reflect_param_t> linearParams;
        vm_reflect_type_t reflectedReturn{};
        vm_uint16_t reflectedReturnSlotCount{};
        bool hasReturn{};

        [[nodiscard]] const vm_reflect_func_t* fill() noexcept;
        [[nodiscard]] vm_uint64_t memoryBytes() const noexcept;
    };

    Cache& _cache;
    utils::FlatMap<vm_string_h, vm_native_h, Native> _natives;
    std::unordered_map<vm_native_h, std::unique_ptr<FuncReflect>> _reflections;
    vm_uint64_t _reflectionBytes{};
};

} // namespace vm

#endif // VM_NATIVE_MANAGER_HPP
