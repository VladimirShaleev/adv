#include "collection-manager.hpp"
#include "native-manager.hpp"

namespace vm {

CollectionManager::CollectionManager(Cache& cache) noexcept : _cache(cache) {
}

void CollectionManager::registerBuiltins(NativeManager& nativeManager) noexcept {
    (void)nativeManager.registerFunc(utils::BuiltinCollectionContains, builtinCollectionContains, this);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionRemove, builtinCollectionRemove, this);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionLength, builtinCollectionLength, this);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionCopy, builtinCollectionCopy, this);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionClear, builtinCollectionClear, this);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionGet, builtinCollectionGet, this, builtinCollectionGetSlots);
    (void)nativeManager.registerFunc(utils::BuiltinCollectionSet, builtinCollectionSet, this, builtinCollectionSetSlots);
    (void)nativeManager.registerFunc(utils::BuiltinMapKeys, builtinMapKeys, this);
    (void)nativeManager.registerFunc(utils::BuiltinMapValues, builtinMapValues, this);
    (void)nativeManager.registerFunc(utils::BuiltinArraySort, builtinArraySort, this);
    (void)nativeManager.registerFunc(utils::BuiltinArrayReverse, builtinArrayReverse, this);
    (void)nativeManager.registerFunc(utils::BuiltinArrayLowerbound, builtinArrayLowerbound, this, builtinArrayBoundSlots);
    (void)nativeManager.registerFunc(utils::BuiltinArrayUpperbound, builtinArrayUpperbound, this, builtinArrayBoundSlots);
    (void)nativeManager.registerFunc(utils::BuiltinNewArray, builtinNewArray, this);
    (void)nativeManager.registerFunc(utils::BuiltinNewMap, builtinNewMap, this);
}

bool CollectionManager::isValidHandle(Collection::Handle handle) const noexcept {
    return handle != Undefined && _collections.contains(handle);
}

bool CollectionManager::contains(Collection::Handle handle, const vm_value_t& key) noexcept {
    if (!isValidHandle(handle)) {
        return false;
    }
    auto collection = _collections.access(handle);
    bool result = false;
    std::visit([&](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (isLinear<CollectionType>()) {
            if (key.type == VM_VALUE_TYPE_INT && key.i32 >= 0 && collection->itemSize > 0) {
                const auto offset = static_cast<uint64_t>(key.i32) * collection->itemSize;
                const auto end = offset + collection->itemSize;
                if (end <= data.size()) {
                    result = true;
                }
            }
        } else {
            result = data.contains(key);
        }
    }, collection->data);
    return result;
}

bool CollectionManager::contains(vm_string_h str, const vm_value_t& key) const noexcept {
    if (key.type == VM_VALUE_TYPE_STRING) {
        const auto sv = _cache.pool.get(str);
        const auto sub = _cache.pool.get(key.str);
        return sv.find(sub) != std::string_view::npos;
    }
    return false;
}

bool CollectionManager::remove(Collection::Handle handle, const vm_value_t& key) noexcept {
    if (!isValidHandle(handle)) {
        return false;
    }
    auto collection = _collections.access(handle);
    bool result = false;
    std::visit([&](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (isLinear<CollectionType>()) {
            const size_t itemSize = collection->itemSize;
            if (key.type == VM_VALUE_TYPE_INT && key.i32 >= 0 && collection->itemSize > 0) {
                const auto offset = static_cast<size_t>(key.i32) * itemSize;
                const auto end = offset + itemSize;
                if (end <= data.size()) {
                    data.erase(data.begin() + offset, data.begin() + offset + itemSize);
                    result = true;
                }
            }
        } else {
            result = data.erase(key) != 0;
        }
    }, collection->data);
    return result;
}

vm_sint32_t CollectionManager::length(Collection::Handle handle) const noexcept {
    if (!isValidHandle(handle)) {
        return 0;
    }
    const auto collection = _collections.access(handle);
    return std::visit([itemSize = collection->itemSize](const auto& data) -> vm_sint32_t {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (std::is_same_v<CollectionType, Collection::Vector>) {
            return itemSize == 0 ? 0 : static_cast<vm_sint32_t>(data.size() / itemSize);
        } else {
            return static_cast<vm_sint32_t>(data.size());
        }
    }, collection->data);
}

vm_sint32_t CollectionManager::length(vm_string_h str) const noexcept {
    return static_cast<vm_sint32_t>(_cache.pool.get(str).length());
}

void CollectionManager::clear(Collection::Handle handle) noexcept {
    if (!isValidHandle(handle)) {
        return;
    }
    auto collection = _collections.access(handle);
    std::visit([](auto& data) { data.clear(); }, collection->data);
}

Collection::Handle CollectionManager::copy(Collection::Handle handle) noexcept {
    if (!isValidHandle(handle)) {
        return Undefined;
    }
    auto source = *_collections.access(handle);
    try {
        auto [copyHandle, destination] = _collections.obtainAndAccess();
        *destination = std::move(source);
        destination->gcIteration = _gcIteration;
        return copyHandle;
    } catch (const std::bad_alloc&) {
        return {};
    }
}

bool CollectionManager::get(vm_string_h str, const vm_value_t& key, vm_value_t* dest) noexcept {
    if (key.type == VM_VALUE_TYPE_INT && dest) {
        auto sv = _cache.pool.get(str);
        if (key.i32 >= 0 && static_cast<size_t>(key.i32) < sv.length()) {
            dest->type = VM_VALUE_TYPE_STRING;
            try {
                dest->str = _cache.pool.insert({&sv[key.i32], 1});
                return true;
            } catch (const std::bad_alloc&) {
                return false;
            }
        }
    }
    return false;
}

bool CollectionManager::get(Collection::Handle handle, const vm_value_t& key, vm_value_t* dest) noexcept {
    if (!isValidHandle(handle) || !dest) {
        return false;
    }
    auto collection = _collections.access(handle);
    auto hasResult = false;
    std::visit([&](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
        if constexpr (isLinear<CollectionType>()) {
            if (key.type == VM_VALUE_TYPE_INT && key.i32 >= 0 && collection->itemSize > 0) {
                const auto offset = static_cast<uint64_t>(key.i32) * collection->itemSize;
                const auto end = offset + collection->itemSize;
                if (end <= data.size()) {
                    for (size_t i = 0; i < collection->itemSize; ++i) {
                        const auto type = _itemInfoManager.type(itemTypes, i);
                        const vm_uint32_t raw = data[static_cast<size_t>(offset) + i];
                        *dest++ = valueFromRaw(type, raw);
                        hasResult = true;
                    }
                }
            }
        } else {
            auto it = data.find(key);
            if (it != data.end()) {
                auto dataPtr = it->second.data();
                for (size_t i = 0; i < collection->itemSize; ++i) {
                    const vm_uint32_t raw = dataPtr[i];
                    const auto type = _itemInfoManager.type(itemTypes, i);
                    *dest++ = valueFromRaw(type, raw);
                    hasResult = true;
                }
            }
        }
    }, collection->data);
    return hasResult;
}

bool CollectionManager::set(Collection::Handle handle, const vm_value_t& key, const vm_value_t* value) noexcept {
    if (!isValidHandle(handle) || !value) {
        return false;
    }
    auto collection = _collections.access(handle);
    auto written = false;
    try {
        if (collection->itemTypes == Undefined) {
            const auto info = _itemInfoManager.getInfo({value, static_cast<size_t>(collection->itemSize)});
            collection->itemTypes = info.itemTypes;
            collection->managedIndices = info.managedIndices;
        } else {
            const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
            for (size_t i = 0; i < collection->itemSize; ++i) {
                const auto type = _itemInfoManager.type(itemTypes, i);
                if (value[i].type != type) {
                    return false;
                }
            }
        }
        std::visit([&](auto& data) {
            using CollectionType = std::decay_t<decltype(data)>;
            const size_t itemSize = collection->itemSize;
            if constexpr (isLinear<CollectionType>()) {
                if (key.type == VM_VALUE_TYPE_INT && key.i32 >= 0 && itemSize > 0) {
                    if constexpr (std::is_same_v<CollectionType, Collection::Mono>) {
                        if (key.i32 != 0) {
                            return;
                        }
                    }
                    const auto offset = static_cast<uint64_t>(key.i32) * itemSize;
                    const auto end = offset + itemSize;
                    if (end > data.size()) {
                        const auto oldSize = data.size();
                        data.resize(static_cast<size_t>(end));
                        if (collection->managedIndices != Undefined) {
                            const auto newSize = end - itemSize;
                            auto managedIndicesView = _itemInfoManager.view(collection->managedIndices);
                            for (size_t item = oldSize; item < newSize; item += itemSize) {
                                for (size_t m = 0; m < managedIndicesView.size(); ++m) {
                                    const auto slot = _itemInfoManager.managedIndex(managedIndicesView, m);
                                    const auto type = value[slot].type;
                                    if (utils::isCollection(type)) {
                                        const auto prototypeHandle = handleFromCollection(value[slot]);
                                        if (prototypeHandle != Undefined) {
                                            const auto prototype = _collections.access(prototypeHandle);
                                            Collection::Handle handle;
                                            switch (type) {
                                            case VM_VALUE_TYPE_FUTURE:
                                                handle = {newFuture(/* TODO */).handle};
                                                break;
                                            case VM_VALUE_TYPE_MONO:
                                                handle = {newMono(prototype->itemSize).handle};
                                                break;
                                            case VM_VALUE_TYPE_ARRAY:
                                                handle = {newArray(prototype->itemSize).handle};
                                                break;
                                            case VM_VALUE_TYPE_MAP:
                                                handle = {newMap(prototype->itemSize).handle};
                                                break;
                                            default:
                                                assert(!"unreachable");
                                                break;
                                            }
                                            auto collection = _collections.access(handle);
                                            collection->itemTypes = prototype->itemTypes;
                                            collection->managedIndices = prototype->managedIndices;
                                            data[item + slot] = handle.handle;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    for (size_t i = 0; i < itemSize; ++i) {
                        data[static_cast<size_t>(offset) + i] = rawFromValue(value[i]);
                    }
                    written = true;
                }
            } else {
                if (key.type > VM_VALUE_TYPE_UNKNOWN && key.type < utils::PrimitiveCount) {
                    using PageType = std::decay_t<decltype(data[vm_value_t{}])>;
                    auto [it, _] = data.emplace(key, PageType{});
                    auto dataPtr = it->second.data();
                    for (size_t i = 0; i < itemSize; ++i) {
                        dataPtr[i] = rawFromValue(value[i]);
                    }
                    written = true;
                }
            }
        }, collection->data);
    } catch (const std::bad_alloc&) {
        return false;
    }
    return written;
}

vm_data_t CollectionManager::arrayData(vm_array_h array, vm_uint32_t* sizeBytes) noexcept {
    if (sizeBytes) {
        *sizeBytes = 0;
    }
    Collection::Handle handle{array.handle};
    if (!isValidHandle(handle)) {
        return nullptr;
    }
    auto collection = _collections.access(handle);
    if (collection->itemSize == 0) {
        return nullptr;
    }
    const auto source = std::get_if<Collection::Vector>(&collection->data);
    if (!source) {
        return nullptr;
    }
    if (sizeBytes) {
        *sizeBytes = source->size() * sizeof(vm_uint32_t);
    }
    return static_cast<vm_data_t>(source->data());
}

vm_array_h CollectionManager::arraySlice(vm_array_h array, vm_uint32_t startItem, vm_uint32_t itemCount) noexcept {
    const Collection::Handle handle{array.handle};
    if (!isValidHandle(handle)) {
        return Undefined;
    }

    const auto sourceCollection = _collections.access(handle);
    const auto source = std::get_if<Collection::Vector>(&sourceCollection->data);
    if (!source) {
        return Undefined;
    }

    const auto itemSize = sourceCollection->itemSize;
    const auto itemCountInSource = itemSize == 0 ? 0 : source->size() / itemSize;
    if (startItem > itemCountInSource) {
        startItem = itemCountInSource;
        itemCount = 0;
    } else if (itemCount > itemCountInSource - startItem) {
        itemCount = itemCountInSource - startItem;
    }

    const auto startSlot = static_cast<uint64_t>(startItem) * itemSize;
    const auto slotCount = static_cast<uint64_t>(itemCount) * itemSize;
    const auto first = source->begin() + static_cast<size_t>(startSlot);
    Collection::Vector sliced(first, first + static_cast<size_t>(slotCount));

    try {
        auto [sliceHandle, destination] = _collections.obtainAndAccess();
        destination->itemSize = itemSize;
        destination->itemTypes = sourceCollection->itemTypes;
        destination->managedIndices = sourceCollection->managedIndices;
        destination->gcIteration = _gcIteration;
        destination->data = std::move(sliced);
        return {sliceHandle.handle};
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

bool CollectionManager::sortArray(vm_array_h array) noexcept {
    const Collection::Handle handle{array.handle};
    if (!isValidHandle(handle)) {
        return false;
    }

    auto collection = _collections.access(handle);
    auto items = std::get_if<Collection::Vector>(&collection->data);
    if (!items) {
        return false;
    }
    const auto itemSize = collection->itemSize;
    if (itemSize == 0) {
        return items->empty();
    }
    if (items->size() % itemSize != 0) {
        return false;
    }
    if (collection->managedIndices != Undefined) {
        return false;
    }
    const auto itemCount = items->size() / itemSize;
    if (itemCount <= 1) {
        return true;
    }

    try {
        std::vector<size_t> order(itemCount);
        for (size_t i = 0; i < itemCount; ++i) {
            order[i] = i;
        }
        auto itemTypes = _itemInfoManager.view(collection->itemTypes);
        std::sort(order.begin(), order.end(), [&](size_t lhsIndex, size_t rhsIndex) {
            const auto lhsOffset = lhsIndex * itemSize;
            const auto rhsOffset = rhsIndex * itemSize;
            for (size_t slot = 0; slot < itemSize; ++slot) {
                const auto type = _itemInfoManager.type(itemTypes, slot);
                const auto lhs = valueFromRaw(type, (*items)[lhsOffset + slot]);
                const auto rhs = valueFromRaw(type, (*items)[rhsOffset + slot]);
                const auto result = compareValues(lhs, rhs);
                if (result != 0) {
                    return result < 0;
                }
            }
            return lhsIndex < rhsIndex;
        });

        Collection::Vector sorted;
        sorted.reserve(items->size());
        for (const auto index : order) {
            const auto first = items->begin() + static_cast<ptrdiff_t>(index * itemSize);
            sorted.insert(sorted.end(), first, first + itemSize);
        }
        items->swap(sorted);
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

bool CollectionManager::reverseArray(vm_array_h array) noexcept {
    const Collection::Handle handle{array.handle};
    if (!isValidHandle(handle)) {
        return false;
    }

    auto collection = _collections.access(handle);
    auto items = std::get_if<Collection::Vector>(&collection->data);
    if (!items) {
        return false;
    }
    const auto itemSize = collection->itemSize;
    if (itemSize == 0) {
        return items->empty();
    }
    if (items->size() % itemSize != 0) {
        return false;
    }

    const auto itemCount = items->size() / itemSize;
    for (size_t left = 0; left < itemCount / 2; ++left) {
        const auto right = itemCount - 1 - left;
        const auto leftBegin = items->begin() + static_cast<ptrdiff_t>(left * itemSize);
        const auto rightBegin = items->begin() + static_cast<ptrdiff_t>(right * itemSize);
        std::swap_ranges(leftBegin, leftBegin + itemSize, rightBegin);
    }
    return true;
}

vm_sint32_t CollectionManager::arrayBound(vm_array_h array, const vm_value_t* value, vm_uint16_t valueSlots, bool upper) const noexcept {
    const Collection::Handle handle{array.handle};
    if (!isValidHandle(handle) || !value) {
        return -1;
    }

    const auto collection = _collections.access(handle);
    const auto items = std::get_if<Collection::Vector>(&collection->data);
    if (!items) {
        return -1;
    }
    const auto itemSize = collection->itemSize;
    if (valueSlots < itemSize) {
        return -1;
    }
    if (itemSize == 0) {
        return items->empty() ? 0 : -1;
    }
    if (items->size() % itemSize != 0) {
        return -1;
    }
    if (collection->managedIndices != Undefined) {
        return -1;
    }
    const auto itemCount = items->size() / itemSize;
    if (itemCount > static_cast<size_t>(std::numeric_limits<vm_sint32_t>::max())) {
        return -1;
    }
    size_t first = 0;
    size_t last = itemCount;
    const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
    while (first < last) {
        const auto middle = (first + last) / 2;
        const auto offset = middle * itemSize;
        int comparison = 0;
        for (vm_uint16_t slot = 0; slot < itemSize; ++slot) {
            const auto type = _itemInfoManager.type(itemTypes, slot);
            const auto& lhs = valueFromRaw(type, (*items)[offset + slot]);
            comparison = compareValues(lhs, value[slot]);
            if (comparison != 0) {
                break;
            }
        }
        if (comparison < 0 || (upper && comparison == 0)) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    return static_cast<vm_sint32_t>(first);
}

vm_uint32_t CollectionManager::copyKeys(vm_map_h map, vm_value_t* keys, vm_uint32_t keyCapacity) const noexcept {
    const Collection::Handle handle{map.handle};
    if (!isValidHandle(handle)) {
        return 0;
    }
    if (!keys) {
        return static_cast<vm_uint32_t>(length(handle));
    }

    const auto collection = _collections.access(handle);
    return std::visit([&](const auto& data) -> vm_uint32_t {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (!isLinear<CollectionType>()) {
            if (keyCapacity < data.size()) {
                return 0;
            }
            vm_uint32_t index = 0;
            for (const auto& [key, _] : data) {
                keys[index++] = key;
            }
            return index;
        }
        return 0;
    }, collection->data);
}

vm_array_h CollectionManager::mapItems(vm_map_h map, bool keys) {
    const Collection::Handle handle{map.handle};
    if (!isValidHandle(handle)) {
        return Undefined;
    }
    const auto source = _collections.access(handle);
    if (std::holds_alternative<Collection::Vector>(source->data)) {
        return Undefined;
    }
    if (!keys && source->itemSize == 0 && length(handle) != 0) {
        return Undefined;
    }
    const auto itemSize = keys ? vm_uint16_t{1} : source->itemSize;
    Collection::Vector items;
    vm_value_type_t keyType = VM_VALUE_TYPE_UNKNOWN;
    try {
        std::visit([&](const auto& data) {
            using CollectionType = std::decay_t<decltype(data)>;
            if constexpr (!isLinear<CollectionType>()) {
                for (const auto& [key, value] : data) {
                    if (keys) {
                        keyType = key.type;
                        items.push_back(rawFromValue(key));
                    } else {
                        items.insert(items.end(), value.begin(), value.begin() + itemSize);
                    }
                }
            }
        }, source->data);
        auto [arrayHandle, destination] = _collections.obtainAndAccess();
        destination->itemSize = itemSize;
        destination->gcIteration = _gcIteration;
        destination->data = std::move(items);
        if (keys) {
            const vm_value_t keyValue = {.type = keyType};
            destination->itemTypes = _itemInfoManager.getInfo({&keyValue, 1}).itemTypes;
        } else {
            destination->itemTypes = source->itemTypes;
            destination->managedIndices = source->managedIndices;
        }
        return {arrayHandle.handle};
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

vm_future_h CollectionManager::newFuture() noexcept {
    try {
        return Undefined; // TODO
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

vm_mono_h CollectionManager::newMono(vm_uint16_t itemSize) noexcept {
    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        collection->data = Collection::Mono{};
        return {handle.handle};
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

vm_array_h CollectionManager::newArray(vm_uint16_t itemSize) noexcept {
    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        collection->data = Collection::Vector{};
        return {handle.handle};
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

vm_map_h CollectionManager::newMap(vm_uint16_t itemSize) noexcept {
    vm_uint16_t sizes[] = {16, 32, 64, 128, 256};
    auto it = std::lower_bound(std::begin(sizes), std::end(sizes), itemSize);
    if (it == std::end(sizes)) {
        return Undefined;
    }
    const auto pageSize = *it;

    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        switch (pageSize) {
        case 16:
            collection->data = Collection::Map16{};
            break;
        case 32:
            collection->data = Collection::Map32{};
            break;
        case 64:
            collection->data = Collection::Map64{};
            break;
        case 128:
            collection->data = Collection::Map128{};
            break;
        case 256:
            collection->data = Collection::Map256{};
            break;
        default:
            assert(!"unreachable code");
            break;
        }
        return {handle.handle};
    } catch (const std::bad_alloc&) {
        return Undefined;
    }
}

vm_uint16_t CollectionManager::getItemSize(Collection::Handle handle) const noexcept {
    return isValidHandle(handle) ? _collections.access(handle)->itemSize : 0;
}

CollectionPool& CollectionManager::collections() noexcept {
    return _collections;
}

ItemInfoManager& CollectionManager::itemInfoManager() noexcept {
    return _itemInfoManager;
}

void CollectionManager::setGcIteration(vm_uint8_t gcIteration) noexcept {
    _gcIteration = gcIteration;
}

size_t CollectionManager::memoryUsed() const noexcept {
    return _collections.memoryUsed() + _itemInfoManager.memoryUsed();
}

size_t CollectionManager::memoryReserved() const noexcept {
    return _collections.memoryReserved() + _itemInfoManager.memoryReserved();
}

vm_value_t CollectionManager::valueFromRaw(vm_value_type_t type, vm_uint32_t raw) noexcept {
    // clang-format off
    return {utils::accept(type, utils::visitor{
        [](Tag<VM_VALUE_TYPE_UNKNOWN>, auto)        { return vm_value_t{}; },
        [](Tag<VM_VALUE_TYPE_BOOL>   tag, auto raw) { return vm_value_t{.type = tag.type, .b   = static_cast<vm_bool_t>(raw) }; },
        [](Tag<VM_VALUE_TYPE_INT>    tag, auto raw) { return vm_value_t{.type = tag.type, .i32 = static_cast<vm_sint32_t>(raw) }; },
        [](Tag<VM_VALUE_TYPE_FLOAT>  tag, auto raw) { return vm_value_t{.type = tag.type, .f32 = std::bit_cast<vm_float32_t>(raw) }; },
        [](Tag<VM_VALUE_TYPE_STRING> tag, auto raw) { return vm_value_t{.type = tag.type, .str = {raw} }; },
        [](auto tag, auto raw)                      { return valueFromCollection({raw}, tag.type); }
    }, raw)};
    // clang-format on
}

vm_uint32_t CollectionManager::rawFromValue(const vm_value_t& value) noexcept {
    // clang-format off
    return {utils::acceptValue(value, utils::visitor{
        [](std::monostate)       { return static_cast<vm_uint32_t>(0); },
        [](bool value)           { return static_cast<vm_uint32_t>(value); },
        [](vm_sint32_t value)    { return static_cast<vm_uint32_t>(value); },
        [](vm_float32_t value)   { return std::bit_cast<vm_uint32_t>(value); },
        [](IsHandle auto handle) { return handle.handle; }, 
        [](auto)                 { assert(!"unreachable code"); return static_cast<vm_uint32_t>(0); }
        })};
    // clang-format on
}

Collection::Handle CollectionManager::handleFromCollection(const vm_value_t& value) noexcept {
    return {utils::acceptValue(value, utils::visitor{[](IsCollectionHandle auto handle) { return handle.handle; }, [](auto) {
        assert(!"unreachable code");
        return static_cast<vm_uint32_t>(0);
    }})};
}

vm_value_t CollectionManager::valueFromCollection(const Collection::Handle handle, vm_value_type_t type) noexcept {
    // clang-format off
    return utils::accept(type, utils::visitor{
        [](Tag<VM_VALUE_TYPE_FUTURE> tag, auto h) { return vm_value_t{.type = tag.type, .fut = { h }}; },
        [](Tag<VM_VALUE_TYPE_MONO>   tag, auto h) { return vm_value_t{.type = tag.type, .mon = { h }}; },
        [](Tag<VM_VALUE_TYPE_ARRAY>  tag, auto h) { return vm_value_t{.type = tag.type, .arr = { h }}; },
        [](Tag<VM_VALUE_TYPE_MAP>    tag, auto h) { return vm_value_t{.type = tag.type, .map = { h }}; },
        [](auto, auto)                            { assert(!"unreachable code"); return vm_value_t{}; }
    }, handle.handle);
    // clang-format on
}

int CollectionManager::compareValues(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept {
    if (lhs.type != rhs.type) {
        return static_cast<int>(lhs.type) < static_cast<int>(rhs.type) ? -1 : 1;
    }
    switch (lhs.type) {
    case VM_VALUE_TYPE_UNKNOWN:
        return 0;
    case VM_VALUE_TYPE_BOOL:
        return (lhs.b != 0) == (rhs.b != 0) ? 0 : lhs.b != 0 ? 1 : -1;
    case VM_VALUE_TYPE_INT:
        return lhs.i32 < rhs.i32 ? -1 : lhs.i32 > rhs.i32 ? 1 : 0;
    case VM_VALUE_TYPE_FLOAT: {
        const auto lhsNan = std::isnan(lhs.f32);
        const auto rhsNan = std::isnan(rhs.f32);
        if (lhsNan || rhsNan) {
            return lhsNan == rhsNan ? 0 : lhsNan ? 1 : -1;
        }
        return lhs.f32 < rhs.f32 ? -1 : lhs.f32 > rhs.f32 ? 1 : 0;
    }
    case VM_VALUE_TYPE_STRING: {
        const auto result = _cache.pool[lhs.str].compare(_cache.pool[rhs.str]);
        return result < 0 ? -1 : result > 0 ? 1 : 0;
    }
    default:
        return 0;
    }
}

void CollectionManager::builtinCollectionContains(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    const auto key = vm_get_native_arg(vm, native, 1);
    bool contains = false;
    if (utils::isCollection(collection.type)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        contains = manager->contains(handleFromCollection(collection), key);
    } else if (collection.type == VM_VALUE_TYPE_STRING) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        contains = manager->contains(collection.str, key);
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_BOOL, .b = contains};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionRemove(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    const auto key = vm_get_native_arg(vm, native, 1);
    bool removed = false;
    if (utils::isCollection(collection.type)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        removed = manager->remove(handleFromCollection(collection), key);
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_BOOL, .b = removed};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionLength(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    vm_sint32_t size = 0;
    if (utils::isCollection(collection.type)) {
        size = utils::aliasCast<CollectionManager*>(data)->length(handleFromCollection(collection));
    } else if (collection.type == VM_VALUE_TYPE_STRING) {
        size = utils::aliasCast<CollectionManager*>(data)->length(collection.str);
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_INT, .i32 = size};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionCopy(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    vm_value_t result{};
    if (utils::isCollection(collection.type)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        const auto handle = handleFromCollection(collection);
        result = valueFromCollection(manager->copy(handle), collection.type);
    }
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionClear(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    if (utils::isCollection(collection.type)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        manager->clear(handleFromCollection(collection));
    }
}

void CollectionManager::builtinArraySort(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto array = vm_get_native_arg(vm, native, 0); array.type == VM_VALUE_TYPE_ARRAY) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        (void)manager->sortArray(array.arr);
    }
}

void CollectionManager::builtinArrayReverse(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto array = vm_get_native_arg(vm, native, 0); array.type == VM_VALUE_TYPE_ARRAY) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        (void)manager->reverseArray(array.arr);
    }
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinArrayBoundSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto array = vm_get_native_stack_n(vm, native, 1, 1);
    vm_uint16_t itemSize = 0;
    if (array && array->type == VM_VALUE_TYPE_ARRAY) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        const auto handle = Collection::Handle{array->arr.handle};
        itemSize = manager->getItemSize(handle);
    }
    return {1 + itemSize, 1};
}

void CollectionManager::builtinArrayBound(vm_t vm, vm_native_h native, vm_data_t data, bool upper) {
    const auto array = vm_get_native_stack_n(vm, native, 1, 1);
    auto manager = utils::aliasCast<CollectionManager*>(data);
    vm_sint32_t bound = -1;
    if (array && array->type == VM_VALUE_TYPE_ARRAY && manager->isValidHandle(Collection::Handle{array->arr.handle})) {
        const auto itemSize = manager->getItemSize(Collection::Handle{array->arr.handle});
        if (itemSize == std::numeric_limits<vm_uint16_t>::max()) {
            const vm_value_t result{.type = VM_VALUE_TYPE_INT, .i32 = bound};
            vm_set_native_result(vm, native, 0, &result);
            return;
        }
        const auto value = vm_get_native_stack_n(vm, native, static_cast<vm_uint16_t>(1 + itemSize), itemSize);
        bound = manager->arrayBound(array->arr, value, itemSize, upper);
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_INT, .i32 = bound};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinArrayLowerbound(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    builtinArrayBound(vm, native, data, false);
}

void CollectionManager::builtinArrayUpperbound(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    builtinArrayBound(vm, native, data, true);
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionGetSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_stack_n(vm, native, 2, 1);
    vm_uint16_t itemSize = 0;
    if (collection) {
        if (utils::isCollection(collection->type)) {
            auto manager = utils::aliasCast<CollectionManager*>(data);
            itemSize = manager->getItemSize(handleFromCollection(*collection));
        } else if (collection->type == VM_VALUE_TYPE_STRING) {
            itemSize = 1;
        }
    }
    return {2, itemSize};
}

void CollectionManager::builtinCollectionGet(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
        if (utils::isCollection(collection->type)) {
            const auto& key = *vm_get_native_stack_n(vm, native, 1, 1);
            auto manager = utils::aliasCast<CollectionManager*>(data);
            const auto handle = handleFromCollection(*collection);
            if (manager->isValidHandle(handle)) {
                auto itemSize = manager->getItemSize(handle);
                auto dest = vm_get_native_stack_n(vm, native, 0, itemSize);
                (void)manager->get(handle, key, dest);
            }
        } else if (collection->type == VM_VALUE_TYPE_STRING) {
            const auto& key = *vm_get_native_stack_n(vm, native, 1, 1);
            auto dest = vm_get_native_stack_n(vm, native, 0, 1);
            auto manager = utils::aliasCast<CollectionManager*>(data);
            (void)manager->get(collection->str, key, dest);
        }
    }
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionSetSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_stack_n(vm, native, 2, 1);
    vm_uint16_t itemSize = 0;
    if (collection && utils::isCollection(collection->type)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        itemSize = manager->getItemSize(handleFromCollection(*collection));
    }
    return {2 + itemSize, 0};
}

void CollectionManager::builtinCollectionSet(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_stack_n(vm, native, 2, 1);
    if (collection && utils::isCollection(collection->type)) {
        const auto& key = *vm_get_native_stack_n(vm, native, 1, 1);
        const auto handle = handleFromCollection(*collection);
        auto manager = utils::aliasCast<CollectionManager*>(data);
        if (manager->isValidHandle(handle)) {
            auto itemSize = manager->getItemSize(handle);
            auto source = vm_get_native_stack_n(vm, native, 2 + itemSize, itemSize);
            (void)manager->set(handle, key, source);
        }
    }
}

void CollectionManager::builtinMapKeys(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_MAP) {
        const vm_value_t result{.type = VM_VALUE_TYPE_ARRAY, .arr = utils::aliasCast<CollectionManager*>(data)->mapItems(arg.map, true)};
        vm_set_native_result(vm, native, 0, &result);
    }
}

void CollectionManager::builtinMapValues(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_MAP) {
        const vm_value_t result{.type = VM_VALUE_TYPE_ARRAY, .arr = utils::aliasCast<CollectionManager*>(data)->mapItems(arg.map, false)};
        vm_set_native_result(vm, native, 0, &result);
    }
}

void CollectionManager::builtinNewArray(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_INT) {
        auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        auto handle = utils::aliasCast<CollectionManager*>(data)->newArray(itemSize);
        vm_value_t result{};
        if (handle != Undefined) {
            result.type = VM_VALUE_TYPE_ARRAY;
            result.arr = handle;
        }
        vm_set_native_result(vm, native, 0, &result);
    }
}

void CollectionManager::builtinNewMap(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_INT) {
        auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        auto handle = utils::aliasCast<CollectionManager*>(data)->newMap(itemSize);
        vm_value_t result{};
        if (handle != Undefined) {
            result.type = VM_VALUE_TYPE_MAP;
            result.map = handle;
        }
        vm_set_native_result(vm, native, 0, &result);
    }
}

} // namespace vm
