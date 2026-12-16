#include "garbage-collector.hpp"
#include "module-manager.hpp"
#include "native-manager.hpp"
#include "operations.hpp"
#include "script.hpp"
#include "sources.hpp"
#include "type-conversion.hpp"

using namespace std::literals;

struct _vm : public utils::Object {};

namespace vm {

class VM final : public _vm {
public:
    VM()
        : _moduleManager(_cache), _globalManager(_cache), _nativeManager(_cache), _collectionManager(_cache),
          _garbageCollector(_globalManager, _collectionManager, _futureManager, _threads, _threadHandles) {
        _cache.strTrue = _cache.pool.insert("true");
        _cache.strFalse = _cache.pool.insert("false");
        _cache.strNan = _cache.pool.insert("nan");
        _cache.strInf = _cache.pool.insert("inf");
        _cache.strNegInf = _cache.pool.insert("-inf");
        for (size_t i = 0; i < _cache.strInts.size(); ++i) {
            _cache.strInts[i] = _cache.pool.insert(std::to_string(i));
        }
        (void)_threads.obtain();
        (void)_nativeManager.registerFunc("print", nativePrint);
        (void)_nativeManager.registerFunc("println", nativePrintLn);
        (void)_nativeManager.registerFunc("abs", nativeUnaryFloat<[](float x) { return std::fabs(x); }>);
        (void)_nativeManager.registerFunc("min", nativeBinaryFloat<[](float x, float y) { return std::fmin(x, y); }>);
        (void)_nativeManager.registerFunc("max", nativeBinaryFloat<[](float x, float y) { return std::fmax(x, y); }>);
        (void)_nativeManager.registerFunc("fma", nativeTernaryFloat<[](float a, float b, float c) { return std::fma(a, b, c); }>);
        (void)_nativeManager.registerFunc("copysign", nativeBinaryFloat<[](float x, float y) { return std::copysign(x, y); }>);
        (void)_nativeManager.registerFunc("ceil", nativeUnaryFloat<[](float x) { return std::ceil(x); }>);
        (void)_nativeManager.registerFunc("floor", nativeUnaryFloat<[](float x) { return std::floor(x); }>);
        (void)_nativeManager.registerFunc("round", nativeUnaryFloat<[](float x) { return std::round(x); }>);
        (void)_nativeManager.registerFunc("trunc", nativeUnaryFloat<[](float x) { return std::trunc(x); }>);
        (void)_nativeManager.registerFunc("isinf", nativeFloatPredicate<[](float x) { return std::isinf(x); }>);
        (void)_nativeManager.registerFunc("isnan", nativeFloatPredicate<[](float x) { return std::isnan(x); }>);
        (void)_nativeManager.registerFunc("modf", nativeModf);
        (void)_nativeManager.registerFunc("frexp", nativeFrexp);
        (void)_nativeManager.registerFunc("ldexp", nativeLdexp);
        (void)_nativeManager.registerFunc("float_to_bits", nativeFloatToBits);
        (void)_nativeManager.registerFunc("bits_to_float", nativeBitsToFloat);
        (void)_nativeManager.registerFunc("exp", nativeUnaryFloat<[](float x) { return std::exp(x); }>);
        (void)_nativeManager.registerFunc("exp2", nativeUnaryFloat<[](float x) { return std::exp2(x); }>);
        (void)_nativeManager.registerFunc("log", nativeUnaryFloat<[](float x) { return std::log(x); }>);
        (void)_nativeManager.registerFunc("log2", nativeUnaryFloat<[](float x) { return std::log2(x); }>);
        (void)_nativeManager.registerFunc("log10", nativeUnaryFloat<[](float x) { return std::log10(x); }>);
        (void)_nativeManager.registerFunc("cbrt", nativeUnaryFloat<[](float x) { return std::cbrt(x); }>);
        (void)_nativeManager.registerFunc("pow", nativeBinaryFloat<[](float x, float y) { return std::pow(x, y); }>);
        (void)_nativeManager.registerFunc("sqrt", nativeUnaryFloat<[](float x) { return std::sqrt(x); }>);
        (void)_nativeManager.registerFunc("sin", nativeUnaryFloat<[](float x) { return std::sin(x); }>);
        (void)_nativeManager.registerFunc("cos", nativeUnaryFloat<[](float x) { return std::cos(x); }>);
        (void)_nativeManager.registerFunc("tan", nativeUnaryFloat<[](float x) { return std::tan(x); }>);
        (void)_nativeManager.registerFunc("asin", nativeUnaryFloat<[](float x) { return std::asin(x); }>);
        (void)_nativeManager.registerFunc("acos", nativeUnaryFloat<[](float x) { return std::acos(x); }>);
        (void)_nativeManager.registerFunc("atan", nativeUnaryFloat<[](float x) { return std::atan(x); }>);
        (void)_nativeManager.registerFunc("atan2", nativeBinaryFloat<[](float y, float x) { return std::atan2(y, x); }>);
        (void)_nativeManager.registerFunc("sinh", nativeUnaryFloat<[](float x) { return std::sinh(x); }>);
        (void)_nativeManager.registerFunc("cosh", nativeUnaryFloat<[](float x) { return std::cosh(x); }>);
        (void)_nativeManager.registerFunc("tanh", nativeUnaryFloat<[](float x) { return std::tanh(x); }>);
        (void)_nativeManager.registerFunc("asinh", nativeUnaryFloat<[](float x) { return std::asinh(x); }>);
        (void)_nativeManager.registerFunc("acosh", nativeUnaryFloat<[](float x) { return std::acosh(x); }>);
        (void)_nativeManager.registerFunc("atanh", nativeUnaryFloat<[](float x) { return std::atanh(x); }>);
        (void)_nativeManager.registerFunc("bitfield_extract", nativeBitfieldExtract, nullptr);
        (void)_nativeManager.registerFunc("ubitfield_extract", nativeUbitfieldExtract, nullptr);
        (void)_nativeManager.registerFunc("bitfield_insert", nativeBitfieldInsert, nullptr);
        (void)_nativeManager.registerFunc("imul_extended", nativeImulExtended, nullptr);
        (void)_nativeManager.registerFunc("umul_extended", nativeUmulExtended, nullptr);
        (void)_nativeManager.registerFunc("uadd_carry", nativeUaddCarry, nullptr);
        (void)_nativeManager.registerFunc("usub_borrow", nativeUsubBorrow, nullptr);
        (void)_nativeManager.registerFunc("is_little_endian", nativeIsLittleEndian, nullptr);
        (void)_nativeManager.registerFunc(
            "sign", nativeUnaryFloat<[](float x) { return std::isnan(x) ? x : static_cast<float>((x > 0.0f) - (x < 0.0f)); }>);
        (void)_nativeManager.registerFunc(
            "round_even",
            nativeUnaryFloat<[](float x) {
                const float i = std::floor(x);
                const float f = x - i;
                if (f < 0.5f) {
                    return i;
                }
                if (f > 0.5f) {
                    return i + 1.0f;
                }
                return (std::fmod(i, 2.0f) == 0.0f) ? i : (i + 1.0f);
            }>,
            nullptr);
        (void)_nativeManager.registerFunc(
            "bit_count",
            nativeUnaryInt<[](vm_sint32_t value) { return static_cast<vm_sint32_t>(std::popcount(static_cast<vm_uint32_t>(value))); }>);
        (void)_nativeManager.registerFunc(
            "byte_swap",
            nativeUnaryInt<[](vm_sint32_t value) { return static_cast<vm_sint32_t>(utils::swapBytes(static_cast<vm_uint32_t>(value))); }>);
        (void)_nativeManager.registerFunc("rotl", nativeBinaryInt<[](vm_sint32_t value, vm_sint32_t shift) {
                                              return static_cast<vm_sint32_t>(std::rotl(static_cast<vm_uint32_t>(value), shift));
                                          }>);

        (void)_nativeManager.registerFunc("rotr", nativeBinaryInt<[](vm_sint32_t value, vm_sint32_t shift) {
                                              return static_cast<vm_sint32_t>(std::rotr(static_cast<vm_uint32_t>(value), shift));
                                          }>);
        (void)_nativeManager.registerFunc(
            "is_power_of_two",
            nativeIntPredicate<[](vm_sint32_t value) { return value > 0 && std::has_single_bit(static_cast<vm_uint32_t>(value)); }>);
        (void)_nativeManager.registerFunc("find_lsb", nativeUnaryInt<[](vm_sint32_t value) {
                                              if (value == 0) {
                                                  return -1;
                                              }
                                              return static_cast<vm_sint32_t>(std::countr_zero(static_cast<vm_uint32_t>(value)));
                                          }>);
        (void)_nativeManager.registerFunc("find_msb", nativeUnaryInt<[](vm_sint32_t value) {
                                              const vm_uint32_t u =
                                                  value < 0 ? ~static_cast<vm_uint32_t>(value) : static_cast<vm_uint32_t>(value);
                                              if (u == 0) {
                                                  return -1;
                                              }
                                              return 31 - static_cast<vm_sint32_t>(std::countl_zero(u));
                                          }>);
        (void)_nativeManager.registerFunc("bitfield_reverse", nativeUnaryInt<[](vm_sint32_t value) {
                                              vm_uint32_t v = static_cast<vm_uint32_t>(value);
                                              v = ((v >> 1) & 0x55555555u) | ((v & 0x55555555u) << 1);
                                              v = ((v >> 2) & 0x33333333u) | ((v & 0x33333333u) << 2);
                                              v = ((v >> 4) & 0x0F0F0F0Fu) | ((v & 0x0F0F0F0Fu) << 4);
                                              v = ((v >> 8) & 0x00FF00FFu) | ((v & 0x00FF00FFu) << 8);
                                              v = (v >> 16) | (v << 16);
                                              return static_cast<vm_sint32_t>(v);
                                          }>);
        _collectionManager.registerBuiltins(_nativeManager);
    }

    ~VM() {
        _garbageCollector.shutdown();
        _garbageCollector.reportFailure(this, _logger, _loggerData);
    }

    [[nodiscard]] vm_script_h loadScript(vm_script_h script, bool forceLoad) noexcept {
        if (auto module = _moduleManager.getModule(script)) {
            if (forceLoad) {
                _globalManager.addGlobals(script, module->bytecode());
                _nativeManager.addNatives(script, module->bytecode());
            }
        }
        return script;
    }

    [[nodiscard]] vm_script_h loadScriptFromMemory(std::span<const vm_char_t> code) noexcept {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        try {
            auto [script, loaded] = _moduleManager.loadScript(code);
            return loadScript(script, loaded);
        } catch (const std::bad_alloc&) {
            return Undefined;
        }
    }

#ifndef VM_PLATFORM_WEB
    [[nodiscard]] vm_script_h loadScriptFromFile(vm_utf8_t file) noexcept {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        try {
            auto [script, loaded] = _moduleManager.loadScript(file, _importDirs);
            return loadScript(script, loaded);
        } catch (const std::bad_alloc&) {
            return Undefined;
        }
    }
#endif

    [[nodiscard]] vm_thread_h createThread(vm_script_h script) noexcept {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        try {
            if (auto scriptPtr = _moduleManager.getModule(script)) {
                auto [handle, thread] = _threads.obtainAndAccess();
                _threadHandles.push_back(handle);
                auto bytecode = scriptPtr->bytecode();
                thread->state = VM_THREAD_STATE_RUNNING;
                thread->script = script;
                thread->stackPos = utils::read<vm_script_export_t>(bytecode).root_frame_slots;
                thread->frameCount = 1;
                return handle;
            }
        } catch (const std::bad_alloc&) {
        }
        return Undefined;
    }

    void destroyThread(vm_thread_h thread) noexcept {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        if (_threads.contains(thread)) {
            _threads.access(thread)->state = VM_THREAD_STATE_DEAD;
        }
    }

    [[nodiscard]] vm_thread_state_t getThreadState(vm_thread_h thread) const noexcept {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        return _threads.contains(thread) ? _threads.access(thread)->state : VM_THREAD_STATE_DEAD;
    }

    [[nodiscard]] vm_value_t* getThreadStackN(vm_thread_h thread, vm_uint16_t offset, vm_uint16_t count) noexcept {
        if (auto threadPtr = _threads.access(thread)) {
            if (threadPtr->stackPos <= StackSize && offset <= threadPtr->stackPos) {
                const auto start = threadPtr->stackPos - offset;
                if (count <= StackSize - start) {
                    return &threadPtr->stack[start];
                }
            }
        }
        return nullptr;
    }

    [[nodiscard]] const vm_value_t* getThreadArg(vm_thread_h thread, vm_uint32_t index) const noexcept {
        if (const auto threadPtr = _threads.access(thread)) {
            if (threadPtr->stackPos <= StackSize && threadPtr->currentNativeParamCount <= threadPtr->stackPos &&
                index < threadPtr->currentNativeParamCount) {
                const auto argBase = threadPtr->stackPos - threadPtr->currentNativeParamCount;
                const auto slot = argBase + index;
                if (slot < threadPtr->stackPos && slot < StackSize) {
                    return &threadPtr->stack[slot];
                }
            }
        }
        return nullptr;
    }

    void setThreadResult(vm_thread_h thread, vm_uint32_t index, const vm_value_t& value) {
        if (const auto threadPtr = _threads.access(thread)) {
            if (threadPtr->stackPos <= StackSize && index < threadPtr->currentNativeReturnCount &&
                index < StackSize - threadPtr->stackPos) {
                threadPtr->stack[threadPtr->stackPos + index] = value;
            }
        }
    }

    [[nodiscard]] const vm_reflect_func_t* reflectNativeFunc(vm_native_h native) {
        if (auto script = _nativeManager.script(native); script != Undefined) {
            if (const auto module = _moduleManager.getModule(script)) {
                return _nativeManager.reflect(native, module->bytecode());
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::string_view getString(vm_string_h str) const noexcept {
        return _cache.pool[str];
    }

    [[nodiscard]] vm_string_h internString(vm_utf8_t str) noexcept {
        return _cache.pool.insert(str);
    }

    [[nodiscard]] bool collectionContains(const vm_value_t& collection, const vm_value_t& key) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            return _collectionManager.isValidHandle(handle) && _collectionManager.contains(handle, key);
        }
        return false;
    }

    [[nodiscard]] bool collectionRemove(const vm_value_t& collection, const vm_value_t& key) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            return _collectionManager.isValidHandle(handle) && _collectionManager.remove(handle, key);
        }
        return false;
    }

    [[nodiscard]] vm_uint32_t collectionLength(const vm_value_t& collection) const noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            if (_collectionManager.isValidHandle(handle)) {
                return _collectionManager.length(handle);
            }
        }
        return 0;
    }

    void collectionClear(const vm_value_t& collection) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            if (_collectionManager.isValidHandle(handle)) {
                _collectionManager.clear(handle);
            }
        }
    }

    [[nodiscard]] vm_value_t collectionCopy(const vm_value_t& collection) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            if (_collectionManager.isValidHandle(handle)) {
                try {
                    auto newHandle = _collectionManager.copy(handle);
                    vm_value_t result;
                    result.type = collection.type;
                    if (result.type == VM_VALUE_TYPE_ARRAY) {
                        result.arr.handle = newHandle.handle;
                    } else {
                        result.map.handle = newHandle.handle;
                    }
                    return result;
                } catch (const std::bad_alloc&) {
                    return {};
                }
            }
        }
        return {};
    }

    [[nodiscard]] vm_value_t arraySlice(const vm_value_t& collection, vm_uint32_t startItem, vm_uint32_t itemCount) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY) {
            try {
                const auto handle = _collectionManager.arraySlice(collection.arr, startItem, itemCount);
                if (handle != Undefined) {
                    vm_value_t result;
                    result.type = VM_VALUE_TYPE_ARRAY;
                    result.arr.handle = handle.handle;
                    return result;
                }
            } catch (const std::bad_alloc&) {
            }
        }
        return {};
    }

    [[nodiscard]] vm_value_t mapItems(const vm_value_t& map, bool keys) noexcept {
        if (map.type == VM_VALUE_TYPE_MAP) {
            try {
                const auto handle = _collectionManager.mapItems(map.map, keys);
                if (handle != Undefined) {
                    return vm_value_t{.type = VM_VALUE_TYPE_ARRAY, .arr = handle};
                }
            } catch (const std::bad_alloc&) {
            }
        }
        return {};
    }

    [[nodiscard]] bool arraySort(const vm_value_t& array) noexcept {
        return array.type == VM_VALUE_TYPE_ARRAY && _collectionManager.sortArray(array.arr);
    }

    [[nodiscard]] bool arrayReverse(const vm_value_t& array) noexcept {
        return array.type == VM_VALUE_TYPE_ARRAY && _collectionManager.reverseArray(array.arr);
    }

    [[nodiscard]] vm_sint32_t
    arrayBound(const vm_value_t& array, const vm_value_t* value, vm_uint16_t valueSlots, bool upper) const noexcept {
        return array.type == VM_VALUE_TYPE_ARRAY ? _collectionManager.arrayBound(array.arr, value, valueSlots, upper) : -1;
    }

    [[nodiscard]] vm_uint16_t
    collectionGet(const vm_value_t& collection, const vm_value_t& key, vm_value_t* item, vm_uint16_t itemSlots) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            if (!_collectionManager.isValidHandle(handle) || !item) {
                return 0;
            }
            const auto itemSize = _collectionManager.getItemSize(handle);
            if (itemSlots < itemSize) {
                return 0;
            }
            const auto source = _collectionManager.get(handle, key);
            if (!source) {
                return 0;
            }
            std::copy_n(source, itemSize, item);
            return itemSize;
        }
        return 0;
    }

    [[nodiscard]] vm_uint16_t
    collectionSet(const vm_value_t& collection, const vm_value_t& key, const vm_value_t* item, vm_uint16_t itemSlots) noexcept {
        if (collection.type == VM_VALUE_TYPE_ARRAY || collection.type == VM_VALUE_TYPE_MAP) {
            const Collection::Handle handle{collection.type == VM_VALUE_TYPE_ARRAY ? collection.arr.handle : collection.map.handle};
            if (!_collectionManager.isValidHandle(handle) || !item) {
                return 0;
            }
            const auto itemSize = _collectionManager.getItemSize(handle);
            if (itemSlots >= itemSize) {
                return _collectionManager.set(handle, key, item) ? itemSize : 0;
            }
        }
        return 0;
    }

    [[nodiscard]] vm_uint32_t collectionGetKeys(const vm_value_t& collection, vm_value_t* keys, vm_uint32_t keyCapacity) const noexcept {
        if (collection.type != VM_VALUE_TYPE_MAP || !keys) {
            return 0;
        }
        return _collectionManager.getKeys({collection.map.handle}, keys, keyCapacity);
    }

    [[nodiscard]] vm_value_t newValueArray(vm_uint16_t itemSlots) noexcept {
        const auto handle = _collectionManager.newArray(itemSlots);
        if (handle == Undefined) {
            return {};
        }
        vm_value_t result;
        result.type = VM_VALUE_TYPE_ARRAY;
        result.arr.handle = handle.handle;
        return result;
    }

    [[nodiscard]] vm_value_t newValueMap(vm_uint16_t itemSlots) noexcept {
        const auto handle = _collectionManager.newMap(itemSlots);
        if (handle == Undefined) {
            return {};
        }
        vm_value_t result;
        result.type = VM_VALUE_TYPE_MAP;
        result.map.handle = handle.handle;
        return result;
    }

    [[nodiscard]] NativeManager& native() noexcept {
        return _nativeManager;
    }

    void getImportDirs(vm_uint32_t& dirCount, vm_utf8_t* dirs) const noexcept {
        if (dirs) {
            dirCount = std::min(dirCount, static_cast<vm_uint32_t>(_importStrDirs.size()));
            for (vm_uint32_t i = 0; i < dirCount; ++i) {
                dirs[i] = _importStrDirs[i].c_str();
            }
        } else {
            dirCount = (vm_uint32_t)_importStrDirs.size();
        }
    }

    void setImportDirs(std::span<const vm_utf8_t> dirs) noexcept {
        _importDirs.clear();
        _importDirs.reserve(dirs.size());
        std::copy(dirs.begin(), dirs.end(), std::back_inserter(_importDirs));
        for (auto& dir : _importDirs) {
            dir.make_preferred();
        }

        _importStrDirs.clear();
        _importStrDirs.reserve(_importDirs.size());
        for (const auto& dir : _importDirs) {
            _importStrDirs.emplace_back(dir.string());
        }
    }

    [[nodiscard]] vm_import_callback_t getImporter(vm_data_t* data) const noexcept {
        if (data) {
            *data = _importerData;
        }
        return _importer;
    }

    void setImporter(vm_import_callback_t callback, vm_data_t data) noexcept {
        if (callback) {
            _importer = callback;
            _importerData = data;
        } else {
            _importer = nullptr;
            _importerData = nullptr;
        }
    }

    [[nodiscard]] vm_release_import_callback_t getReleaseImport(vm_data_t* data) const noexcept {
        if (data) {
            *data = _releaseImportData;
        }
        return _releaseImport;
    }

    void setReleaseImport(vm_release_import_callback_t callback, vm_data_t data) noexcept {
        if (callback) {
            _releaseImport = callback;
            _releaseImportData = data;
        } else {
            _releaseImport = nullptr;
            _releaseImportData = nullptr;
        }
    }

    [[nodiscard]] vm_uint32_t getMaxIterationsPerStep() const noexcept {
        return _maxIterationsPerStep;
    }

    void setMaxIterationsPerStep(vm_uint32_t maxIterations) noexcept {
        _maxIterationsPerStep = maxIterations;
    }

    [[nodiscard]] vm_uint32_t getGcInterval() const noexcept {
        return _garbageCollector.interval();
    }

    void setGcInterval(vm_uint32_t intervalMs) noexcept {
        _garbageCollector.setInterval(intervalMs);
    }

    [[nodiscard]] bool isGcMultithreaded() const noexcept {
        return _garbageCollector.multithreaded();
    }

    void fetchStatistics(vm_statistics_t& statistics) const noexcept {
        statistics.thread_capacity = _threads.capacity();
        statistics.thread_live_count = 0;
        statistics.stack_reserved_bytes = static_cast<vm_uint64_t>(_threads.capacity()) * StackSize * sizeof(vm_value_t);
        statistics.stack_used_bytes = 0;
        for (const auto handle : _threadHandles) {
            const auto thread = _threads.access(handle);
            if (thread->state == VM_THREAD_STATE_RUNNING || thread->state == VM_THREAD_STATE_WAITING) {
                ++statistics.thread_live_count;
                statistics.stack_used_bytes += static_cast<vm_uint64_t>(thread->stackPos);
            }
        }
        statistics.stack_used_bytes *= sizeof(vm_value_t);
    }

    void getStatistics(vm_statistics_t& statistics) const noexcept {
        statistics = {};
        fetchStatistics(statistics);
        _garbageCollector.fetchStatistics(statistics);
        _moduleManager.fetchStatistics(statistics);
        _globalManager.fetchStatistics(statistics);
        _nativeManager.fetchStatistics(statistics);
    }

    void setGcMultithreaded(bool enabled) noexcept {
        if (!_garbageCollector.setMultithreaded(enabled)) {
            if (_logger) {
                _logger(this, Undefined, 0, "Multithreaded garbage collection is not available in this build", _loggerData);
            }
        }
    }

    [[nodiscard]] vm_logger_callback_t getLogger(vm_data_t* data) {
        if (data) {
            *data = _loggerData;
        }
        return _logger;
    }

    void setLogger(vm_logger_callback_t callback, vm_data_t data) {
        if (callback) {
            _logger = callback;
            _loggerData = data;
        } else {
            _logger = nullptr;
            _loggerData = nullptr;
        }
    }

    [[nodiscard]] bool tick(vm_uint32_t elapsedMs) {
        [[maybe_unused]] auto lock = _garbageCollector.lock();
        if (_garbageCollector.failed()) {
            _garbageCollector.reportFailure(this, _logger, _loggerData);
            return false;
        }
        auto running = true;
        auto instructionLimit = static_cast<size_t>(_maxIterationsPerStep);
        auto startIndex = (size_t)0;
        for (size_t i = 0; i < _threadHandles.size(); ++i) {
            auto handle = _threadHandles[i];
            auto thread = _threads.access(handle);
            if (thread->state == VM_THREAD_STATE_WAITING && thread->waitTicks > 0) {
                thread->waitTicks -= std::min(thread->waitTicks, elapsedMs);
            }
            if (handle == _threadResume) {
                startIndex = i;
            }
        }
        while (running) {
            running = false;
            auto limitReached = false;
            for (size_t i = startIndex; i < _threadHandles.size();) {
                const auto handle = _threadHandles[i++];
                auto thread = _threads.access(handle);
                if (thread->state == VM_THREAD_STATE_DEAD) {
                    for (size_t j = 0; j < _threadHandles.size(); ++j) {
                        if (j != i - 1) {
                            auto otherThread = _threads.access(_threadHandles[j]);
                            if (otherThread->waitThread == handle) {
                                otherThread->waitThread = Undefined;
                                otherThread->state = VM_THREAD_STATE_RUNNING;
                            }
                        }
                    }
                    _threads.release(_threadHandles[--i]);
                    if (_threadHandles.size() > 1) {
                        _threadHandles[i] = _threadHandles.back();
                    }
                    _threadHandles.pop_back();
                    continue;
                }
                if (thread->state == VM_THREAD_STATE_WAITING) {
                    if (thread->waitTicks == 0 && thread->waitThread == Undefined) {
                        thread->state = VM_THREAD_STATE_RUNNING;
                    } else if (
                        thread->waitThread != Undefined &&
                        (!_threads.contains(thread->waitThread) || _threads.access(thread->waitThread)->state == VM_THREAD_STATE_DEAD)) {
                        thread->waitThread = Undefined;
                        thread->state = VM_THREAD_STATE_RUNNING;
                    } else {
                        continue;
                    }
                }
                if (thread->state == VM_THREAD_STATE_RUNNING) {
                    const auto result = stepThread(thread, instructionLimit);
                    if (result == StepResult::DidWork) {
                        running = true;
                        _threadResume = Undefined;
                    } else if (result == StepResult::InstructionLimitReached) {
                        _threadResume = handle;
                        limitReached = true;
                        break;
                    }
                }
            }
            if (limitReached) {
                break;
            }
            if (startIndex != 0) {
                startIndex = 0;
                running = true;
            }
        }
        bool hasLiveThreads = false;
        for (auto handle : _threadHandles) {
            if (_threads.access(handle)->state != VM_THREAD_STATE_DEAD) {
                hasLiveThreads = true;
                break;
            }
        }
        if (!_garbageCollector.run()) {
            _garbageCollector.reportFailure(this, _logger, _loggerData);
            return false;
        }
        return hasLiveThreads;
    }

private:
    static constexpr vm_uint32_t VM_CALL_GLOBAL_FLAG = 0x80000000;
    static constexpr vm_uint32_t VM_CALL_OFFSET_MASK = ~VM_CALL_GLOBAL_FLAG;

    enum class StepResult {
        NoWork,
        DidWork,
        InstructionLimitReached
    };

    [[nodiscard]] StepResult stepThread(ScriptThread* thread, size_t& instructionLimit) {
        auto result = StepResult::NoWork;
        auto module = _moduleManager.getModule(thread->script);
        auto text = module->text();
        auto data = module->data();
        while (thread->state == VM_THREAD_STATE_RUNNING && thread->instructionPos < text.size()) {
            if (instructionLimit == 0) {
                return StepResult::InstructionLimitReached;
            }
            --instructionLimit;
            result = StepResult::DidWork;
            const auto logPos = thread->instructionPos;
            const auto log = [this, thread, logPos](vm_utf8_t message) {
                if (_logger) {
                    _logger(this, _threads.handle(thread), logPos, message, _loggerData);
                }
            };
            const auto opcode = static_cast<vm_opcode_t>(text[thread->instructionPos++]);
            switch (opcode) {
            case VM_OPCODE_NO_OPERATION:
                break;
            case VM_OPCODE_IMPORT: {
                const auto view = utils::readString(text, thread->instructionPos, data);
                if (!_moduleManager.hasModule(view)) {
                    const auto waitThread = import(view, log);
                    module = _moduleManager.getModule(thread->script);
                    module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_NO_OPERATION, 0);
                    if (waitThread != Undefined) {
                        thread->state = VM_THREAD_STATE_WAITING;
                        thread->waitThread = waitThread;
                        return result;
                    }
                }
                break;
            }
            case VM_OPCODE_PUSH_TRUE:
                push(thread, valueFromBool(true), log);
                break;
            case VM_OPCODE_PUSH_FALSE:
                push(thread, valueFromBool(false), log);
                break;
            case VM_OPCODE_PUSH_INT: {
                const auto value = utils::readInt32(text, thread->instructionPos);
                push(thread, valueFromInt32(value), log);
                break;
            }
            case VM_OPCODE_PUSH_FLOAT: {
                const auto value = utils::readFloat(text, thread->instructionPos);
                push(thread, valueFromFloat(value), log);
                break;
            }
            case VM_OPCODE_PUSH_STRING_FROM_DATA: {
                const auto view = utils::readString(text, thread->instructionPos, data);
                const auto str = _cache.pool.insert(view);
                module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_PUSH_STRING, str.handle);
                push(thread, valueFromString({str}), log);
                break;
            }
            case VM_OPCODE_PUSH_STRING: {
                const auto str = utils::readUint32(text, thread->instructionPos);
                push(thread, valueFromString({str}), log);
                break;
            }
            case VM_OPCODE_PUSH_EMPTY_FUTURE:
                push(thread, valueFromFuture(Undefined), log);
                break;
            case VM_OPCODE_PUSH_GLOBAL_BY_NAME: {
                const auto name = utils::readString(text, thread->instructionPos, data);
                if (auto slot = _globalManager.resolveVar(name); slot != Undefined) {
                    module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_PUSH_GLOBAL, slot.handle);
                    push(thread, _globalManager.getVar(slot), log);
                } else {
                    const auto message = fmt::format("Global variable '{}' for reading not found", name);
                    log(message.c_str());
                }
                break;
            }
            case VM_OPCODE_PUSH_GLOBAL: {
                const auto slot = utils::readUint32(text, thread->instructionPos);
                push(thread, _globalManager.getVar({slot}), log);
                break;
            }
            case VM_OPCODE_PUSH_LOCAL: {
                const auto slot = utils::readUint16(text, thread->instructionPos);
                const auto& currentFrame = thread->frames[thread->frameCount - 1];
                const auto localSlot = currentFrame.baseStackPos + slot;
                push(thread, thread->stack[localSlot], log);
                break;
            }
            case VM_OPCODE_PUSH_OUTER_LOCAL: {
                const auto depth = text[thread->instructionPos++];
                const auto slot = utils::readUint16(text, thread->instructionPos);
                vm_uint32_t frameIdx = thread->frameCount - 1;
                for (vm_uint32_t i = 0; i < depth; ++i) {
                    frameIdx = thread->frames[frameIdx].staticFrameIndex;
                }
                const auto& targetFrame = thread->frames[frameIdx];
                const auto localSlot = targetFrame.baseStackPos + slot;
                push(thread, thread->stack[localSlot], log);
                break;
            }
            case VM_OPCODE_POP_GLOBAL_BY_NAME: {
                const auto name = utils::readString(text, thread->instructionPos, data);
                if (auto slot = _globalManager.resolveVar(name); slot != Undefined) {
                    module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_POP_GLOBAL, slot.handle);
                    _globalManager.setVar(slot, pop(thread, log));
                } else {
                    const auto message = fmt::format("Global variable '{}' for writing not found", name);
                    log(message.c_str());
                }
                break;
            }
            case VM_OPCODE_POP_GLOBAL: {
                const auto slot = utils::readUint32(text, thread->instructionPos);
                _globalManager.setVar({slot}, pop(thread, log));
                break;
            }
            case VM_OPCODE_POP_LOCAL: {
                const auto slot = utils::readUint16(text, thread->instructionPos);
                const auto& currentFrame = thread->frames[thread->frameCount - 1];
                const auto val = pop(thread, log);
                const auto localSlot = currentFrame.baseStackPos + slot;
                thread->stack[localSlot] = val;
                break;
            }
            case VM_OPCODE_POP_OUTER_LOCAL: {
                const auto depth = text[thread->instructionPos++];
                const auto slot = utils::readUint16(text, thread->instructionPos);
                vm_uint32_t frameIdx = thread->frameCount - 1;
                for (vm_uint32_t i = 0; i < depth; ++i) {
                    frameIdx = thread->frames[frameIdx].staticFrameIndex;
                }
                const auto& targetFrame = thread->frames[frameIdx];
                const auto localSlot = targetFrame.baseStackPos + slot;
                thread->stack[localSlot] = pop(thread, log);
                break;
            }
            case VM_OPCODE_POP: {
                const auto slot = utils::readUint16(text, thread->instructionPos);
                thread->stackPos -= std::max(slot, static_cast<vm_uint16_t>(1));
                break;
            }
            case VM_OPCODE_BOOL_TO_INT:
                cast<bool, vm_sint32_t>(thread, log);
                break;
            case VM_OPCODE_BOOL_TO_FLOAT:
                cast<bool, vm_float32_t>(thread, log);
                break;
            case VM_OPCODE_BOOL_TO_STRING:
                cast<bool, vm_string_h>(thread, log);
                break;
            case VM_OPCODE_INT_TO_BOOL:
                cast<vm_sint32_t, bool>(thread, log);
                break;
            case VM_OPCODE_INT_TO_FLOAT:
                cast<vm_sint32_t, vm_float32_t>(thread, log);
                break;
            case VM_OPCODE_INT_TO_STRING:
                cast<vm_sint32_t, vm_string_h>(thread, log);
                break;
            case VM_OPCODE_FLOAT_TO_BOOL:
                cast<vm_float32_t, bool>(thread, log);
                break;
            case VM_OPCODE_FLOAT_TO_INT:
                cast<vm_float32_t, vm_sint32_t>(thread, log);
                break;
            case VM_OPCODE_FLOAT_TO_STRING:
                cast<vm_float32_t, vm_string_h>(thread, log);
                break;
            case VM_OPCODE_STRING_TO_BOOL:
                cast<vm_string_h, bool>(thread, log);
                break;
            case VM_OPCODE_STRING_TO_INT:
                cast<vm_string_h, vm_sint32_t>(thread, log);
                break;
            case VM_OPCODE_STRING_TO_FLOAT:
                cast<vm_string_h, vm_float32_t>(thread, log);
                break;
            case VM_OPCODE_BITWISE_NOT:
                operation<BitwiseNot>(thread, log);
                break;
            case VM_OPCODE_LOGICAL_NOT:
                operation<LogicalNot>(thread, log);
                break;
            case VM_OPCODE_NUMERIC_NEGATION:
                operation<NumericNegation>(thread, log);
                break;
            case VM_OPCODE_BITWISE_AND:
                operation<And>(thread, log);
                break;
            case VM_OPCODE_BITWISE_OR:
                operation<Or>(thread, log);
                break;
            case VM_OPCODE_BITWISE_XOR:
                operation<Xor>(thread, log);
                break;
            case VM_OPCODE_SHIFT_LEFT:
                operation<ShiftLeft>(thread, log);
                break;
            case VM_OPCODE_LOGIC_SHIFT_RIGHT:
                operation<LogicShiftRight>(thread, log);
                break;
            case VM_OPCODE_ARITHMETIC_SHIFT_RIGHT:
                operation<ArithmeticShiftRight>(thread, log);
                break;
            case VM_OPCODE_ADD:
                operation<Add>(thread, log);
                break;
            case VM_OPCODE_SUBTRACT:
                operation<Sub>(thread, log);
                break;
            case VM_OPCODE_MULTIPLY:
                operation<Mul>(thread, log);
                break;
            case VM_OPCODE_DIVISION:
                operation<Div>(thread, log);
                break;
            case VM_OPCODE_MOD:
                operation<Mod>(thread, log);
                break;
            case VM_OPCODE_EQUAL:
                operation<Equal>(thread, log);
                break;
            case VM_OPCODE_NOT_EQUAL:
                operation<NotEqual>(thread, log);
                break;
            case VM_OPCODE_LESS:
                operation<Less>(thread, log);
                break;
            case VM_OPCODE_LESS_EQUAL:
                operation<LessEqual>(thread, log);
                break;
            case VM_OPCODE_GREAT:
                operation<Great>(thread, log);
                break;
            case VM_OPCODE_GREAT_EQUAL:
                operation<GreatEqual>(thread, log);
                break;
            case VM_OPCODE_FUNCTION_PROLOGUE: {
                const auto depth = text[thread->instructionPos++];
                const auto slots = utils::readUint16(text, thread->instructionPos);
                const auto params = text[thread->instructionPos++];
                const auto rets = text[thread->instructionPos++];
                auto& frame = thread->frames[thread->frameCount - 1];
                if (thread->stackPos > StackSize || params > thread->stackPos || slots < params ||
                    slots - params > StackSize - thread->stackPos) {
                    log("Invalid function frame stack state");
                    thread->state = VM_THREAD_STATE_DEAD;
                    return result;
                }
                frame.argCount = params;
                frame.baseStackPos -= params;
                frame.returnCount = rets;
                frame.lexicalDepth = depth;
                std::fill_n(thread->stack + thread->stackPos, slots - params, vm_value_t{});
                thread->stackPos += slots - params;
                if (depth == 0) {
                    frame.staticFrameIndex = 0;
                } else if (thread->frameCount > 1) {
                    const auto prevIdx = thread->frameCount - 2;
                    const auto prevDepth = thread->frames[prevIdx].lexicalDepth;
                    if (prevDepth >= depth) {
                        frame.staticFrameIndex = thread->frames[prevIdx].staticFrameIndex;
                    } else if (prevDepth == depth - 1) {
                        frame.staticFrameIndex = prevIdx;
                    } else {
                        vm_uint32_t parentIdx = prevIdx;
                        const vm_uint32_t targetDepth = depth - 1;
                        while (parentIdx > 0 && thread->frames[parentIdx].lexicalDepth != targetDepth) {
                            parentIdx--;
                        }
                        frame.staticFrameIndex = parentIdx;
                    }
                } else {
                    const auto message = fmt::format("Function prologue with depth {} is invalid", depth);
                    log(message.c_str());
                }
                break;
            }
            case VM_OPCODE_CALL_NATIVE_BY_NAME: {
                const auto name = utils::readString(text, thread->instructionPos, data);
                if (auto native = _nativeManager.find(name); native != Undefined) {
                    module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_CALL_NATIVE, native.handle);
                    const auto func = _nativeManager.func(native);
                    callNative(thread, native, *func, log);
                } else {
                    const auto message = fmt::format("Native function '{}' not found", name);
                    log(message.c_str());
                }
                break;
            }
            case VM_OPCODE_CALL_NATIVE: {
                const auto native = utils::readUint32(text, thread->instructionPos);
                const auto func = _nativeManager.func({native});
                callNative(thread, {native}, *func, log);
                break;
            }
            case VM_OPCODE_CALL_BY_NAME: {
                const auto name = utils::readString(text, thread->instructionPos, data);
                if (auto slot = _globalManager.resolveFunc(name); slot != Undefined) {
                    module->modifyOpcode(thread->instructionPos - 5, VM_OPCODE_CALL, slot.handle | VM_CALL_GLOBAL_FLAG);
                    const auto& func = _globalManager.getFunc(slot);
                    call(thread, func.offset, func.script, module, log);
                    text = module->text();
                    data = module->data();
                } else {
                    const auto message = fmt::format("Function '{}' not found", name);
                    log(message.c_str());
                }
                break;
            }
            case VM_OPCODE_CALL: {
                const auto address = utils::readUint32(text, thread->instructionPos);
                if (address & VM_CALL_GLOBAL_FLAG) {
                    const auto slot = address & VM_CALL_OFFSET_MASK;
                    const auto& func = _globalManager.getFunc({slot});
                    call(thread, func.offset, func.script, module, log);
                } else {
                    call(thread, address, thread->script, module, log);
                }
                text = module->text();
                data = module->data();
                break;
            }
            case VM_OPCODE_RETURN: {
                if (thread->frameCount == 0) {
                    log("It is not possible to return from the root");
                    thread->state = VM_THREAD_STATE_DEAD;
                    return result;
                }
                const auto& activeFrame = thread->frames[thread->frameCount - 1];
                std::array<vm_value_t, 0xFF> returnValues{};
                if (thread->stackPos < activeFrame.returnCount || activeFrame.baseStackPos + activeFrame.returnCount > StackSize) {
                    log("Invalid function return stack state");
                    thread->state = VM_THREAD_STATE_DEAD;
                    return result;
                }
                const auto returnBase = thread->stackPos - activeFrame.returnCount;
                for (vm_uint32_t i = 0; i < activeFrame.returnCount; ++i) {
                    returnValues[i] = thread->stack[returnBase + i];
                }
                const auto& frame = thread->frames[--thread->frameCount];
                swapScript(thread, frame.prevScript, module);
                thread->stackPos = frame.baseStackPos;
                for (vm_uint32_t i = 0; i < frame.returnCount; ++i) {
                    thread->stack[thread->stackPos++] = returnValues[i];
                }
                thread->instructionPos = frame.returnInstructionPos;
                text = module->text();
                data = module->data();
                break;
            }
            case VM_OPCODE_SPAWN_BY_NAME:
            case VM_OPCODE_SPAWN:
            case VM_OPCODE_AWAIT:
                log("Coroutine opcodes are not implemented yet");
                thread->state = VM_THREAD_STATE_DEAD;
                return result;
            case VM_OPCODE_JUMP:
                thread->instructionPos = utils::readUint32(text, thread->instructionPos);
                break;
            case VM_OPCODE_JUMP_IF_FALSE: {
                const auto target = utils::readUint32(text, thread->instructionPos);
                const auto value = pop(thread, log);
                if (value.type == VM_VALUE_TYPE_BOOL) {
                    if (!value.b) {
                        thread->instructionPos = target;
                    }
                } else {
                    log("The operand is not a boolean type");
                }
                break;
            }
            case VM_OPCODE_YIELD:
                thread->state = VM_THREAD_STATE_WAITING;
                thread->waitTicks = 0;
                break;
            case VM_OPCODE_WAIT: {
                const auto value = pop(thread, log);
                if (value.type == VM_VALUE_TYPE_INT) {
                    if (value.i32 > 0) {
                        thread->state = VM_THREAD_STATE_WAITING;
                        thread->waitTicks = value.i32;
                    }
                } else {
                    log("The operand is not a int type");
                }
                break;
            }
            case VM_OPCODE_HALT:
                thread->state = VM_THREAD_STATE_DEAD;
                return result;
            default: {
                const auto message = fmt::format("Unknown opcode {0:#x}", static_cast<int>(opcode));
                log(message.c_str());
                thread->state = VM_THREAD_STATE_DEAD;
                return result;
            }
            }
        }
        return result;
    }

    template <typename Logger>
    void push(ScriptThread* thread, const vm_value_t& value, Logger&& log) {
        if (thread->stackPos < StackSize) {
            thread->stack[thread->stackPos++] = value;
        } else {
            log("Call Stack Overflow in thread");
        }
    }

    template <typename Logger>
    [[nodiscard]] vm_value_t pop(ScriptThread* thread, Logger&& log) {
        if (thread->stackPos > 0) {
            return thread->stack[--thread->stackPos];
        } else {
            log("There are no values in the stack.");
            return valueFromInt32(0);
        }
    }

    template <typename Logger>
    vm_thread_h import(std::string_view moduleName, Logger&& log) {
        vm_script_h script = Undefined;
        if (auto it = std::find_if(
                std_sources.begin(), std_sources.end(), [&moduleName, &script](const auto& source) { return source.first == moduleName; });
            it != std_sources.end()) {
            script = loadScriptFromMemory({(const vm_char_t*)it->second.data(), it->second.size()});
        }
        if (script == Undefined && _importer) {
            if (auto bytecode = _importer(this, moduleName.data(), _importerData)) {
                script = loadScriptFromMemory({bytecode->data, bytecode->size});
                if (_releaseImport) {
                    _releaseImport(this, bytecode, _releaseImportData);
                }
            }
        }
#ifndef VM_PLATFORM_WEB
        if (script == Undefined) {
            script = loadScriptFromFile(moduleName.data());
        }
#endif
        if (script == Undefined) {
            const auto message = fmt::format("Module '{}' not found", moduleName);
            log(message.c_str());
        }
        return createThread(script);
    }

    template <typename Logger>
    void callNative(ScriptThread* thread, vm_native_h nativeHandle, const Native& native, Logger&& log) {
        if (thread->stackPos > StackSize) {
            log("Call Stack Overflow in thread");
            return;
        }

        auto paramSlotCount = static_cast<vm_uint32_t>(native.paramSlotCount);
        auto returnSlotCount = static_cast<vm_uint32_t>(native.returnSlotCount);
        if (native.func && native.calcSlots) {
            if (paramSlotCount > thread->stackPos) {
                log("Call Stack Underflow in thread");
                return;
            }
            const auto slots =
                native.calcSlots(this, _threads.handle(thread), nativeHandle, static_cast<vm_uint16_t>(paramSlotCount), native.data);
            paramSlotCount = slots.first;
            returnSlotCount = slots.second;
        }

        if (paramSlotCount > thread->stackPos) {
            log("Call Stack Underflow in thread");
            return;
        }
        if (returnSlotCount > StackSize - thread->stackPos) {
            log("Call Stack Overflow in thread");
            return;
        }

        if (native.func) {
            thread->currentNative = nativeHandle;
            thread->currentNativeParamCount = paramSlotCount;
            thread->currentNativeReturnCount = returnSlotCount;
            native.func(this, _threads.handle(thread), nativeHandle, static_cast<vm_uint16_t>(paramSlotCount), native.data);
        }

        const auto argBase = thread->stackPos - paramSlotCount;
        if (returnSlotCount > 0) {
            std::memmove(&thread->stack[argBase], &thread->stack[thread->stackPos], returnSlotCount * sizeof(vm_value_t));
        }
        thread->stackPos = argBase + returnSlotCount;
    }

    template <typename Logger>
    void call(ScriptThread* thread, vm_uint32_t address, vm_script_h script, Module*& module, Logger&& log) {
        if (thread->frameCount >= MaxFrames) {
            log("Call Stack Overflow in thread");
            thread->state = VM_THREAD_STATE_DEAD;
            return;
        }
        auto& frame = thread->frames[thread->frameCount++];
        frame.returnInstructionPos = thread->instructionPos;
        frame.prevScript = thread->script;
        frame.baseStackPos = thread->stackPos;

        swapScript(thread, script, module);
        thread->stackPos = frame.baseStackPos;
        thread->instructionPos = address;
    }

    void swapScript(ScriptThread* thread, vm_script_h script, Module*& module) noexcept {
        if (thread->script != script) {
            module = _moduleManager.getModule(script);
            thread->script = script;
        }
    }

    template <typename From, typename To, typename Logger>
    void cast(ScriptThread* thread, Logger&& log) {
        auto failed = false;
        auto value = pop(thread, log);
        thread->stack[thread->stackPos++] = Cast<From, To>::cast(value, _cache, failed);
        if (failed) {
            log("Operand type casting error");
        }
    }

    template <typename Op, typename Logger>
    void operation(ScriptThread* thread, Logger&& log) noexcept {
        if constexpr (Op::isUnary) {
            const auto a = pop(thread, log);
            if constexpr (Op::isLogic) {
                thread->stack[thread->stackPos++] = logicOperation<Op>(a, a, std::move(log));
            } else {
                thread->stack[thread->stackPos++] = arithmeticOperation<Op>(a, a, std::move(log));
            }
        } else {
            const auto b = pop(thread, log);
            const auto a = pop(thread, log);
            if constexpr (Op::isLogic) {
                thread->stack[thread->stackPos++] = logicOperation<Op>(a, b, std::move(log));
            } else {
                thread->stack[thread->stackPos++] = arithmeticOperation<Op>(a, b, std::move(log));
            }
        }
    }

    template <typename Op, typename Logger>
    [[nodiscard]] vm_value_t logicOperation(const vm_value_t& a, const vm_value_t& b, Logger&& log) noexcept {
        if (a.type == b.type && Op::allowed(a.type)) {
            switch (a.type) {
            case VM_VALUE_TYPE_BOOL:
                return valueFromBool(Op::op(a.b != 0, b.b != 0, _cache.pool));
            case VM_VALUE_TYPE_INT:
                return valueFromBool(Op::op(a.i32, b.i32, _cache.pool));
            case VM_VALUE_TYPE_FLOAT:
                return valueFromBool(Op::op(a.f32, b.f32, _cache.pool));
            case VM_VALUE_TYPE_STRING:
                return valueFromBool(Op::op(a.str, b.str, _cache.pool));
            default:
                assert(!"unreachable code");
                break;
            }
        }
        log("The logical operation cannot be performed because the operand types do not match");
        return valueFromBool(false);
    }

    template <typename Op, typename Logger>
    [[nodiscard]] vm_value_t arithmeticOperation(const vm_value_t& a, const vm_value_t& b, Logger&& log) noexcept {
        if (a.type == b.type && Op::allowed(a.type)) {
            switch (a.type) {
            case VM_VALUE_TYPE_BOOL:
                return valueFromBool(Op::op(a.b != 0, b.b != 0, _cache.pool));
            case VM_VALUE_TYPE_INT:
                return valueFromInt32(Op::op(a.i32, b.i32, _cache.pool));
            case VM_VALUE_TYPE_FLOAT:
                return valueFromFloat(Op::op(a.f32, b.f32, _cache.pool));
            case VM_VALUE_TYPE_STRING:
                return valueFromString(Op::op(a.str, b.str, _cache.pool));
            default:
                assert(!"unreachable code");
                break;
            }
        }
        log("The arithmetic operation cannot be performed because the operand types do not match");
        return valueFromInt32(0);
    }

    void print(vm_thread_h thread, vm_uint16_t argCount, bool nl) {
        if (argCount == 1) {
            if (const auto arg = getThreadArg(thread, 0); arg && arg->type == VM_VALUE_TYPE_STRING) {
                std::cout << _cache.pool[arg->str];
                if (nl) {
                    std::cout << std::endl;
                }
            }
        }
    }

    static void nativePrint(vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t argCount, vm_data_t /* data */) {
        static_cast<VM*>(vm)->print(thread, argCount, false);
    }

    static void nativePrintLn(vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t argCount, vm_data_t /* data */) {
        static_cast<VM*>(vm)->print(thread, argCount, true);
    }

    template <auto Fn>
    static void nativeUnaryInt(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromInt32(Fn(x->i32)));
        }
    }

    template <auto Fn>
    static void nativeBinaryInt(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromInt32(Fn(x->i32, y->i32)));
        }
    }

    template <auto Fn>
    static void nativeIntPredicate(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromBool(Fn(x->i32)));
        }
    }

    template <auto Fn>
    static void nativeUnaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(x->f32)));
        }
    }

    template <auto Fn>
    static void nativeBinaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_FLOAT && y->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(x->f32, y->f32)));
        }
    }

    template <auto Fn>
    static void nativeTernaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto a = engine->getThreadArg(thread, 0);
        const auto b = engine->getThreadArg(thread, 1);
        const auto c = engine->getThreadArg(thread, 2);
        if (a && b && c && a->type == VM_VALUE_TYPE_FLOAT && b->type == VM_VALUE_TYPE_FLOAT && c->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(a->f32, b->f32, c->f32)));
        }
    }

    template <auto Fn>
    static void nativeFloatPredicate(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromBool(Fn(x->f32)));
        }
    }

    static void nativeModf(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            float whole = 0.0f;
            const float fract = std::modf(x->f32, &whole);
            engine->setThreadResult(thread, 0, valueFromFloat(whole));
            engine->setThreadResult(thread, 1, valueFromFloat(fract));
        }
    }

    static void nativeFrexp(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            int exp = 0;
            const float sig = std::frexp(x->f32, &exp);
            engine->setThreadResult(thread, 0, valueFromFloat(sig));
            engine->setThreadResult(thread, 1, valueFromInt32(exp));
        }
    }

    static void nativeLdexp(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto exp = engine->getThreadArg(thread, 1);

        if (x && exp && x->type == VM_VALUE_TYPE_FLOAT && exp->type == VM_VALUE_TYPE_INT) {
            const float res = std::ldexp(x->f32, exp->i32);
            engine->setThreadResult(thread, 0, valueFromFloat(res));
        }
    }

    static void nativeFloatToBits(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto val = engine->getThreadArg(thread, 0); val && val->type == VM_VALUE_TYPE_FLOAT) {
            const auto bits = std::bit_cast<vm_sint32_t>(val->f32);
            engine->setThreadResult(thread, 0, valueFromInt32(bits));
        }
    }

    static void nativeBitsToFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto bits = engine->getThreadArg(thread, 0); bits && bits->type == VM_VALUE_TYPE_INT) {
            const auto val = std::bit_cast<vm_float32_t>(bits->i32);
            engine->setThreadResult(thread, 0, valueFromFloat(val));
        }
    }

    static void nativeUbitfieldExtract(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto val = engine->getThreadArg(thread, 0);
        const auto off = engine->getThreadArg(thread, 1);
        const auto bits = engine->getThreadArg(thread, 2);
        if (val && off && bits && val->type == VM_VALUE_TYPE_INT && off->type == VM_VALUE_TYPE_INT && bits->type == VM_VALUE_TYPE_INT) {
            const vm_uint32_t u = static_cast<vm_uint32_t>(val->i32);
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(0));
                return;
            }
            const vm_uint32_t mask = (b >= 32) ? 0xFFFFFFFFu : ((1u << b) - 1u);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>((u >> o) & mask)));
        }
    }

    static void nativeBitfieldExtract(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto val = engine->getThreadArg(thread, 0);
        const auto off = engine->getThreadArg(thread, 1);
        const auto bits = engine->getThreadArg(thread, 2);
        if (val && off && bits) {
            const vm_uint32_t u = static_cast<vm_uint32_t>(val->i32);
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(0));
                return;
            }
            if (b >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(val->i32 >> o));
                return;
            }
            const vm_uint32_t mask = (1u << b) - 1u;
            vm_uint32_t extracted = (u >> o) & mask;
            if (extracted & (1u << (b - 1))) {
                extracted |= ~mask;
            }
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(extracted)));
        }
    }

    static void nativeBitfieldInsert(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto base = engine->getThreadArg(thread, 0);
        const auto ins = engine->getThreadArg(thread, 1);
        const auto off = engine->getThreadArg(thread, 2);
        const auto bits = engine->getThreadArg(thread, 3);
        if (base && ins && off && bits && base->type == VM_VALUE_TYPE_INT && ins->type == VM_VALUE_TYPE_INT &&
            off->type == VM_VALUE_TYPE_INT && bits->type == VM_VALUE_TYPE_INT) {
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(base->i32));
                return;
            }
            if (b >= 32 && o == 0) {
                engine->setThreadResult(thread, 0, valueFromInt32(ins->i32));
                return;
            }
            const vm_uint32_t mask = ((b >= 32) ? 0xFFFFFFFFu : ((1u << b) - 1u)) << o;
            const vm_uint32_t res = (static_cast<vm_uint32_t>(base->i32) & ~mask) | ((static_cast<vm_uint32_t>(ins->i32) << o) & mask);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(res)));
        }
    }

    static void nativeImulExtended(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            const vm_sint64_t prod = static_cast<vm_sint64_t>(x->i32) * static_cast<vm_sint64_t>(y->i32);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(prod >> 32)));
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_sint32_t>(prod)));
        }
    }

    static void nativeUmulExtended(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            const vm_uint64_t prod =
                static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(x->i32)) * static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(y->i32));
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_uint32_t>(prod >> 32)));
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_uint32_t>(prod)));
        }
    }

    static void nativeUaddCarry(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y) {
            const vm_uint64_t sum =
                static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(x->i32)) + static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(y->i32));
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_uint32_t>(sum)));       // sum
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_uint32_t>(sum >> 32))); // carry (0 или 1)
        }
    }

    static void nativeUsubBorrow(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y) {
            const vm_uint32_t ux = static_cast<vm_uint32_t>(x->i32);
            const vm_uint32_t uy = static_cast<vm_uint32_t>(y->i32);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(ux - uy)));
            engine->setThreadResult(thread, 1, valueFromInt32(ux < uy ? 1 : 0));
        }
    }

    static void nativeIsLittleEndian(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        static_cast<VM*>(vm)->setThreadResult(thread, 0, valueFromBool(std::endian::native == std::endian::little));
    }

    Cache _cache;
    ScriptThreadPool _threads;
    std::vector<vm_thread_h> _threadHandles;
    vm_thread_h _threadResume{};
    ModuleManager _moduleManager;
    GlobalManager _globalManager;
    NativeManager _nativeManager;
    CollectionManager _collectionManager;
    FutureManager _futureManager;
    GarbageCollector _garbageCollector;

    std::vector<std::string> _importStrDirs{};
    std::vector<std::filesystem::path> _importDirs{};
    vm_import_callback_t _importer{};
    vm_release_import_callback_t _releaseImport{};
    vm_uint32_t _maxIterationsPerStep{std::numeric_limits<vm_uint32_t>::max()};
    vm_logger_callback_t _logger{};
    vm_data_t _importerData{};
    vm_data_t _releaseImportData{};
    vm_data_t _loggerData{};
};

} // namespace vm

vm_uint32_t vm_version(void) {
    return VM_VERSION;
}

vm_utf8_t vm_result_to_string(vm_result_t result) {
    switch (result) {
    case VM_RESULT_SUCCESS:
        return "no error has occurred";
    case VM_RESULT_ERROR_UNKNOWN:
        return "unknown error";
    case VM_RESULT_ERROR_OUT_OF_MEMORY:
        return "out of memory";
    case VM_RESULT_ERROR_INVALID_ARG:
        return "invalid argument";
    default:
        return "<unknown result>";
    }
}

vm_uint32_t vm_adler_32(const vm_char_t* buffer, vm_uint32_t size) {
    std::span<const vm_char_t> binary{buffer, size};
    auto view = std::views::all(binary);
    return utils::adler32(std::move(view));
}

vm_bool_t vm_validate_checksum(const vm_char_t* buffer, vm_uint32_t size) {
    std::span<const vm_char_t> binary{buffer, size};
    return utils::validateChecksum(binary) ? 1 : 0;
}

vm_bool_t vm_validate_version(const vm_char_t* buffer, vm_uint32_t size) {
    std::span<const vm_char_t> binary{buffer, size};
    return utils::validateVersion(binary, VM_VERSION) ? 1 : 0;
}

vm_uint16_t vm_read_uint16(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t* offset) {
    if (buffer && offset) {
        const auto result = utils::readUint16({(const vm_uint8_t*)buffer, size}, *offset);
        return result;
    }
    return 0u;
}

vm_uint32_t vm_read_uint32(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t* offset) {
    if (buffer && offset) {
        const auto result = utils::readUint32({(const vm_uint8_t*)buffer, size}, *offset);
        return result;
    }
    return 0u;
}

vm_sint32_t vm_read_int32(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t* offset) {
    if (buffer && offset) {
        const auto result = utils::readInt32({(const vm_uint8_t*)buffer, size}, *offset);
        return result;
    }
    return 0u;
}

vm_float32_t vm_read_float(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t* offset) {
    if (buffer && offset) {
        const auto result = utils::readFloat({(const vm_uint8_t*)buffer, size}, *offset);
        return result;
    }
    return 0u;
}

vm_script_header_t* vm_read_script_header(const vm_char_t* buffer, vm_uint32_t size, vm_script_header_t* header) {
    if (buffer && header) {
        *header = utils::read<vm_script_header_t>(std::span{(const vm_uint8_t*)buffer, size});
    }
    return header;
}

vm_script_table_t* vm_read_script_table(const vm_char_t* buffer, vm_uint32_t size, vm_script_table_t* table) {
    if (buffer && table) {
        *table = utils::read<vm_script_table_t>(std::span{(const vm_uint8_t*)buffer, size});
    }
    return table;
}

vm_script_export_t* vm_read_script_export(const vm_char_t* buffer, vm_uint32_t size, vm_script_export_t* export_table) {
    if (buffer && export_table) {
        *export_table = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size});
    }
    return export_table;
}

vm_script_export_var_t*
vm_read_script_export_var(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t var_index, vm_script_export_var_t* export_var) {
    if (buffer && export_var) {
        const auto bytecode = std::span{(const vm_uint8_t*)buffer, size};
        const auto maxVars = utils::read<vm_script_export_t>(bytecode).var_count;
        if (var_index < maxVars) {
            *export_var = utils::read<vm_script_export_var_t>(bytecode, var_index);
        }
    }
    return export_var;
}

vm_script_export_struct_t* vm_read_script_export_struct(
    const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t struct_index, vm_script_export_struct_t* export_struct) {
    if (buffer && export_struct) {
        const auto maxStructs = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size}).struct_count;
        if (struct_index < maxStructs) {
            *export_struct = utils::read<vm_script_export_struct_t>(std::span{(const vm_uint8_t*)buffer, size}, struct_index);
        }
    }
    return export_struct;
}

vm_script_export_field_t* vm_read_script_export_struct_field(
    const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t struct_index, vm_uint32_t field_index, vm_script_export_field_t* field) {
    if (buffer && field) {
        const auto bytecode = std::span{(const vm_uint8_t*)buffer, size};
        const auto maxStructs = utils::read<vm_script_export_t>(bytecode).struct_count;
        if (struct_index < maxStructs) {
            const auto structure = utils::read<vm_script_export_struct_t>(bytecode, struct_index);
            if (field_index < structure.field_count) {
                *field = utils::read<vm_script_export_field_t>(bytecode, struct_index, field_index);
            }
        }
    }
    return field;
}

vm_script_export_func_t*
vm_read_script_export_func(const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t func_index, vm_script_export_func_t* export_func) {
    if (buffer && export_func) {
        const auto maxFuncs = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size}).func_count;
        if (func_index < maxFuncs) {
            *export_func = utils::read<vm_script_export_func_t>(std::span{(const vm_uint8_t*)buffer, size}, func_index);
        }
    }
    return export_func;
}

vm_script_export_param_t* vm_read_script_export_func_param(
    const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t func_index, vm_uint32_t param_index, vm_script_export_param_t* param) {
    if (buffer && param) {
        const auto maxFuncs = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size}).func_count;
        if (func_index < maxFuncs) {
            const auto maxParams = utils::read<vm_script_export_func_t>(std::span{(const vm_uint8_t*)buffer, size}, func_index).param_count;
            if (param_index < maxParams) {
                *param = utils::read<vm_script_export_param_t>(std::span{(const vm_uint8_t*)buffer, size}, func_index, param_index);
            }
        }
    }
    return param;
}

vm_script_export_native_t* vm_read_script_export_native(
    const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t native_index, vm_script_export_native_t* export_native) {
    if (buffer && export_native) {
        const auto maxNatives = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size}).native_count;
        if (native_index < maxNatives) {
            *export_native = utils::read<vm_script_export_native_t>(std::span{(const vm_uint8_t*)buffer, size}, native_index);
        }
    }
    return export_native;
}

vm_script_export_param_t* vm_read_script_export_native_param(
    const vm_char_t* buffer, vm_uint32_t size, vm_uint32_t native_index, vm_uint32_t param_index, vm_script_export_param_t* param) {
    if (buffer && param) {
        const auto maxNatives = utils::read<vm_script_export_t>(std::span{(const vm_uint8_t*)buffer, size}).native_count;
        if (native_index < maxNatives) {
            const auto maxParams =
                utils::read<vm_script_export_native_t>(std::span{(const vm_uint8_t*)buffer, size}, native_index).param_count;
            if (param_index < maxParams) {
                *param = utils::read<utils::NativeParam>(std::span{(const vm_uint8_t*)buffer, size}, native_index, param_index).param;
            }
        }
    }
    return param;
}

vm_result_t vm_create(vm_t* vm) {
    return vm ? utils::Object::create<vm_result_t, vm::VM>(*vm) : VM_RESULT_ERROR_INVALID_ARG;
}

vm_t vm_reference(vm_t vm) {
    if (vm) {
        vm->as<vm::VM>()->reference();
    }
    return vm;
}

void vm_destroy(vm_t vm) {
    if (vm) {
        vm->as<vm::VM>()->destroy();
    }
}

vm_bool_t vm_tick(vm_t vm, vm_uint32_t elapsed_ms) {
    return vm ? (vm->as<vm::VM>()->tick(elapsed_ms) ? 1 : 0) : 0;
}

vm_script_h vm_load_script_from_file(vm_t vm, vm_utf8_t file) {
#ifdef VM_PLATFORM_WEB
    (void)vm;
    (void)file;
    return Undefined;
#else
    return vm ? vm->as<vm::VM>()->loadScriptFromFile(file) : Undefined;
#endif
}

vm_script_h vm_load_script_from_memory(vm_t vm, const vm_char_t* code, vm_uint32_t code_size) {
    return vm ? vm->as<vm::VM>()->loadScriptFromMemory({code, code_size}) : Undefined;
}

vm_thread_h vm_run_thread(vm_t vm, vm_script_h script) {
    return vm ? vm->as<vm::VM>()->createThread(script) : Undefined;
}

void vm_shutdown_thread(vm_t vm, vm_thread_h thread) {
    if (vm) {
        vm->as<vm::VM>()->destroyThread(thread);
    }
}

vm_thread_state_t vm_get_thread_state(vm_t vm, vm_thread_h thread) {
    return vm ? vm->as<vm::VM>()->getThreadState(thread) : VM_THREAD_STATE_DEAD;
}

vm_value_t vm_get_thread_arg(vm_t vm, vm_thread_h thread, vm_uint32_t index) {
    if (vm) {
        if (auto result = vm->as<vm::VM>()->getThreadArg(thread, index)) {
            return *result;
        }
    }
    return {};
}

vm_value_t* vm::vm_get_thread_stack_n(vm_t vm, vm_thread_h thread, vm_uint16_t offset, vm_uint16_t count) noexcept {
    if (vm) {
        if (auto result = vm->as<vm::VM>()->getThreadStackN(thread, offset, count)) {
            return result;
        }
    }
    return {};
}

void vm_set_thread_result(vm_t vm, vm_thread_h thread, vm_uint32_t index, const vm_value_t* value) {
    if (vm && value) {
        vm->as<vm::VM>()->setThreadResult(thread, index, *value);
    }
}

vm_utf8_t vm_get_string(vm_t vm, vm_string_h string, vm_uint32_t* length) {
    if (vm) {
        auto result = vm->as<vm::VM>()->getString(string);
        if (length) {
            *length = static_cast<vm_uint32_t>(result.length());
        }
        return result.data();
    }
    if (length) {
        *length = 0;
    }
    return "";
}

vm_string_h vm_intern_string(vm_t vm, vm_utf8_t string) {
    return vm ? vm->as<vm::VM>()->internString(string) : Undefined;
}

vm_bool_t vm_value_collection_contains(vm_t vm, const vm_value_t* collection, const vm_value_t* key) {
    return vm && collection && key ? vm->as<vm::VM>()->collectionContains(*collection, *key) : false;
}

vm_bool_t vm_value_collection_remove(vm_t vm, const vm_value_t* collection, const vm_value_t* key) {
    return vm && collection && key ? vm->as<vm::VM>()->collectionRemove(*collection, *key) : false;
}

vm_uint32_t vm_value_collection_length(vm_t vm, const vm_value_t* collection) {
    return vm && collection ? vm->as<vm::VM>()->collectionLength(*collection) : 0;
}

void vm_value_collection_clear(vm_t vm, const vm_value_t* collection) {
    if (vm && collection) {
        vm->as<vm::VM>()->collectionClear(*collection);
    }
}

vm_value_t vm_value_collection_copy(vm_t vm, const vm_value_t* collection) {
    return vm && collection ? vm->as<vm::VM>()->collectionCopy(*collection) : vm_value_t{};
}

vm_value_t vm_value_array_slice(vm_t vm, const vm_value_t* array, vm_uint32_t start_item, vm_uint32_t item_count) {
    return vm && array ? vm->as<vm::VM>()->arraySlice(*array, start_item, item_count) : vm_value_t{};
}

vm_bool_t vm_value_array_sort(vm_t vm, const vm_value_t* array) {
    return vm && array ? vm->as<vm::VM>()->arraySort(*array) : false;
}

vm_bool_t vm_value_array_reverse(vm_t vm, const vm_value_t* array) {
    return vm && array ? vm->as<vm::VM>()->arrayReverse(*array) : false;
}

vm_sint32_t vm_value_array_lowerbound(vm_t vm, const vm_value_t* array, const vm_value_t* value, vm_uint16_t value_slots) {
    return vm && array ? vm->as<vm::VM>()->arrayBound(*array, value, value_slots, false) : -1;
}

vm_sint32_t vm_value_array_upperbound(vm_t vm, const vm_value_t* array, const vm_value_t* value, vm_uint16_t value_slots) {
    return vm && array ? vm->as<vm::VM>()->arrayBound(*array, value, value_slots, true) : -1;
}

vm_uint16_t
vm_value_collection_get(vm_t vm, const vm_value_t* collection, const vm_value_t* key, vm_value_t* item, vm_uint16_t item_slots) {
    return vm && collection && key ? vm->as<vm::VM>()->collectionGet(*collection, *key, item, item_slots) : 0;
}

vm_uint16_t
vm_value_collection_set(vm_t vm, const vm_value_t* collection, const vm_value_t* key, const vm_value_t* item, vm_uint16_t item_slots) {
    return vm && collection && key && item ? vm->as<vm::VM>()->collectionSet(*collection, *key, item, item_slots) : 0;
}

vm_uint32_t vm_value_collection_get_keys(vm_t vm, const vm_value_t* map, vm_value_t* keys, vm_uint32_t key_capacity) {
    return vm && map ? vm->as<vm::VM>()->collectionGetKeys(*map, keys, key_capacity) : 0;
}

vm_value_t vm_value_map_keys(vm_t vm, const vm_value_t* map) {
    return vm && map ? vm->as<vm::VM>()->mapItems(*map, true) : vm_value_t{};
}

vm_value_t vm_value_map_values(vm_t vm, const vm_value_t* map) {
    return vm && map ? vm->as<vm::VM>()->mapItems(*map, false) : vm_value_t{};
}

vm_value_t vm_value_new_array(vm_t vm, vm_uint16_t item_slots) {
    return vm ? vm->as<vm::VM>()->newValueArray(item_slots) : vm_value_t{};
}

vm_value_t vm_value_new_map(vm_t vm, vm_uint16_t item_slots) {
    return vm ? vm->as<vm::VM>()->newValueMap(item_slots) : vm_value_t{};
}

vm_native_callback_t vm_get_native(vm_t vm, vm_native_h native, vm_data_t* data) {
    if (auto nativePtr = vm->as<vm::VM>()->native().func(native)) {
        if (data) {
            *data = nativePtr->data;
        }
        return nativePtr->func;
    }
    return nullptr;
}

vm_native_h vm_register_native(vm_t vm, vm_utf8_t name, vm_native_callback_t func, vm_data_t data) {
    return vm ? vm->as<vm::VM>()->native().registerFunc(name, func, data) : Undefined;
}

void vm_unregister_native(vm_t vm, vm_native_h native) {
    if (vm) {
        vm->as<vm::VM>()->native().unregisterFunc(native);
    }
}

const vm_reflect_func_t* vm_reflect_native_func(vm_t vm, vm_native_h native) {
    if (vm) {
        return vm->as<vm::VM>()->reflectNativeFunc(native);
    }
    return nullptr;
}

void vm_get_import_dirs(vm_t vm, vm_uint32_t* dir_count, vm_utf8_t* dirs) {
    if (dir_count) {
        if (vm) {
            vm->as<vm::VM>()->getImportDirs(*dir_count, dirs);
        } else {
            *dir_count = 0;
        }
    }
}

void vm_set_import_dirs(vm_t vm, vm_uint32_t dir_count, const vm_utf8_t* dirs) {
    if (vm) {
        vm->as<vm::VM>()->setImportDirs({dirs, dir_count});
    }
}

vm_import_callback_t vm_get_importer(vm_t vm, vm_data_t* data) {
    return vm ? vm->as<vm::VM>()->getImporter(data) : nullptr;
}

void vm_set_importer(vm_t vm, vm_import_callback_t callback, vm_data_t data) {
    if (vm) {
        vm->as<vm::VM>()->setImporter(callback, data);
    }
}

vm_release_import_callback_t vm_get_release_import(vm_t vm, vm_data_t* data) {
    return vm ? vm->as<vm::VM>()->getReleaseImport(data) : nullptr;
}

void vm_set_release_import(vm_t vm, vm_release_import_callback_t callback, vm_data_t data) {
    if (vm) {
        vm->as<vm::VM>()->setReleaseImport(callback, data);
    }
}

vm_uint32_t vm_get_max_iterations_per_step(vm_t vm) {
    return vm ? vm->as<vm::VM>()->getMaxIterationsPerStep() : 0;
}

void vm_set_max_iterations_per_step(vm_t vm, vm_uint32_t max_iterations) {
    if (vm) {
        vm->as<vm::VM>()->setMaxIterationsPerStep(max_iterations);
    }
}

vm_uint32_t vm_get_gc_interval(vm_t vm) {
    return vm ? vm->as<vm::VM>()->getGcInterval() : 0;
}

void vm_set_gc_interval(vm_t vm, vm_uint32_t interval_ms) {
    if (vm) {
        vm->as<vm::VM>()->setGcInterval(interval_ms);
    }
}

vm_bool_t vm_get_gc_multithreaded(vm_t vm) {
    return vm && vm->as<vm::VM>()->isGcMultithreaded();
}

void vm_set_gc_multithreaded(vm_t vm, vm_bool_t enabled) {
    if (vm) {
        vm->as<vm::VM>()->setGcMultithreaded(enabled != 0);
    }
}

void vm_get_statistics(vm_t vm, vm_statistics_t* statistics) {
    if (vm && statistics) {
        vm->as<vm::VM>()->getStatistics(*statistics);
    }
}

vm_logger_callback_t vm_get_logger(vm_t vm, vm_data_t* data) {
    return vm ? vm->as<vm::VM>()->getLogger(data) : nullptr;
}

void vm_set_logger(vm_t vm, vm_logger_callback_t callback, vm_data_t data) {
    if (vm) {
        vm->as<vm::VM>()->setLogger(callback, data);
    }
}
