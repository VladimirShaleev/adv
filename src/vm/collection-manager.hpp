#ifndef VM_COLLECTION_MANAGER_HPP
#define VM_COLLECTION_MANAGER_HPP

#include "cache.hpp"

namespace vm {

class NativeManager;

struct Collection {
    struct Handle {
        vm_uint32_t handle;
    };

    struct SlotInfo {
        vm_uint16_t type : 4;
        vm_uint16_t managedSlot : 12;
    };

    template <size_t N>
    using Page = std::array<vm_uint32_t, N>;
    using Map16 = std::unordered_map<vm_value_t, Page<16>>;
    using Map32 = std::unordered_map<vm_value_t, Page<32>>;
    using Map64 = std::unordered_map<vm_value_t, Page<64>>;
    using Map128 = std::unordered_map<vm_value_t, Page<128>>;
    using Map256 = std::unordered_map<vm_value_t, Page<256>>;
    using Vector = std::vector<vm_uint32_t>;

    vm_uint16_t itemSize{};
    vm_uint16_t managedSlotCount{};
    std::vector<SlotInfo> slotInfos{};
    vm_uint8_t gcIteration{};
    std::variant<Vector, Map16, Map32, Map64, Map128, Map256> data;
};

using CollectionPool = utils::Pool<Collection, utils::StartWithOneIndex>;

class CollectionManager {
public:
    explicit CollectionManager(Cache& cache) noexcept;

    void registerBuiltins(NativeManager& nativeManager) noexcept;

    [[nodiscard]] bool isValidHandle(Collection::Handle handle) const noexcept;
    [[nodiscard]] bool contains(Collection::Handle handle, const vm_value_t& key) noexcept;
    [[nodiscard]] bool remove(Collection::Handle handle, const vm_value_t& key) noexcept;
    [[nodiscard]] vm_sint32_t length(Collection::Handle handle) const noexcept;
    void clear(Collection::Handle handle) noexcept;
    [[nodiscard]] Collection::Handle copy(Collection::Handle handle);
    [[nodiscard]] vm_array_h arraySlice(vm_array_h array, vm_uint32_t startItem, vm_uint32_t itemCount);
    [[nodiscard]] bool sortArray(vm_array_h array) noexcept;
    [[nodiscard]] bool reverseArray(vm_array_h array) noexcept;
    [[nodiscard]] vm_sint32_t arrayBound(vm_array_h array, const vm_value_t* value, vm_uint16_t valueSlots, bool upper) const noexcept;
    [[nodiscard]] bool get(Collection::Handle handle, const vm_value_t& key, vm_value_t* dest) noexcept;
    [[nodiscard]] vm_uint32_t getKeys(Collection::Handle handle, vm_value_t* keys, vm_uint32_t keyCapacity) const noexcept;
    bool set(Collection::Handle handle, const vm_value_t& key, const vm_value_t* value) noexcept;
    [[nodiscard]] vm_array_h mapItems(vm_map_h map, bool keys);
    [[nodiscard]] vm_array_h newArray(vm_uint16_t itemSize) noexcept;
    [[nodiscard]] vm_map_h newMap(vm_uint16_t itemSize) noexcept;
    [[nodiscard]] vm_uint16_t getItemSize(Collection::Handle handle) const noexcept;

    CollectionPool& collections() noexcept;
    void setGcIteration(vm_uint8_t gcIteration) noexcept;

    [[nodiscard]] static vm_value_t valueFromRaw(vm_value_type_t type, vm_uint32_t raw) noexcept;
    [[nodiscard]] static vm_uint32_t rawFromValue(const vm_value_t& value) noexcept;

private:
    [[nodiscard]] int compareValues(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept;

    static void builtinCollectionContains(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionRemove(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionLength(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionCopy(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionClear(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinArraySort(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinArrayReverse(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static std::pair<vm_uint16_t, vm_uint16_t>
    builtinArrayBoundSlots(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinArrayLowerbound(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinArrayUpperbound(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinArrayBound(vm_t vm, vm_thread_h thread, vm_data_t data, bool upper);
    static std::pair<vm_uint16_t, vm_uint16_t>
    builtinCollectionGetSlots(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionGet(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static std::pair<vm_uint16_t, vm_uint16_t>
    builtinCollectionSetSlots(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinCollectionSet(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinMapKeys(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinMapValues(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinNewArray(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
    static void builtinNewMap(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);

    Cache& _cache;
    vm_uint8_t _gcIteration{};
    CollectionPool _collections;
};

} // namespace vm

#endif // VM_COLLECTION_MANAGER_HPP
