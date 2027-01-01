#include "collection-manager.hpp"
#include "native-manager.hpp"

namespace vm {

ValueHash::ValueHash(const CollectionManager* manager) noexcept : manager(manager) {
}

std::size_t ValueHash::operator()(const vm_value_t& value) const noexcept {
    // clang-format off
    return acceptValue(value, visitor{
        [](std::monostate) { return size_t{0}; },
        [](auto value) { return std::hash<decltype(value)>{}(value); },
        [](vm_float32_t value) { return std::hash<vm_uint32_t>{}(canonicalizeFloatBits(value)); },
        [this](vm_string_h value) {
            return static_cast<std::size_t>(manager->getStringWithInfo(value).second.hash);
        },
    });
    // clang-format on
}

ValueEqual::ValueEqual(const CollectionManager* manager) noexcept : manager(manager) {
}

bool ValueEqual::operator()(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept {
    // clang-format off
    return lhs.type == rhs.type ? acceptValue(lhs, rhs, visitor{
        [](auto a, auto b) { return a == b; },
        [](vm_float32_t a, vm_float32_t b) {
            const auto aBits = canonicalizeFloatBits(a);
            const auto bBits = canonicalizeFloatBits(b);
            return (aBits == CanonicalQNaNBits && bBits == CanonicalQNaNBits) || (a == b);
        },
        [this](vm_string_h a, vm_string_h b) {
            if (a == b) {
                return true;
            }
            if (CollectionManager::isInterned(a) && CollectionManager::isInterned(b)) {
                return false;
            }
            const auto [strA, infoA] = manager->getStringWithInfo(a);
            const auto [strB, infoB] = manager->getStringWithInfo(b);
            if (infoA.hash != infoB.hash || strA.size() != strB.size()) {
                return false;
            }
            return strA == strB;
        }
    }) : false;
    // clang-format on
}

ValueComparator::ValueComparator(const CollectionManager* manager) noexcept : manager(manager) {
}

int ValueComparator::operator()(const vm_value_t& lhs, const vm_value_t& rhs) const noexcept {
    if (lhs.type != rhs.type) {
        const auto lhsType = static_cast<uint32_t>(lhs.type);
        const auto rhsType = static_cast<uint32_t>(rhs.type);
        return lhsType < rhsType ? -1 : 1;
    }
    // clang-format off
    return acceptValue(lhs, rhs, visitor{
        [](std::monostate, std::monostate) { return 0; },
        [](IsHandle auto, IsHandle auto) { return 0; },
        [](auto lhs, auto rhs) { return lhs == rhs ? 0 : lhs < rhs ? -1 : 1; },
        [](vm_float32_t lhs, vm_float32_t rhs) {
            const auto lhsNan = canonicalizeFloatBits(lhs);
            const auto rhsNan = canonicalizeFloatBits(rhs);
            if (lhsNan == CanonicalQNaNBits || rhsNan == CanonicalQNaNBits) {
                return lhsNan == rhsNan ? 0 : lhsNan == CanonicalQNaNBits ? 1 : -1;
            }
            return lhs < rhs ? -1 : lhs > rhs ? 1 : 0;
        },
        [this](vm_string_h lhs, vm_string_h rhs) noexcept {
            if (lhs == rhs) {
                return 0;
            }
            const auto result = manager->getString(lhs).compare(manager->getString(rhs));
            return result < 0 ? -1 : result > 0 ? 1 : 0; 
        }
    });
    // clang-format on
}

CollectionManager::CollectionManager(Cache& cache) noexcept : _cache(cache) {
}

void CollectionManager::registerBuiltins(NativeManager& nativeManager) noexcept {
    (void)nativeManager.registerFunc(utils::BuiltinCollectionContains, builtinCollectionContains, this, builtinCollectionContainsSlots);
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

bool CollectionManager::contains(const vm_value_t& value, const vm_value_t* key, vm_uint16_t keySlots) noexcept {
    if (!utils::isCollection(value.type) || !key) {
        return false;
    }
    if (value.type == VM_VALUE_TYPE_STRING && isInterned(value.str)) {
        // TODO
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return false;
    }
    auto collection = _collections.access(handle);
    bool result = false;
    std::visit([&](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (isString<CollectionType>()) {
            if (keySlots >= 1 && key->type == VM_VALUE_TYPE_STRING) {
                // TODO
            }
        } else if constexpr (isLinear<CollectionType>()) {
            const size_t itemSize = collection->itemSize;
            if (itemSize == 0 || keySlots < itemSize || data.empty() || data.size() % itemSize != 0) {
                return;
            }
            const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
            ValueEqual eq{this};
            for (size_t offset = 0; offset < data.size(); offset += itemSize) {
                size_t slot = 0;
                for (; slot < itemSize; ++slot) {
                    const auto type = _itemInfoManager.type(itemTypes, slot);
                    if (!eq(valueFromRaw(type, data[offset + slot]), key[slot])) {
                        break;
                    }
                }
                if (slot == itemSize) {
                    result = true;
                    break;
                }
            }
        } else if constexpr (!isString<CollectionType>()) {
            if (keySlots >= 1 && utils::isPrimitive(key->type)) {
                result = data.contains(*key);
            }
        }
    }, collection->data);
    return result;
}

bool CollectionManager::remove(const vm_value_t& value, const vm_value_t& key) noexcept {
    if (!utils::isCollection(value.type)) {
        return false;
    }
    if (value.type == VM_VALUE_TYPE_STRING) {
        return false;
    }
    const auto handle = handleFromCollection(value);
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
        } else if constexpr (!isString<CollectionType>()) {
            if (utils::isPrimitive(key.type)) {
                result = data.erase(key) != 0;
            }
        }
    }, collection->data);
    return result;
}

vm_sint32_t CollectionManager::length(const vm_value_t& value) const noexcept {
    if (!utils::isCollection(value.type)) {
        return 0;
    }
    if (value.type == VM_VALUE_TYPE_STRING && isInterned(value.str)) {
        return _cache.pool.info(value.str).codePoints;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return 0;
    }
    const auto collection = _collections.access(handle);
    return std::visit([itemSize = collection->itemSize](const auto& data) -> vm_sint32_t {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (isString<CollectionType>()) {
            return static_cast<vm_sint32_t>(data.codePoints);
        } else if constexpr (isLinear<CollectionType>()) {
            return itemSize == 0 ? 0 : static_cast<vm_sint32_t>(data.size() / itemSize);
        } else {
            return static_cast<vm_sint32_t>(data.size());
        }
    }, collection->data);
}

void CollectionManager::clear(const vm_value_t& value) noexcept {
    if (!utils::isCollection(value.type)) {
        return;
    }
    if (value.type == VM_VALUE_TYPE_STRING) {
        return;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return;
    }
    auto collection = _collections.access(handle);
    std::visit([](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (!isString<CollectionType>()) {
            data.clear();
        }
    }, collection->data);
}

vm_value_t CollectionManager::copy(const vm_value_t& value) noexcept {
    if (!utils::isCollection(value.type)) {
        return {};
    }
    if (value.type == VM_VALUE_TYPE_STRING) {
        return value;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return {};
    }
    auto source = *_collections.access(handle);
    try {
        auto [copyHandle, destination] = _collections.obtainAndAccess();
        *destination = std::move(source);
        destination->gcIteration = _gcIteration;
        return valueFromCollection(copyHandle, value.type);
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_uint16_t CollectionManager::get(const vm_value_t& value, const vm_value_t& key, vm_value_t* dest, vm_uint16_t itemSlots) noexcept {
    if (!utils::isCollection(value.type) || !dest) {
        return 0;
    }
    if (value.type == VM_VALUE_TYPE_STRING && isInterned(value.str)) {
        // TODO
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return 0;
    }
    auto collection = _collections.access(handle);
    auto hasResult = false;
    if (itemSlots < collection->itemSize) {
        return 0;
    }
    std::visit([&](auto& data) {
        using CollectionType = std::decay_t<decltype(data)>;
        const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
        const auto itemSize = static_cast<size_t>(collection->itemSize);
        if constexpr (isString<CollectionType>()) {
            // TODO: get vm_string_h one symbol by index
        } else if constexpr (isLinear<CollectionType>()) {
            if (key.type == VM_VALUE_TYPE_INT && key.i32 >= 0 && itemSize > 0) {
                const auto offset = static_cast<uint64_t>(key.i32) * itemSize;
                const auto end = offset + itemSize;
                if (end <= data.size()) {
                    for (size_t i = 0; i < itemSize; ++i) {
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
                for (size_t i = 0; i < itemSize; ++i) {
                    const vm_uint32_t raw = dataPtr[i];
                    const auto type = _itemInfoManager.type(itemTypes, i);
                    *dest++ = valueFromRaw(type, raw);
                    hasResult = true;
                }
            }
        }
    }, collection->data);
    return hasResult ? collection->itemSize : 0;
}

vm_uint16_t CollectionManager::set(const vm_value_t& value, const vm_value_t& key, const vm_value_t* src, vm_uint16_t itemSlots) noexcept {
    if (!utils::isCollection(value.type)) {
        return 0;
    }
    if (value.type == VM_VALUE_TYPE_STRING) {
        return 0;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle) || !src) {
        return 0;
    }
    auto collection = _collections.access(handle);
    if (itemSlots < collection->itemSize) {
        return 0;
    }
    vm_uint16_t written = 0;
    try {
        if (collection->itemTypes == Undefined) {
            const auto info = _itemInfoManager.getInfo({src, static_cast<size_t>(collection->itemSize)});
            collection->itemTypes = info.itemTypes;
            collection->managedIndices = info.managedIndices;
        } else {
            const auto itemTypes = _itemInfoManager.view(collection->itemTypes);
            for (size_t i = 0; i < collection->itemSize; ++i) {
                const auto type = _itemInfoManager.type(itemTypes, i);
                if (src[i].type != type) {
                    return 0;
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
                                    const auto type = src[slot].type;
                                    if (utils::isCollection(type) && type != VM_VALUE_TYPE_STRING) {
                                        const auto prototypeHandle = handleFromCollection(src[slot]);
                                        if (prototypeHandle != Undefined) {
                                            const auto prototype = _collections.access(prototypeHandle);
                                            // clang-format off
                                            Collection::Handle handle = { accept(type, visitor{
                                                [&](Tag<VM_VALUE_TYPE_FUTURE>) { return newFuture().fut.handle; },
                                                [&](Tag<VM_VALUE_TYPE_MONO>)   { return newMono(itemSize).mon.handle; },
                                                [&](Tag<VM_VALUE_TYPE_ARRAY>)  { return newArray(itemSize).arr.handle; },
                                                [&](Tag<VM_VALUE_TYPE_MAP>)    { return newMap(itemSize).map.handle; },
                                                [](auto) { assert(!"unreachable"); return static_cast<vm_uint32_t>(0); }
                                            })};
                                            // clang-format on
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
                        data[static_cast<size_t>(offset) + i] = rawFromValue(src[i]);
                    }
                    written = static_cast<vm_uint16_t>(itemSize);
                }
            } else if constexpr (!isString<CollectionType>()) {
                if (utils::isPrimitive(key.type)) {
                    using PageType = std::decay_t<decltype(data[vm_value_t{}])>;
                    auto [it, _] = data.emplace(key, PageType{});
                    auto dataPtr = it->second.data();
                    for (size_t i = 0; i < itemSize; ++i) {
                        dataPtr[i] = rawFromValue(src[i]);
                    }
                    written = static_cast<vm_uint16_t>(itemSize);
                }
            }
        }, collection->data);
    } catch (const std::bad_alloc&) {
        return false;
    }
    return written;
}

vm_data_t CollectionManager::arrayData(const vm_value_t& value, vm_uint32_t* sizeBytes) noexcept {
    if (sizeBytes) {
        *sizeBytes = 0;
    }
    if (value.type != VM_VALUE_TYPE_ARRAY) {
        return nullptr;
    }
    const auto handle = handleFromCollection(value);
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

vm_value_t CollectionManager::arraySlice(const vm_value_t& value, vm_uint32_t startItem, vm_uint32_t itemCount) noexcept {
    if (value.type != VM_VALUE_TYPE_ARRAY) {
        return {};
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return {};
    }

    const auto sourceCollection = _collections.access(handle);
    const auto source = std::get_if<Collection::Vector>(&sourceCollection->data);
    if (!source) {
        return {};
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
        return vm_value_t{.type = VM_VALUE_TYPE_ARRAY, .arr = {sliceHandle.handle}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

bool CollectionManager::arraySort(const vm_value_t& value) noexcept {
    if (value.type != VM_VALUE_TYPE_ARRAY) {
        return false;
    }
    const auto handle = handleFromCollection(value);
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
        auto itemTypes = _itemInfoManager.view(collection->itemTypes);
        auto managedIndicesView = _itemInfoManager.view(collection->managedIndices);
        for (size_t m = 0; m < managedIndicesView.size(); ++m) {
            const auto slot = _itemInfoManager.managedIndex(managedIndicesView, m);
            const auto type = _itemInfoManager.type(itemTypes, slot);
            if (type != VM_VALUE_TYPE_STRING) {
                return false;
            }
        }
    }
    const auto itemCount = items->size() / itemSize;
    if (itemCount <= 1) {
        return true;
    }

    try {
        ValueComparator comparator{this};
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
                const auto result = comparator(lhs, rhs);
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

bool CollectionManager::arrayReverse(const vm_value_t& value) noexcept {
    if (value.type != VM_VALUE_TYPE_ARRAY) {
        return false;
    }
    const auto handle = handleFromCollection(value);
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

vm_sint32_t
CollectionManager::arrayBound(const vm_value_t& value, const vm_value_t* item, vm_uint16_t itemSlots, bool upper) const noexcept {
    if (value.type != VM_VALUE_TYPE_ARRAY) {
        return -1;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle) || !item) {
        return -1;
    }

    const auto collection = _collections.access(handle);
    const auto items = std::get_if<Collection::Vector>(&collection->data);
    if (!items) {
        return -1;
    }
    const auto itemSize = collection->itemSize;
    if (itemSlots < itemSize) {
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
    ValueComparator comparator{this};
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
            comparison = comparator(lhs, item[slot]);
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

vm_uint32_t CollectionManager::copyKeys(const vm_value_t& value, vm_value_t* keys, vm_uint32_t keyCapacity) const noexcept {
    if (value.type != VM_VALUE_TYPE_MAP) {
        return 0;
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return 0;
    }
    if (!keys) {
        return static_cast<vm_uint32_t>(length(value));
    }

    const auto collection = _collections.access(handle);
    return std::visit([&](const auto& data) -> vm_uint32_t {
        using CollectionType = std::decay_t<decltype(data)>;
        if constexpr (!isLinear<CollectionType>() && !isString<CollectionType>()) {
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

vm_value_t CollectionManager::mapItems(const vm_value_t& value, bool keys) {
    if (value.type != VM_VALUE_TYPE_MAP) {
        return {};
    }
    const auto handle = handleFromCollection(value);
    if (!isValidHandle(handle)) {
        return {};
    }
    const auto source = _collections.access(handle);
    if (!keys && source->itemSize == 0 && length(value) != 0) {
        return {};
    }
    const auto itemSize = keys ? vm_uint16_t{1} : source->itemSize;
    Collection::Vector items;
    vm_value_type_t keyType = VM_VALUE_TYPE_UNKNOWN;
    try {
        auto isMap = true;
        std::visit([&](const auto& data) {
            using CollectionType = std::decay_t<decltype(data)>;
            if constexpr (!isLinear<CollectionType>() && !isString<CollectionType>()) {
                for (const auto& [key, value] : data) {
                    if (keys) {
                        keyType = key.type;
                        items.push_back(rawFromValue(key));
                    } else {
                        items.insert(items.end(), value.begin(), value.begin() + itemSize);
                    }
                }
            } else {
                isMap = false;
            }
        }, source->data);
        if (!isMap) {
            return {};
        }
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
        return vm_value_t{.type = VM_VALUE_TYPE_ARRAY, .arr = {arrayHandle.handle}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_value_t CollectionManager::newString(std::string_view str) noexcept {
    auto [interned, hash] = _cache.pool.findAndHash({str.data(), str.size()});
    if (interned) {
        return vm_value_t{.type = VM_VALUE_TYPE_STRING, .str = *interned};
    }
    const auto utf8Result = utils::utf8Parse(str.data(), str.length(), false);
    if (utf8Result.error != utils::Utf8Error::None) {
        return {};
    }
    return newString(str, hash, utf8Result.isAscii, static_cast<vm_uint32_t>(utf8Result.codePoints));
}

vm_value_t CollectionManager::newString(std::string_view str, bool isAscii, vm_uint32_t codePoints) noexcept {
    auto [interned, hash] = _cache.pool.findAndHash({str.data(), str.size()});
    if (interned) {
        return vm_value_t{.type = VM_VALUE_TYPE_STRING, .str = *interned};
    }
    return newString(str, hash, isAscii, codePoints);
}

vm_value_t CollectionManager::newString(std::string_view str, vm_uint32_t hash, bool isAscii, vm_uint32_t codePoints) noexcept {
    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = 1;
        collection->gcIteration = _gcIteration;
        collection->data = Collection::String{.str = std::string(str), .codePoints = codePoints, .hash = hash, .isAscii = isAscii};
        return vm_value_t{.type = VM_VALUE_TYPE_STRING, .str = {handle.handle | StringHeapMask}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_value_t CollectionManager::newFuture() noexcept {
    try {
        return vm_value_t{.type = VM_VALUE_TYPE_FUTURE, .fut = {}}; // TODO
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_value_t CollectionManager::newMono(vm_uint16_t itemSize) noexcept {
    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        collection->data = Collection::Mono{};
        return vm_value_t{.type = VM_VALUE_TYPE_MONO, .mon = {handle.handle}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_value_t CollectionManager::newArray(vm_uint16_t itemSize) noexcept {
    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        collection->data = Collection::Vector{};
        return vm_value_t{.type = VM_VALUE_TYPE_ARRAY, .arr = {handle.handle}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_value_t CollectionManager::newMap(vm_uint16_t itemSize) noexcept {
    vm_uint16_t sizes[] = {16, 32, 64, 128, 256};
    auto it = std::lower_bound(std::begin(sizes), std::end(sizes), itemSize);
    if (it == std::end(sizes)) {
        return {};
    }
    const auto pageSize = *it;

    try {
        auto [handle, collection] = _collections.obtainAndAccess();
        collection->itemSize = itemSize;
        collection->gcIteration = _gcIteration;
        switch (pageSize) {
        case 16:
            collection->data = Collection::Map16{16, ValueHash{this}, ValueEqual{this}};
            break;
        case 32:
            collection->data = Collection::Map32{16, ValueHash{this}, ValueEqual{this}};
            break;
        case 64:
            collection->data = Collection::Map64{16, ValueHash{this}, ValueEqual{this}};
            break;
        case 128:
            collection->data = Collection::Map128{16, ValueHash{this}, ValueEqual{this}};
            break;
        case 256:
            collection->data = Collection::Map256{16, ValueHash{this}, ValueEqual{this}};
            break;
        default:
            assert(!"unreachable code");
            break;
        }
        return vm_value_t{.type = VM_VALUE_TYPE_MAP, .map = {handle.handle}};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

vm_uint16_t CollectionManager::getItemSize(const vm_value_t& value) const noexcept {
    if (!utils::isCollection(value.type)) {
        return 0;
    }
    if (value.type == VM_VALUE_TYPE_STRING && isInterned(value.str)) {
        return 1;
    }
    const auto handle = handleFromCollection(value);
    return isValidHandle(handle) ? _collections.access(handle)->itemSize : 0;
}

bool CollectionManager::isValidHandle(Collection::Handle handle) const noexcept {
    return handle != Undefined && _collections.contains(handle);
}

std::string_view CollectionManager::getString(vm_string_h handle) const noexcept {
    if (isInterned(handle)) {
        return _cache.pool.get(handle);
    }
    const auto heapHandle = Collection::Handle{handle.handle & ~StringHeapMask};
    if (isValidHandle(heapHandle)) {
        auto& data = _collections.access(heapHandle)->data;
        if (std::holds_alternative<Collection::String>(data)) {
            return std::get<Collection::String>(data).str;
        }
    }
    return {};
}

std::pair<std::string_view, utils::StringPool::Info> CollectionManager::getStringWithInfo(vm_string_h handle) const noexcept {
    if (isInterned(handle)) {
        return {_cache.pool.get(handle), _cache.pool.info(handle)};
    }
    const auto heapHandle = Collection::Handle{handle.handle & ~StringHeapMask};
    if (isValidHandle(heapHandle)) {
        auto& data = _collections.access(heapHandle)->data;
        if (std::holds_alternative<Collection::String>(data)) {
            auto& str = std::get<Collection::String>(data);
            return {str.str, utils::StringPool::Info{.isAscii = str.isAscii, .codePoints = str.codePoints, .hash = str.hash}};
        }
    }
    return {};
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
    return {accept(type, visitor{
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
    return {acceptValue(value, visitor{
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
    // clang-format off
    return {acceptValue(value, visitor{
        [](IsHandle auto handle) { return handle.handle; },
        [](vm_string_h handle) { return handle.handle & ~StringHeapMask; },
        [](auto) { assert(!"unreachable code"); return static_cast<vm_uint32_t>(0); }
    })};
    // clang-format on
}

vm_value_t CollectionManager::valueFromCollection(const Collection::Handle handle, vm_value_type_t type) noexcept {
    // clang-format off
    return accept(type, visitor{
        [](Tag<VM_VALUE_TYPE_FUTURE> tag, auto h) { return vm_value_t{.type = tag.type, .fut = { h }}; },
        [](Tag<VM_VALUE_TYPE_MONO>   tag, auto h) { return vm_value_t{.type = tag.type, .mon = { h }}; },
        [](Tag<VM_VALUE_TYPE_ARRAY>  tag, auto h) { return vm_value_t{.type = tag.type, .arr = { h }}; },
        [](Tag<VM_VALUE_TYPE_MAP>    tag, auto h) { return vm_value_t{.type = tag.type, .map = { h }}; },
        [](auto, auto)                            { assert(!"unreachable code"); return vm_value_t{}; }
    }, handle.handle);
    // clang-format on
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionContainsSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    vm_uint16_t itemSize = 1;
    if (const auto collection = vm_get_native_stack_n(vm, native, 1, 1); collection && collection->type == VM_VALUE_TYPE_ARRAY) {
        itemSize = utils::aliasCast<CollectionManager*>(data)->getItemSize(*collection);
    }
    return {1 + itemSize, 1};
}

void CollectionManager::builtinCollectionContains(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    bool contains = false;
    if (const auto last = vm_get_native_stack_n(vm, native, 1, 1)) {
        auto manager = utils::aliasCast<CollectionManager*>(data);
        if (last->type == VM_VALUE_TYPE_ARRAY) {
            const auto itemSize = manager->getItemSize(*last);
            const auto item = vm_get_native_stack_n(vm, native, 1 + itemSize, itemSize);
            contains = manager->contains(*last, item, itemSize);
        } else if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
            contains = manager->contains(*collection, last, 1);
        }
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_BOOL, .b = contains};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionRemove(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    const auto key = vm_get_native_arg(vm, native, 1);
    const auto removed = utils::aliasCast<CollectionManager*>(data)->remove(collection, key);
    const vm_value_t result{.type = VM_VALUE_TYPE_BOOL, .b = removed};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionLength(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    vm_sint32_t size = 0;
    if (utils::isCollection(collection.type)) {
        size = utils::aliasCast<CollectionManager*>(data)->length(collection);
    }
    const vm_value_t result{.type = VM_VALUE_TYPE_INT, .i32 = size};
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionCopy(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    const auto result = utils::aliasCast<CollectionManager*>(data)->copy(collection);
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinCollectionClear(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto collection = vm_get_native_arg(vm, native, 0);
    utils::aliasCast<CollectionManager*>(data)->clear(collection);
}

void CollectionManager::builtinArraySort(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto array = vm_get_native_arg(vm, native, 0);
    (void)utils::aliasCast<CollectionManager*>(data)->arraySort(array);
}

void CollectionManager::builtinArrayReverse(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto array = vm_get_native_arg(vm, native, 0);
    (void)utils::aliasCast<CollectionManager*>(data)->arrayReverse(array);
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinArrayBoundSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    vm_uint16_t itemSize = 0;
    if (const auto array = vm_get_native_stack_n(vm, native, 1, 1)) {
        itemSize = utils::aliasCast<CollectionManager*>(data)->getItemSize(*array);
    }
    return {1 + itemSize, 1};
}

void CollectionManager::builtinArrayBound(vm_t vm, vm_native_h native, vm_data_t data, bool upper) {
    auto manager = utils::aliasCast<CollectionManager*>(data);
    vm_sint32_t bound = -1;
    if (const auto array = vm_get_native_stack_n(vm, native, 1, 1)) {
        const auto itemSize = manager->getItemSize(*array);
        const auto value = vm_get_native_stack_n(vm, native, static_cast<vm_uint16_t>(1 + itemSize), itemSize);
        bound = manager->arrayBound(*array, value, itemSize, upper);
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
    vm_uint16_t itemSize = 0;
    if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
        itemSize = utils::aliasCast<CollectionManager*>(data)->getItemSize(*collection);
    }
    return {2, itemSize};
}

void CollectionManager::builtinCollectionGet(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
        const auto& key = *vm_get_native_stack_n(vm, native, 1, 1);
        auto manager = utils::aliasCast<CollectionManager*>(data);
        auto itemSize = manager->getItemSize(*collection);
        auto dest = vm_get_native_stack_n(vm, native, 0, itemSize);
        (void)manager->get(*collection, key, dest, itemSize);
    }
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionSetSlots(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    vm_uint16_t itemSize = 0;
    if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
        itemSize = utils::aliasCast<CollectionManager*>(data)->getItemSize(*collection);
    }
    return {2 + itemSize, 0};
}

void CollectionManager::builtinCollectionSet(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto collection = vm_get_native_stack_n(vm, native, 2, 1)) {
        const auto& key = *vm_get_native_stack_n(vm, native, 1, 1);
        auto manager = utils::aliasCast<CollectionManager*>(data);
        auto itemSize = manager->getItemSize(*collection);
        auto source = vm_get_native_stack_n(vm, native, 2 + itemSize, itemSize);
        (void)manager->set(*collection, key, source, itemSize);
    }
}

void CollectionManager::builtinMapKeys(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto map = vm_get_native_arg(vm, native, 0);
    const auto result = utils::aliasCast<CollectionManager*>(data)->mapItems(map, true);
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinMapValues(
    vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto map = vm_get_native_arg(vm, native, 0);
    const auto result = utils::aliasCast<CollectionManager*>(data)->mapItems(map, false);
    vm_set_native_result(vm, native, 0, &result);
}

void CollectionManager::builtinNewArray(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_INT) {
        const auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        const auto result = utils::aliasCast<CollectionManager*>(data)->newArray(itemSize);
        vm_set_native_result(vm, native, 0, &result);
    }
}

void CollectionManager::builtinNewMap(vm_t vm, vm_thread_h /* thread */, vm_native_h native, vm_uint16_t /* argCount */, vm_data_t data) {
    if (const auto arg = vm_get_native_arg(vm, native, 0); arg.type == VM_VALUE_TYPE_INT) {
        const auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        const auto result = utils::aliasCast<CollectionManager*>(data)->newMap(itemSize);
        vm_set_native_result(vm, native, 0, &result);
    }
}

} // namespace vm
