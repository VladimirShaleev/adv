#include "native-manager.hpp"

namespace vm {

NativeManager::NativeManager(Cache& cache) noexcept : _cache(cache) {
    addNative(Undefined, utils::BuiltinCollectionContains, 1, 1);
    addNative(Undefined, utils::BuiltinCollectionRemove, 2, 1);
    addNative(Undefined, utils::BuiltinCollectionLength, 1, 1);
    addNative(Undefined, utils::BuiltinCollectionCopy, 1, 1);
    addNative(Undefined, utils::BuiltinCollectionClear, 1, 0);
    addNative(Undefined, utils::BuiltinCollectionGet, 2, 0);
    addNative(Undefined, utils::BuiltinCollectionSet, 2, 0);
    addNative(Undefined, utils::BuiltinMapKeys, 1, 1);
    addNative(Undefined, utils::BuiltinMapValues, 1, 1);
    addNative(Undefined, utils::BuiltinArraySort, 1, 0);
    addNative(Undefined, utils::BuiltinArrayReverse, 1, 0);
    addNative(Undefined, utils::BuiltinArrayLowerbound, 1, 1);
    addNative(Undefined, utils::BuiltinArrayUpperbound, 1, 1);
    addNative(Undefined, utils::BuiltinNewArray, 1, 1);
    addNative(Undefined, utils::BuiltinNewMap, 1, 1);
}

void NativeManager::addNatives(vm_script_h script, std::span<const uint8_t> bytecode) {
    const auto data = utils::read<utils::SectionData>(bytecode).data;
    const auto exports = utils::read<vm_script_export_t>(bytecode);
    std::unordered_map<std::string, size_t> structuresByName;
    structuresByName.reserve(exports.struct_count);
    for (size_t i = 0; i < exports.struct_count; ++i) {
        const auto structure = utils::read<vm_script_export_struct_t>(bytecode, i);
        structuresByName.emplace(std::string(utils::readString(structure.name, data)), i);
    }

    const auto countSlots = [&](auto&& self, vm_uint32_t packedType, std::vector<size_t>& structureStack) -> vm_uint32_t {
        const auto baseType = utils::exportTypeBase(packedType);
        if (baseType == VM_VALUE_TYPE_UNKNOWN) {
            return 0;
        }
        if (baseType >= VM_VALUE_TYPE_BOOL && baseType <= VM_VALUE_TYPE_MAP) {
            return 1;
        }
        if (baseType != utils::ExportTypeStructure) {
            return 0;
        }

        const auto structureName = utils::readString(utils::exportTypeDataOffset(packedType), data);
        const auto it = structuresByName.find(std::string(structureName));
        if (it == structuresByName.end() || std::find(structureStack.begin(), structureStack.end(), it->second) != structureStack.end()) {
            return 1;
        }

        structureStack.push_back(it->second);
        const auto structure = utils::read<vm_script_export_struct_t>(bytecode, it->second);
        vm_uint32_t slots = 0;
        for (size_t i = 0; i < structure.field_count; ++i) {
            const auto field = utils::read<vm_script_export_field_t>(bytecode, it->second, i);
            slots += self(self, field.type, structureStack);
        }
        structureStack.pop_back();
        return slots;
    };

    const size_t nativeCount = exports.native_count;
    for (size_t i = 0; i < nativeCount; ++i) {
        const auto native = utils::read<vm_script_export_native_t>(bytecode, i);
        auto name = utils::readString(native.name, data);
        vm_uint32_t argSlotCount = 0;
        std::vector<size_t> structureStack;
        for (size_t j = 0; j < native.param_count; ++j) {
            const auto param = utils::read<utils::NativeParam>(bytecode, i, j).param;
            argSlotCount += countSlots(countSlots, param.type, structureStack);
        }
        const auto returnSlotCount = static_cast<vm_uint16_t>(countSlots(countSlots, native.return_type, structureStack));
        addNative(script, name, argSlotCount, returnSlotCount);
    }
}

const Native* NativeManager::func(vm_native_h native) const noexcept {
    return _natives.get(native);
}

vm_native_h NativeManager::find(std::string_view name) const noexcept {
    if (auto str = _cache.pool.find(name)) {
        auto [handle, _] = _natives.find(str.value());
        return handle;
    }
    return Undefined;
}

vm_native_h
NativeManager::registerFunc(std::string_view name, vm_native_callback_t func, vm_data_t data, CalcSlotsCallback calcSlots) noexcept {
    auto str = _cache.pool.insert(name);
    auto [handle, native] = _natives.find(str);
    if (native) {
        native->func = func;
        native->data = data;
        native->calcSlots = calcSlots;
        return handle;
    }
    auto [resultHandle, _] = _natives.emplace(str, str, vm_script_h{0}, func, calcSlots, data, 0, 0);
    return resultHandle;
}

vm_script_h NativeManager::script(vm_native_h native) const noexcept {
    if (const auto nativePtr = _natives.get(native)) {
        return nativePtr->script;
    }
    return Undefined;
}

const vm_reflect_func_t* NativeManager::reflect(vm_native_h native, std::span<const uint8_t> bytecode) {
    const auto nativePtr = _natives.get(native);
    if (!nativePtr) {
        return nullptr;
    }
    if (auto it = _reflections.find(native); it != _reflections.end()) {
        return it->second.get();
    }
    auto targetName = _cache.pool.get(nativePtr->name);
    const auto data = utils::read<utils::SectionData>(bytecode).data;
    const auto exports = utils::read<vm_script_export_t>(bytecode);
    const size_t nativeCount = exports.native_count;
    for (size_t i = 0; i < nativeCount; ++i) {
        const auto nativeData = utils::read<vm_script_export_native_t>(bytecode, i);
        auto name = utils::readString(nativeData.name, data);
        if (name == targetName) {
            auto func = std::make_unique<FuncReflect>();
            func->nameFunc = name;

            func->structures.reserve(exports.struct_count);
            for (size_t j = 0; j < exports.struct_count; ++j) {
                const auto structureData = utils::read<vm_script_export_struct_t>(bytecode, j);
                auto& structure = func->structures.emplace_back();
                structure.name = utils::readString(structureData.name, data);
                structure.fieldNames.reserve(structureData.field_count);
                structure.fields.resize(structureData.field_count);
                structure.fieldTypes.reserve(structureData.field_count);
                for (size_t k = 0; k < structureData.field_count; ++k) {
                    const auto field = utils::read<vm_script_export_field_t>(bytecode, j, k);
                    structure.fieldNames.emplace_back(utils::readString(field.name, data));
                    structure.fieldTypes.emplace_back(field.type);
                }
            }

            std::unordered_map<std::string, const vm_reflect_struct_t*> structsByName;
            structsByName.reserve(func->structures.size());
            for (const auto& structure : func->structures) {
                structsByName.emplace(structure.name, &structure.info);
            }

            const auto countSlots = [&](auto&& self, vm_uint32_t packedType, std::vector<size_t>& structureStack) -> vm_uint32_t {
                const auto baseType = utils::exportTypeBase(packedType);
                if (baseType == VM_VALUE_TYPE_UNKNOWN) {
                    return 0;
                }
                if (baseType >= VM_VALUE_TYPE_BOOL && baseType <= VM_VALUE_TYPE_MAP) {
                    return 1;
                }
                if (baseType != utils::ExportTypeStructure) {
                    return 0;
                }

                const auto structureName = utils::readString(utils::exportTypeDataOffset(packedType), data);
                const auto it = std::find_if(func->structures.begin(), func->structures.end(), [&](const auto& structure) {
                    return structure.name == structureName;
                });
                if (it == func->structures.end()) {
                    return 1;
                }
                const auto structureIndex = static_cast<size_t>(it - func->structures.begin());
                if (std::find(structureStack.begin(), structureStack.end(), structureIndex) != structureStack.end()) {
                    return 1;
                }

                structureStack.push_back(structureIndex);
                vm_uint32_t slots = 0;
                for (const auto fieldType : it->fieldTypes) {
                    slots += self(self, fieldType, structureStack);
                }
                structureStack.pop_back();
                return slots;
            };

            const auto reflectTypeText = [&](auto&& self, std::string_view typeText) -> vm_reflect_type_t {
                vm_reflect_type_t type{};

                /**
                 * TODO: add future
                 */

                if (typeText.starts_with("array ") || typeText.starts_with("mono ")) {
                    const auto kind = typeText.starts_with("array ") ? VM_REFLECT_COLLECTION_KIND_ARRAY : VM_REFLECT_COLLECTION_KIND_MONO;
                    auto collection = std::make_unique<FuncReflect::CollectionReflect>();
                    collection->valueType = self(self, typeText.substr(6));
                    collection->info.value_type = &collection->valueType;
                    collection->info.kind = kind;
                    const auto* collectionInfo = &collection->info;
                    func->collections.push_back(std::move(collection));
                    type.collection = collectionInfo;
                    return type;
                }

                if (typeText.starts_with("map ")) {
                    const auto separator = typeText.find(" of ", 4);
                    if (separator == std::string_view::npos) {
                        return type;
                    }

                    const auto keyText = typeText.substr(4, separator - 4);
                    if (keyText == "bool") {
                        type.primitive_type = VM_VALUE_TYPE_BOOL;
                    } else if (keyText == "int") {
                        type.primitive_type = VM_VALUE_TYPE_INT;
                    } else if (keyText == "float") {
                        type.primitive_type = VM_VALUE_TYPE_FLOAT;
                    } else if (keyText == "string") {
                        type.primitive_type = VM_VALUE_TYPE_STRING;
                    } else {
                        return vm_reflect_type_t{};
                    }

                    auto collection = std::make_unique<FuncReflect::CollectionReflect>();
                    collection->valueType = self(self, typeText.substr(separator + 4));
                    collection->info.value_type = &collection->valueType;
                    collection->info.kind = VM_REFLECT_COLLECTION_KIND_MAP;
                    const auto* collectionInfo = &collection->info;
                    func->collections.push_back(std::move(collection));
                    type.collection = collectionInfo;
                    return type;
                }

                if (typeText == "bool") {
                    type.primitive_type = VM_VALUE_TYPE_BOOL;
                } else if (typeText == "int") {
                    type.primitive_type = VM_VALUE_TYPE_INT;
                } else if (typeText == "float") {
                    type.primitive_type = VM_VALUE_TYPE_FLOAT;
                } else if (typeText == "string") {
                    type.primitive_type = VM_VALUE_TYPE_STRING;
                } else if (const auto it = structsByName.find(std::string(typeText)); it != structsByName.end()) {
                    type.structure = it->second;
                }
                return type;
            };

            const auto reflectType = [&](vm_uint32_t packedType) {
                const auto baseType = utils::exportTypeBase(packedType);
                if (utils::isCollection(static_cast<vm_value_type_t>(baseType)) && baseType != VM_VALUE_TYPE_STRING) {
                    return reflectTypeText(reflectTypeText, utils::readString(utils::exportTypeDataOffset(packedType), data));
                }
                if (utils::isPrimitive(static_cast<vm_value_type_t>(baseType))) {
                    vm_reflect_type_t type{};
                    type.primitive_type = static_cast<vm_value_type_t>(baseType);
                    return type;
                }
                if (baseType == utils::ExportTypeStructure) {
                    return reflectTypeText(reflectTypeText, utils::readString(utils::exportTypeDataOffset(packedType), data));
                }
                return vm_reflect_type_t{};
            };

            for (auto& structure : func->structures) {
                vm_uint32_t fieldSlotIndex = 0;
                for (size_t k = 0; k < structure.fields.size(); ++k) {
                    auto& field = structure.fields[k];
                    field.type = reflectType(structure.fieldTypes[k]);
                    field.slot_index = static_cast<vm_uint16_t>(fieldSlotIndex);
                    std::vector<size_t> structureStack;
                    field.slot_count = static_cast<vm_uint16_t>(countSlots(countSlots, structure.fieldTypes[k], structureStack));
                    fieldSlotIndex += field.slot_count;
                }
                structure.info.slot_count = static_cast<vm_uint16_t>(fieldSlotIndex);
            }

            vm_uint32_t paramSlotIndex = 0;
            for (size_t j = 0; j < nativeData.param_count; ++j) {
                const auto param = utils::read<utils::NativeParam>(bytecode, i, j).param;
                const auto paraName = utils::readString(param.name, data);
                func->linearParamNames.emplace_back(paraName);
                auto& reflectedParam = func->linearParams.emplace_back();
                reflectedParam.type = reflectType(param.type);
                reflectedParam.slot_index = static_cast<vm_uint16_t>(paramSlotIndex);
                std::vector<size_t> structureStack;
                reflectedParam.slot_count = static_cast<vm_uint16_t>(countSlots(countSlots, param.type, structureStack));
                paramSlotIndex += reflectedParam.slot_count;
            }
            if (utils::exportTypeBase(nativeData.return_type) != VM_VALUE_TYPE_UNKNOWN) {
                func->hasReturn = true;
                func->reflectedReturn = reflectType(nativeData.return_type);
                std::vector<size_t> structureStack;
                func->reflectedReturnSlotCount = static_cast<vm_uint16_t>(countSlots(countSlots, nativeData.return_type, structureStack));
            }
            const auto bytes = func->memoryBytes();
            auto [result, inserted] = _reflections.emplace(native, std::move(func));
            if (inserted) {
                _reflectionBytes += bytes;
            }
            return result->second->fill();
        }
    }
    return nullptr;
}

void NativeManager::unregisterFunc(vm_native_h native) noexcept {
    if (auto nativePtr = _natives.get(native)) {
        nativePtr->func = nullptr;
        nativePtr->data = nullptr;
    }
}

void NativeManager::fetchStatistics(vm_statistics_t& statistics) const noexcept {
    statistics.reflection_bytes =
        _reflectionBytes + static_cast<vm_uint64_t>(_reflections.size()) * (sizeof(decltype(_reflections)::value_type) + sizeof(void*));
    if (_reflections.bucket_count() > 1) {
        statistics.reflection_bytes += static_cast<vm_uint64_t>(_reflections.bucket_count()) * sizeof(void*);
    }
}

void NativeManager::addNative(vm_script_h script, std::string_view name, vm_uint16_t paramSlotCount, vm_uint16_t returnSlotCount) {
    auto str = _cache.pool.insert(name);
    if (auto [handle, native] = _natives.find(str); native) {
        native->script = script;
        native->paramSlotCount = paramSlotCount;
        native->returnSlotCount = returnSlotCount;
        if (const auto reflection = _reflections.find(handle); reflection != _reflections.end()) {
            _reflectionBytes -= reflection->second->memoryBytes();
            _reflections.erase(reflection);
        }
    } else {
        auto __ = _natives.emplace(str, str, script, nullptr, nullptr, nullptr, paramSlotCount, returnSlotCount);
    }
}

const vm_reflect_func_t* NativeManager::FuncReflect::fill() noexcept {
    for (auto& structure : structures) {
        for (size_t i = 0; i < structure.fields.size(); ++i) {
            structure.fields[i].name = structure.fieldNames[i].c_str();
        }
        structure.info.name = structure.name.c_str();
        structure.info.field_count = static_cast<vm_uint16_t>(structure.fields.size());
        structure.info.fields = structure.fields.data();
    }
    for (size_t i = 0; i < linearParams.size(); ++i) {
        linearParams[i].name = linearParamNames[i].c_str();
    }
    name = nameFunc.c_str();
    params = linearParams.data();
    return_type = hasReturn ? &reflectedReturn : nullptr;
    return_slot_count = reflectedReturnSlotCount;
    param_count = static_cast<vm_uint16_t>(linearParams.size());
    return this;
}

vm_uint64_t NativeManager::FuncReflect::memoryBytes() const noexcept {
    vm_uint64_t bytes = sizeof(FuncReflect) + nameFunc.size() + 1;
    bytes += static_cast<vm_uint64_t>(structures.capacity()) * sizeof(StructReflect);
    bytes += static_cast<vm_uint64_t>(collections.capacity()) * sizeof(std::unique_ptr<CollectionReflect>);
    bytes += static_cast<vm_uint64_t>(collections.size()) * sizeof(CollectionReflect);
    bytes += static_cast<vm_uint64_t>(linearParamNames.capacity()) * sizeof(std::string);
    bytes += static_cast<vm_uint64_t>(linearParams.capacity()) * sizeof(vm_reflect_param_t);
    for (const auto& name : linearParamNames) {
        bytes += name.size() + 1;
    }
    for (const auto& structure : structures) {
        bytes += structure.name.size() + 1;
        bytes += static_cast<vm_uint64_t>(structure.fieldNames.capacity()) * sizeof(std::string);
        bytes += static_cast<vm_uint64_t>(structure.fields.capacity()) * sizeof(vm_reflect_field_t);
        bytes += static_cast<vm_uint64_t>(structure.fieldTypes.capacity()) * sizeof(vm_uint32_t);
        for (const auto& name : structure.fieldNames) {
            bytes += name.size() + 1;
        }
    }
    return bytes;
}

} // namespace vm
