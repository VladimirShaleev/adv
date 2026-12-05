#include "collection-manager.hpp"
#include "native-manager.hpp"

namespace vm {

CollectionManager::CollectionManager(Cache& cache) noexcept : _cache(cache) {}

void CollectionManager::registerBuiltins(NativeManager& nativeManager) noexcept {
    auto _ = nativeManager.registerFunc(utils::BuiltinCollectionContains, builtinCollectionContains, this);
    auto __ = nativeManager.registerFunc(utils::BuiltinCollectionRemove, builtinCollectionRemove, this);
    auto ___ = nativeManager.registerFunc(utils::BuiltinCollectionLength, builtinCollectionLength, this);
    auto ____ = nativeManager.registerFunc(utils::BuiltinCollectionCopy, builtinCollectionCopy, this);
    auto _____ = nativeManager.registerFunc(utils::BuiltinCollectionClear, builtinCollectionClear, this);
    auto ______ =
        nativeManager.registerFunc(utils::BuiltinCollectionGet, builtinCollectionGet, this, builtinCollectionGetSlots);
    auto _______ =
        nativeManager.registerFunc(utils::BuiltinCollectionSet, builtinCollectionSet, this, builtinCollectionSetSlots);
    auto ________ = nativeManager.registerFunc(utils::BuiltinNewArray, builtinNewArray, this);
    auto _________ = nativeManager.registerFunc(utils::BuiltinNewMap, builtinNewMap, this);
}

const vm_value_t* CollectionManager::get(Collection::Handle handle, const vm_value_t& key) noexcept {
    auto collection = _collections.access(handle);
    vm_value_t* source = nullptr;
    std::visit(
        [&](auto& data) {
            using CollectionType = std::decay_t<decltype(data)>;
            if constexpr (std::is_same_v<CollectionType, Vector>) {
                if (key.type == VM_VALUE_TYPE_INT) {
                    auto offset = static_cast<size_t>(key.i32) * collection->itemSize;
                    if (offset < data.size()) {
                        source = &data[offset];
                    }
                }
            } else {
                auto it = data.find(key);
                if (it != data.end()) {
                    source = it->second.data();
                }
            }
        },
        collection->data);
    return source;
}

void CollectionManager::set(Collection::Handle handle, const vm_value_t& key, const vm_value_t* value) noexcept {
    auto collection = _collections.access(handle);
    vm_value_t* dest = nullptr;
    std::visit(
        [&](auto& data) {
            using CollectionType = std::decay_t<decltype(data)>;
            if constexpr (std::is_same_v<CollectionType, Vector>) {
                if (key.type == VM_VALUE_TYPE_INT) {
                    auto offset = static_cast<size_t>(key.i32) * collection->itemSize;
                    if (offset >= data.size()) {
                        data.resize(offset + collection->itemSize);
                    }
                    dest = &data[offset];
                }
            } else {
                using PageType = std::decay_t<decltype(data[vm_value_t{}])>;
                auto [it, _] = data.emplace(key, PageType{});
                dest = it->second.data();
            }
        },
        collection->data);
    assert(dest);
    std::copy(value, value + collection->itemSize, dest);
}

vm_array_h CollectionManager::newArray(vm_uint16_t itemSize) noexcept {
    auto [handle, collection] = _collections.obtainAndAccess();
    collection->itemSize = itemSize;
    collection->data = Vector{};
    return {handle.handle};
}

vm_map_h CollectionManager::newMap(vm_uint16_t itemSize) noexcept {
    vm_uint16_t sizes[] = {16, 32, 64, 128};
    auto it = std::lower_bound(std::begin(sizes), std::end(sizes), itemSize);
    if (it == std::end(sizes)) {
        // TODO
    }
    const auto pageSize = *it;

    auto [handle, collection] = _collections.obtainAndAccess();
    collection->itemSize = itemSize;
    switch (pageSize) {
    case 16:
        collection->data = Map16{};
        break;
    case 32:
        collection->data = Map32{};
        break;
    case 64:
        collection->data = Map64{};
        break;
    case 128:
        collection->data = Map128{};
        break;
    default:
        assert(!"unreachable code");
        break;
    }
    return {handle.handle};
}

vm_uint16_t CollectionManager::getItemSize(Collection::Handle handle) const noexcept {
    return _collections.access(handle)->itemSize;
}

void CollectionManager::builtinCollectionContains(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {}

void CollectionManager::builtinCollectionRemove(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {}

void CollectionManager::builtinCollectionLength(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {}

void CollectionManager::builtinCollectionCopy(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {}

void CollectionManager::builtinCollectionClear(
    vm_t vm, vm_thread_h thread, vm_native_h native, vm_uint16_t argCount, vm_data_t data) {}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionGetSlots(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto& collection = *vm_get_thread_stack_n(vm, thread, 1, 1);
    if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
        Collection::Handle handle{
            collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
        if (handle != Undefined) {
            auto manager = utils::aliasCast<CollectionManager*>(data);
            auto itemSize = manager->getItemSize(handle);
            return {2, itemSize};
        }
    }
    return {2, 0};
}

void CollectionManager::builtinCollectionGet(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto& collection = *vm_get_thread_stack_n(vm, thread, 1, 1);
    if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
        const auto& key = *vm_get_thread_stack_n(vm, thread, 2, 1);
        Collection::Handle handle{
            collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
        if (handle != Undefined) {
            auto manager = utils::aliasCast<CollectionManager*>(data);
            auto itemSize = manager->getItemSize(handle);
            if (const auto source = manager->get(handle, key)) {
                auto dest = vm_get_thread_stack_n(vm, thread, 0, itemSize);
                std::copy(source, source + itemSize, dest);
            }
        }
    }
}

std::pair<vm_uint16_t, vm_uint16_t> CollectionManager::builtinCollectionSetSlots(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto& collection = *vm_get_thread_stack_n(vm, thread, 1, 1);
    if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
        Collection::Handle handle{
            collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
        if (handle != Undefined) {
            auto manager = utils::aliasCast<CollectionManager*>(data);
            auto itemSize = manager->getItemSize(handle);
            return {2 + itemSize, 0};
        }
    }
    return {2, 0};
}

void CollectionManager::builtinCollectionSet(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t data) {
    const auto& collection = *vm_get_thread_stack_n(vm, thread, 1, 1);
    if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
        const auto& key = *vm_get_thread_stack_n(vm, thread, 2, 1);
        Collection::Handle handle{
            collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
        if (handle != Undefined) {
            auto manager = utils::aliasCast<CollectionManager*>(data);
            auto itemSize = manager->getItemSize(handle);
            auto source = vm_get_thread_stack_n(vm, thread, 2 + itemSize, itemSize);
            manager->set(handle, key, source);
        }
    }
}

void CollectionManager::builtinNewArray(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t argCount, vm_data_t data) {
    if (const auto arg = vm_get_thread_arg(vm, thread, 0); arg.type == VM_VALUE_TYPE_INT) {
        auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        auto handle = utils::aliasCast<CollectionManager*>(data)->newArray(itemSize);
        vm_value_t result;
        result.type = VM_VALUE_TYPE_ARRAY;
        result.arr = handle;
        vm_set_thread_result(vm, thread, 0, &result);
    }
}

void CollectionManager::builtinNewMap(
    vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t argCount, vm_data_t data) {
    if (const auto arg = vm_get_thread_arg(vm, thread, 0); arg.type == VM_VALUE_TYPE_INT) {
        auto itemSize = static_cast<vm_uint16_t>(arg.i32);
        auto handle = utils::aliasCast<CollectionManager*>(data)->newMap(itemSize);
        vm_value_t result;
        result.type = VM_VALUE_TYPE_MAP;
        result.map = handle;
        vm_set_thread_result(vm, thread, 0, &result);
    }
}

} // namespace vm
