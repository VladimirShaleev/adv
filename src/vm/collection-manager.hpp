#ifndef VM_COLLECTION_MANAGER_HPP
#define VM_COLLECTION_MANAGER_HPP

#include "cache.hpp"

namespace vm {

class NativeManager;

class ItemInfoManager {
public:
    struct ItemInfo {
        vm_string_h itemTypes;
        vm_string_h managedIndices;
    };

    ItemInfo getInfo(std::span<const vm_value_t> values) {
        char types[256]{};
        char managed[256]{};
        size_t managedCount = 0;
        for (size_t i = 0; i < values.size(); ++i) {
            types[i] = static_cast<char>(values[i].type);
            if (utils::isCollection(values[i].type)) {
                managed[managedCount++] = static_cast<char>(i + 1);
            }
        }
        std::string_view typeView(types, values.size());
        std::string_view managedView(managed, managedCount);
        return ItemInfo{_types.insert(typeView), _types.insert(managedView)};
    }

    std::string_view view(vm_string_h typeHandle) const noexcept {
        return _types[typeHandle];
    }

    [[nodiscard]] size_t memoryUsed() const noexcept {
        return _types.memoryUsed();
    }

    [[nodiscard]] size_t memoryReserved() const noexcept {
        return _types.memoryReserved();
    }

    [[nodiscard]] static vm_value_type_t type(std::string_view types, size_t index) noexcept {
        return index < types.size() ? static_cast<vm_value_type_t>(types[index]) : VM_VALUE_TYPE_UNKNOWN;
    }

    [[nodiscard]] static size_t managedIndex(std::string_view managed, size_t index) noexcept {
        return index < managed.size() ? static_cast<size_t>(managed[index]) - 1 : 255;
    }

private:
    utils::StringPool _types;
};

class CollectionManager;

struct ValueHash {
    ValueHash() noexcept = default;
    explicit ValueHash(const CollectionManager* manager) noexcept;
    [[nodiscard]] std::size_t operator()(const vm_value_t& value) const noexcept;
    const CollectionManager* manager{};
};

struct ValueEqual {
    ValueEqual() noexcept = default;
    explicit ValueEqual(const CollectionManager* manager) noexcept;
    [[nodiscard]] bool operator()(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept;
    const CollectionManager* manager{};
};

struct ValueComparator {
    ValueComparator() noexcept = default;
    explicit ValueComparator(const CollectionManager* manager) noexcept;
    [[nodiscard]] int operator()(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept;
    const CollectionManager* manager{};
};

struct Collection {
    struct Handle {
        vm_uint32_t handle;
    };

    struct String {
        std::string str;
        vm_uint32_t codePoints{};
        vm_uint32_t hash{};
        bool isAscii{};
    };

    struct Mono : std::vector<vm_uint32_t> {};

    template <size_t N>
    using Page = std::array<vm_uint32_t, N>;

    template <size_t N>
    using MapN = std::unordered_map<vm_value_t, Page<N>, ValueHash, ValueEqual>;
    using Map16 = MapN<16>;
    using Map32 = MapN<32>;
    using Map64 = MapN<64>;
    using Map128 = MapN<128>;
    using Map256 = MapN<256>;
    using Vector = std::vector<vm_uint32_t, utils::AlignedAllocator<vm_uint32_t>>;

    vm_uint16_t itemSize{};
    vm_string_h itemTypes{};
    vm_string_h managedIndices{};
    vm_uint8_t gcIteration{};
    std::variant<String, Mono, Vector, Map16, Map32, Map64, Map128, Map256> data;
};

using CollectionPool = utils::Pool<Collection>;

class CollectionManager {
public:
    static constexpr vm_uint32_t StringHeapMask = {0x80000000};

    explicit CollectionManager(Cache& cache) noexcept;

    void registerBuiltins(NativeManager& nativeManager) noexcept;

    // clang-format off
    [[nodiscard]]        bool contains(const vm_value_t& value, const vm_value_t* key, vm_uint16_t keySlots) noexcept;
    [[nodiscard]]        bool remove(const vm_value_t& value, const vm_value_t& key) noexcept;
    [[nodiscard]] vm_sint32_t length(const vm_value_t& value) const noexcept;
                         void clear(const vm_value_t& value) noexcept;
    [[nodiscard]]  vm_value_t copy(const vm_value_t& value) noexcept;
    [[nodiscard]] vm_uint16_t get(const vm_value_t& value, const vm_value_t& key, vm_value_t* dest, vm_uint16_t itemSlots) noexcept;
    [[nodiscard]] vm_uint16_t set(const vm_value_t& value, const vm_value_t& key, const vm_value_t* src, vm_uint16_t itemSlots) noexcept;
    [[nodiscard]]   vm_data_t arrayData(const vm_value_t& value, vm_uint32_t* sizeBytes) noexcept;
    [[nodiscard]]  vm_value_t arraySlice(const vm_value_t& value, vm_uint32_t startItem, vm_uint32_t itemCount) noexcept;
    [[nodiscard]]        bool arraySort(const vm_value_t& value) noexcept;
    [[nodiscard]]        bool arrayReverse(const vm_value_t& value) noexcept;
    [[nodiscard]] vm_sint32_t arrayBound(const vm_value_t& value, const vm_value_t* item, vm_uint16_t itemSlots, bool upper) const noexcept;
    [[nodiscard]] vm_uint32_t copyKeys(const vm_value_t& value, vm_value_t* keys, vm_uint32_t keyCapacity) const noexcept;
    [[nodiscard]]  vm_value_t mapItems(const vm_value_t& value, bool keys);
    [[nodiscard]]  vm_value_t newString(std::string_view str) noexcept; // TODO
    [[nodiscard]]  vm_value_t newString(std::string_view str, bool isAscii, vm_uint32_t codePoints) noexcept;
    [[nodiscard]]  vm_value_t newString(std::string_view str, vm_uint32_t hash, bool isAscii, vm_uint32_t codePoints) noexcept;
    [[nodiscard]]  vm_value_t newFuture() noexcept;
    [[nodiscard]]  vm_value_t newMono(vm_uint16_t itemSize) noexcept;
    [[nodiscard]]  vm_value_t newArray(vm_uint16_t itemSize) noexcept;
    [[nodiscard]]  vm_value_t newMap(vm_uint16_t itemSize) noexcept;
    [[nodiscard]] vm_uint16_t getItemSize(const vm_value_t& value) const noexcept;
    // clang-format on

    [[nodiscard]] bool isValidHandle(Collection::Handle handle) const noexcept;
    [[nodiscard]] std::string_view getString(vm_string_h handle) const noexcept;
    [[nodiscard]] std::pair<std::string_view, utils::StringPool::Info> getStringWithInfo(vm_string_h handle) const noexcept;
    [[nodiscard]] CollectionPool& collections() noexcept;
    [[nodiscard]] ItemInfoManager& itemInfoManager() noexcept;
    void setGcIteration(vm_uint8_t gcIteration) noexcept;

    [[nodiscard]] size_t memoryUsed() const noexcept;
    [[nodiscard]] size_t memoryReserved() const noexcept;

    [[nodiscard]] static vm_value_t valueFromRaw(vm_value_type_t type, vm_uint32_t raw) noexcept;
    [[nodiscard]] static vm_uint32_t rawFromValue(const vm_value_t& value) noexcept;

    [[nodiscard]] static Collection::Handle handleFromCollection(const vm_value_t& value) noexcept;
    [[nodiscard]] static vm_value_t valueFromCollection(const Collection::Handle handle, vm_value_type_t type) noexcept;

    [[nodiscard]] static bool isInterned(vm_string_h str) noexcept {
        return (str.handle & StringHeapMask) == 0;
    }

    [[nodiscard]] const Cache& cache() const noexcept {
        return _cache;
    }

    template <typename T>
    [[nodiscard]] consteval static bool isString() noexcept {
        return std::is_same_v<T, Collection::String>;
    }

    template <typename T>
    [[nodiscard]] consteval static bool isLinear() noexcept {
        return std::is_same_v<T, Collection::Vector> || std::is_same_v<T, Collection::Mono>;
    }

private:
    static std::pair<vm_uint16_t, vm_uint16_t>
    builtinCollectionContainsSlots(vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data);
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
    static void builtinArrayBound(vm_t vm, vm_native_h native, vm_data_t data, bool upper);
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
    ItemInfoManager _itemInfoManager;
};

} // namespace vm

#endif // VM_COLLECTION_MANAGER_HPP
