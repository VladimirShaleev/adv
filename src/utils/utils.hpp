#ifndef UTILS_UTILS_HPP
#define UTILS_UTILS_HPP

#if defined(_MSC_VER)
#define UTILS_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define UTILS_FORCE_INLINE __attribute__((always_inline)) inline
#else
#define UTILS_FORCE_INLINE inline
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef ADV_USE_FMT
#include <fmt/format.h>
#else
#include <format>
namespace fmt = std;
#endif

#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/bind.h>
#include <emscripten/val.h>
#endif

#include <vm/vm-script.h>
#include <vm/vm-types.h>
#include <vm/vm-value.h>

template <typename H>
concept IsHandle = requires(std::decay_t<H> handle) {
    handle.handle;
    requires std::integral<std::remove_cvref_t<decltype(handle.handle)>>;
};

template <typename T>
concept IsCollectionHandle = IsHandle<T> && !std::same_as<std::remove_cvref_t<T>, vm_string_h>;

struct UndefinedType {
    template <IsHandle H>
    [[nodiscard]] UTILS_FORCE_INLINE constexpr operator H() const noexcept {
        return H{};
    }
};

inline constexpr UndefinedType Undefined{};

template <IsHandle H>
[[nodiscard]] UTILS_FORCE_INLINE bool operator==(H lhs, H rhs) noexcept {
    return lhs.handle == rhs.handle;
}

template <IsHandle H>
[[nodiscard]] UTILS_FORCE_INLINE std::strong_ordering operator<=>(H lhs, H rhs) noexcept {
    return lhs.handle <=> rhs.handle;
}

template <IsHandle H>
[[nodiscard]] UTILS_FORCE_INLINE bool operator==(H lhs, UndefinedType /* rhs */) noexcept {
    return lhs.handle == 0;
}

template <IsHandle H>
[[nodiscard]] UTILS_FORCE_INLINE std::strong_ordering operator<=>(H lhs, UndefinedType /* rhs */) noexcept {
    return lhs.handle <=> 0;
}
template <vm_value_type_t Type>
struct Tag {
    static constexpr vm_value_type_t type = Type;
};

template <class... Ts>
struct visitor : Ts... {
    using Ts::operator()...;
};

template <class... Ts>
visitor(Ts...) -> visitor<Ts...>;

template <typename Visitor, typename... Args>
UTILS_FORCE_INLINE auto accept(vm_value_type_t type, Visitor&& visit, Args&&... args) {
    switch (type) {
    case VM_VALUE_TYPE_UNKNOWN:
        return visit(Tag<VM_VALUE_TYPE_UNKNOWN>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_BOOL:
        return visit(Tag<VM_VALUE_TYPE_BOOL>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_INT:
        return visit(Tag<VM_VALUE_TYPE_INT>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_FLOAT:
        return visit(Tag<VM_VALUE_TYPE_FLOAT>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_STRING:
        return visit(Tag<VM_VALUE_TYPE_STRING>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_FUTURE:
        return visit(Tag<VM_VALUE_TYPE_FUTURE>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_MONO:
        return visit(Tag<VM_VALUE_TYPE_MONO>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_ARRAY:
        return visit(Tag<VM_VALUE_TYPE_ARRAY>{}, std::forward<Args>(args)...);
    case VM_VALUE_TYPE_MAP:
        return visit(Tag<VM_VALUE_TYPE_MAP>{}, std::forward<Args>(args)...);
    default:
        assert(!"unreachable");
        return visit(Tag<VM_VALUE_TYPE_UNKNOWN>{}, std::forward<Args>(args)...);
    }
}

template <typename Value, typename Visitor, typename... Args>
    requires std::same_as<std::remove_cvref_t<Value>, vm_value_t>
UTILS_FORCE_INLINE auto accept(Value&& value, Visitor&& visit, Args&&... args) {
    return accept(value.type, [&](auto tag, auto&&... forwardedArgs) -> decltype(auto) {
        return visit(tag, std::forward<Value>(value), std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
    }, std::forward<Args>(args)...);
}

template <typename Value, typename Visitor, typename... Args>
    requires std::same_as<std::remove_cvref_t<Value>, vm_value_t>
UTILS_FORCE_INLINE auto acceptValue(Value&& value, Visitor&& visit, Args&&... args) {
    // clang-format off
    return accept(value.type, visitor{
        [&](Tag<VM_VALUE_TYPE_UNKNOWN>, auto&, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(std::monostate{}, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_BOOL>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.b != 0, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_INT>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.i32, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_FLOAT>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.f32, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_STRING>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.str, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_FUTURE>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.fut, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_MONO>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.mon, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_ARRAY>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.arr, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        },
        [&](Tag<VM_VALUE_TYPE_MAP>, auto& val, auto&&... forwardedArgs) -> decltype(auto) {
            return visit(val.map, std::forward<decltype(forwardedArgs)>(forwardedArgs)...);
        }
    }, std::forward<Value>(value), std::forward<Args>(args)...);
    // clang-format on
}

template <typename Value, typename Visitor>
    requires std::same_as<std::remove_cvref_t<Value>, vm_value_t>
UTILS_FORCE_INLINE auto acceptValue(Value&& lhs, Value&& rhs, Visitor&& visit) {
    assert(lhs.type == rhs.type && "Mismatched value types in acceptValue");
    return accept(
        lhs.type,
        visitor{
            [&](Tag<VM_VALUE_TYPE_UNKNOWN>, auto&, auto&) -> decltype(auto) { return visit(std::monostate{}, std::monostate{}); },
            [&](Tag<VM_VALUE_TYPE_BOOL>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.b != 0, rhs.b != 0); },
            [&](Tag<VM_VALUE_TYPE_INT>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.i32, rhs.i32); },
            [&](Tag<VM_VALUE_TYPE_FLOAT>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.f32, rhs.f32); },
            [&](Tag<VM_VALUE_TYPE_STRING>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.str, rhs.str); },
            [&](Tag<VM_VALUE_TYPE_FUTURE>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.fut, rhs.fut); },
            [&](Tag<VM_VALUE_TYPE_MONO>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.mon, rhs.mon); },
            [&](Tag<VM_VALUE_TYPE_ARRAY>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.arr, rhs.arr); },
            [&](Tag<VM_VALUE_TYPE_MAP>, auto& lhs, auto& rhs) -> decltype(auto) { return visit(lhs.map, rhs.map); }},
        std::forward<Value>(lhs),
        std::forward<Value>(rhs));
}

[[nodiscard]] UTILS_FORCE_INLINE std::string_view primitiveName(vm_value_type_t baseType) noexcept {
    using namespace std::string_view_literals;
    // clang-format off
    return accept(baseType, visitor{
        [](Tag<VM_VALUE_TYPE_BOOL>)   { return "bool"sv; },
        [](Tag<VM_VALUE_TYPE_INT>)    { return "int"sv; },
        [](Tag<VM_VALUE_TYPE_FLOAT>)  { return "float"sv; },
        [](Tag<VM_VALUE_TYPE_STRING>) { return "string"sv; },
        [](auto) { assert(!"unreachable"); return ""sv; }
    });
    // clang-format on
}

inline constexpr vm_uint32_t CanonicalQNaNBits = 0x7FC00000u;
inline constexpr vm_uint32_t NegZeroBits = 0x80000000u;

[[nodiscard]] UTILS_FORCE_INLINE vm_uint32_t canonicalizeFloatBits(vm_float32_t value) noexcept {
    const auto bits = std::bit_cast<vm_uint32_t>(value);
    const auto exp = (bits >> 23) & 0xFFu;
    const auto frac = bits & 0x007FFFFFu;
    if (exp == 0xFFu && frac != 0u) {
        return CanonicalQNaNBits;
    }
    if (bits == NegZeroBits) {
        return 0u;
    }
    return bits;
}

[[nodiscard]] inline vm_float32_t canonicalizeFloat(vm_float32_t value) noexcept {
    return std::bit_cast<vm_float32_t>(canonicalizeFloatBits(value));
}

UTILS_FORCE_INLINE bool operator==(const vm_value_t& lhs, const vm_value_t& rhs) noexcept {
    // clang-format off
    return lhs.type == rhs.type ? acceptValue(lhs, rhs, visitor{
        [](auto a, auto b) { return a == b; },
        [](vm_float32_t a, vm_float32_t b) {
            const auto aBits = canonicalizeFloatBits(a);
            const auto bBits = canonicalizeFloatBits(b);
            return (aBits == CanonicalQNaNBits && bBits == CanonicalQNaNBits) || (a == b);
        }
    }) : false;
    // clang-format on
}

namespace std {

template <IsHandle H>
struct hash<H> {
    [[nodiscard]] UTILS_FORCE_INLINE constexpr size_t operator()(H handle) const noexcept {
        return std::hash<decltype(handle.handle)>{}(handle.handle);
    }
};

template <>
struct hash<vm_value_t> {
    [[nodiscard]] UTILS_FORCE_INLINE size_t operator()(const vm_value_t& value) const noexcept {
        // clang-format off
        return acceptValue(value, visitor{ 
            [](auto value) { return std::hash<decltype(value)>{}(value); },
            [](vm_float32_t value) { return std::hash<vm_uint32_t>{}(canonicalizeFloatBits(value)); },
            [](std::monostate) { return size_t{0}; }
        });
        // clang-format on
    }
};

} // namespace std

namespace utils {

inline constexpr vm_uint32_t PrimitiveCount = VM_VALUE_TYPE_FUTURE;
inline constexpr vm_uint32_t ExportTypeBits = 4;
inline constexpr vm_uint32_t ExportTypeBaseMask = (1u << ExportTypeBits) - 1;
inline constexpr vm_uint32_t ExportTypeStructure = VM_VALUE_TYPE_COUNT_ENUMS;

inline constexpr std::string_view BuiltinCollectionContains = "__builtin_collection_contains";
inline constexpr std::string_view BuiltinCollectionRemove = "__builtin_collection_remove";
inline constexpr std::string_view BuiltinCollectionLength = "__builtin_collection_length";
inline constexpr std::string_view BuiltinCollectionCopy = "__builtin_collection_copy";
inline constexpr std::string_view BuiltinCollectionClear = "__builtin_collection_clear";
inline constexpr std::string_view BuiltinCollectionGet = "__builtin_collection_get";
inline constexpr std::string_view BuiltinCollectionSet = "__builtin_collection_set";
inline constexpr std::string_view BuiltinArraySort = "__builtin_array_sort";
inline constexpr std::string_view BuiltinArrayReverse = "__builtin_array_reverse";
inline constexpr std::string_view BuiltinArrayLowerbound = "__builtin_array_lowerbound";
inline constexpr std::string_view BuiltinArrayUpperbound = "__builtin_array_upperbound";
inline constexpr std::string_view BuiltinMapKeys = "__builtin_map_keys";
inline constexpr std::string_view BuiltinMapValues = "__builtin_map_values";
inline constexpr std::string_view BuiltinNewArray = "__builtin_new_array";
inline constexpr std::string_view BuiltinNewMap = "__builtin_new_map";

[[nodiscard]] constexpr bool isPrimitive(vm_value_type_t type) noexcept {
    return type > VM_VALUE_TYPE_UNKNOWN && type < PrimitiveCount;
}

[[nodiscard]] constexpr bool isCollection(vm_value_type_t type) noexcept {
    return type >= utils::PrimitiveCount && type < VM_VALUE_TYPE_COUNT_ENUMS;
}

[[nodiscard]] constexpr vm_uint32_t exportTypeBase(vm_uint32_t type) noexcept {
    return type & ExportTypeBaseMask;
}

[[nodiscard]] constexpr vm_uint32_t exportTypeDataOffset(vm_uint32_t type) noexcept {
    return type >> ExportTypeBits;
}

[[nodiscard]] constexpr vm_uint32_t encodeExportStructureType(vm_uint32_t dataOffset) noexcept {
    return (dataOffset << ExportTypeBits) | ExportTypeStructure;
}

[[nodiscard]] constexpr vm_uint32_t encodeExportFutureType(vm_uint32_t dataOffset) noexcept {
    return (dataOffset << ExportTypeBits) | VM_VALUE_TYPE_FUTURE;
}

[[nodiscard]] constexpr vm_uint32_t encodeExportMonoType(vm_uint32_t dataOffset) noexcept {
    return (dataOffset << ExportTypeBits) | VM_VALUE_TYPE_MONO;
}

[[nodiscard]] constexpr vm_uint32_t encodeExportArrayType(vm_uint32_t dataOffset) noexcept {
    return (dataOffset << ExportTypeBits) | VM_VALUE_TYPE_ARRAY;
}

[[nodiscard]] constexpr vm_uint32_t encodeExportMapType(vm_uint32_t dataOffset) noexcept {
    return (dataOffset << ExportTypeBits) | VM_VALUE_TYPE_MAP;
}

[[nodiscard]] UTILS_FORCE_INLINE std::filesystem::path utf8ToPath(std::string_view path) {
#if defined(_WIN32)
    if (path.empty()) {
        return {};
    }
    const int wideLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()), nullptr, 0);
    if (wideLen <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(wideLen), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()), wide.data(), wideLen);
    return std::filesystem::path(std::move(wide));
#else
    const auto* u8Data = reinterpret_cast<const char8_t*>(path.data());
    return std::filesystem::path(std::u8string_view(u8Data, path.size()));
#endif
}

[[nodiscard]] UTILS_FORCE_INLINE std::string pathToUtf8(const std::filesystem::path& path) {
    if (path.empty()) {
        return {};
    }
#if defined(_WIN32)
    const std::wstring& wide = path.native();
    const int utf8Len =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 0) {
        return {};
    }
    std::string utf8(static_cast<size_t>(utf8Len), '\0');
    const int written = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), static_cast<int>(wide.size()), utf8.data(), utf8Len, nullptr, nullptr);
    if (written <= 0) {
        return {};
    }
    return utf8;
#else
    const auto u8 = path.u8string();
    return std::string(u8.begin(), u8.end());
#endif
}

[[nodiscard]] UTILS_FORCE_INLINE bool isModuleNameChar(unsigned char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || (ch == '_');
}

[[nodiscard]] UTILS_FORCE_INLINE bool isValidModuleName(std::string_view name) noexcept {
    if (name.empty()) {
        return false;
    }
    for (unsigned char ch : name) {
        if (!isModuleNameChar(ch)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] UTILS_FORCE_INLINE std::string getModuleName(const std::filesystem::path& filename) {
    if (filename.empty()) {
        return {};
    }
    const std::string stemUtf8 = pathToUtf8(filename.stem());
    if (stemUtf8.empty()) {
        return {};
    }
    std::string out;
    out.reserve(stemUtf8.size());
    bool prevUnderscore = true;
    for (unsigned char ch : stemUtf8) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<unsigned char>(ch - 'A' + 'a');
        }
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            out.push_back(static_cast<char>(ch));
            prevUnderscore = false;
        } else if (!prevUnderscore) {
            out.push_back('_');
            prevUnderscore = true;
        }
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    return out;
}

[[nodiscard]] UTILS_FORCE_INLINE std::filesystem::path matchFile(const std::filesystem::path& file) {
    using namespace std::literals;
    const auto isRegularFile = [](const std::filesystem::path& path) {
        std::error_code error{};
        return std::filesystem::is_regular_file(path, error);
    };
    const auto isDirectory = [](const std::filesystem::path& path) {
        std::error_code error{};
        return std::filesystem::is_directory(path, error);
    };
    auto fullpath = file;
    fullpath.make_preferred();
    if (isRegularFile(fullpath)) {
        return fullpath;
    }
    auto actualDir = fullpath.parent_path();
    if (isDirectory(actualDir)) {
        const auto expectedModule = utils::getModuleName(fullpath);
        std::error_code error{};
        for (const auto& entry : std::filesystem::directory_iterator(actualDir, error)) {
            if (isRegularFile(entry)) {
                auto actualModule = utils::getModuleName(entry.path());
                if (actualModule == expectedModule) {
                    auto actualPath = entry.path();
                    auto actualExt = entry.path().extension().string();
                    std::string_view extView = actualExt;
                    for (const auto ext : {extView, ""sv, "adb"sv, "advb"sv, "adt"sv, "advt"sv, "adv"sv}) {
                        actualPath.replace_extension(ext);
                        if (isRegularFile(actualPath)) {
                            return actualPath;
                        }
                    }
                }
            }
        }
    }
    return {};
}

[[nodiscard]] UTILS_FORCE_INLINE std::filesystem::path
findFile(const std::filesystem::path& file, const std::span<const std::filesystem::path> dirs) {
    if (file.empty()) {
        return {};
    }
    if (file.is_absolute()) {
        return matchFile(file);
    }
    for (const auto& dir : dirs) {
        if (auto result = matchFile(dir / file); !result.empty()) {
            return result;
        }
    }
    return {};
}

template <typename AliasedType, typename Type>
[[nodiscard]] UTILS_FORCE_INLINE AliasedType aliasCast(Type ptr) noexcept {
    static_assert(std::is_pointer_v<AliasedType>, "AliasedType must be a pointer");
    static_assert(std::is_pointer_v<Type>, "Type must be a pointer");
    AliasedType result;
    memcpy(&result, &ptr, sizeof(AliasedType));
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE uint16_t swapBytes(uint16_t val) {
    if (std::endian::native == std::endian::little) {
        return val;
    }
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap16(val);
#else
    return (val << 8) | (val >> 8);
#endif
}

[[nodiscard]] UTILS_FORCE_INLINE uint32_t swapBytes(uint32_t val) {
    if (std::endian::native == std::endian::little) {
        return val;
    }
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap32(val);
#else
    val = ((val << 8) & 0xFF00FF00) | ((val >> 8) & 0x00FF00FF);
    val = (val << 16) | (val >> 16);
    return val;
#endif
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_header_t swapBytes(const vm_script_header_t& header) noexcept {
    if (std::endian::native == std::endian::little) {
        return header;
    }
    auto result = header;
    result.version = swapBytes(result.version);
    result.checksum = swapBytes(result.checksum);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_table_t swapBytes(const vm_script_table_t& table) noexcept {
    if (std::endian::native == std::endian::little) {
        return table;
    }
    auto result = table;
    result.export_offset = swapBytes(result.export_offset);
    result.export_size = swapBytes(result.export_size);
    result.data_offset = swapBytes(result.data_offset);
    result.data_size = swapBytes(result.data_size);
    result.text_offset = swapBytes(result.text_offset);
    result.text_size = swapBytes(result.text_size);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_t swapBytes(const vm_script_export_t& exportTable) noexcept {
    if (std::endian::native == std::endian::little) {
        return exportTable;
    }
    auto result = exportTable;
    result.module_name = swapBytes(result.module_name);
    result.root_frame_slots = swapBytes(result.root_frame_slots);
    result.struct_count = swapBytes(result.struct_count);
    result.struct_size = swapBytes(result.struct_size);
    result.var_count = swapBytes(result.var_count);
    result.var_size = swapBytes(result.var_size);
    result.func_count = swapBytes(result.func_count);
    result.func_size = swapBytes(result.func_size);
    result.native_count = swapBytes(result.native_count);
    result.native_size = swapBytes(result.native_size);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_struct_t swapBytes(const vm_script_export_struct_t& exportStruct) noexcept {
    if (std::endian::native == std::endian::little) {
        return exportStruct;
    }
    auto result = exportStruct;
    result.name = swapBytes(result.name);
    result.field_count = swapBytes(result.field_count);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_var_t swapBytes(const vm_script_export_var_t& exportVar) noexcept {
    if (std::endian::native == std::endian::little) {
        return exportVar;
    }
    auto result = exportVar;
    result.name = swapBytes(result.name);
    result.type = swapBytes(result.type);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_field_t swapBytes(const vm_script_export_field_t& field) noexcept {
    if (std::endian::native == std::endian::little) {
        return field;
    }
    auto result = field;
    result.name = swapBytes(result.name);
    result.type = swapBytes(result.type);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_param_t swapBytes(const vm_script_export_param_t& param) noexcept {
    if (std::endian::native == std::endian::little) {
        return param;
    }
    auto result = param;
    result.name = swapBytes(result.name);
    result.type = swapBytes(result.type);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_func_t swapBytes(const vm_script_export_func_t& exportFunc) noexcept {
    if (std::endian::native == std::endian::little) {
        return exportFunc;
    }
    auto result = exportFunc;
    result.name = swapBytes(result.name);
    result.text_offset = swapBytes(result.text_offset);
    result.return_type = swapBytes(result.return_type);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_script_export_native_t swapBytes(const vm_script_export_native_t& exportNative) noexcept {
    if (std::endian::native == std::endian::little) {
        return exportNative;
    }
    auto result = exportNative;
    result.name = swapBytes(result.name);
    result.return_type = swapBytes(result.return_type);
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_uint16_t readUint16(std::span<const uint8_t> code, vm_uint32_t& offset) noexcept {
    if (offset + 2 <= code.size()) {
        const vm_uint16_t b0 = static_cast<vm_uint16_t>(code[offset + 0]) << 0;
        const vm_uint16_t b1 = static_cast<vm_uint16_t>(code[offset + 1]) << 8;
        const vm_uint16_t val = b0 | b1;
        offset += 2;
        return swapBytes(val);
    }
    return 0;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_uint32_t readUint32(std::span<const uint8_t> code, vm_uint32_t& offset) noexcept {
    if (offset + 4 <= code.size()) {
        const vm_uint32_t b0 = static_cast<vm_uint32_t>(code[offset + 0]) << 0;
        const vm_uint32_t b1 = static_cast<vm_uint32_t>(code[offset + 1]) << 8;
        const vm_uint32_t b2 = static_cast<vm_uint32_t>(code[offset + 2]) << 16;
        const vm_uint32_t b3 = static_cast<vm_uint32_t>(code[offset + 3]) << 24;
        const vm_uint32_t val = b0 | b1 | b2 | b3;
        offset += 4;
        return swapBytes(val);
    }
    return 0;
}

[[nodiscard]] UTILS_FORCE_INLINE vm_sint32_t readInt32(std::span<const uint8_t> code, vm_uint32_t& offset) noexcept {
    return static_cast<vm_sint32_t>(readUint32(code, offset));
}

[[nodiscard]] UTILS_FORCE_INLINE vm_float32_t readFloat(std::span<const uint8_t> code, vm_uint32_t& offset) noexcept {
    static_assert(sizeof(vm_float32_t) == sizeof(vm_sint32_t));
    auto bits = readInt32(code, offset);
    vm_float32_t val;
    std::memcpy(&val, &bits, sizeof(vm_float32_t));
    return val;
}

[[nodiscard]] UTILS_FORCE_INLINE std::string_view readString(vm_uint32_t offset, std::span<const uint8_t> data) noexcept {
    const auto strLen = readUint16(data, offset);
    if (offset + strLen <= data.size()) {
        return std::string_view((const char*)data.data() + offset, strLen);
    }
    return {};
}

[[nodiscard]] UTILS_FORCE_INLINE std::string_view
readString(std::span<const uint8_t> code, vm_uint32_t& offset, std::span<const uint8_t> data) noexcept {
    auto dataOffset = readUint32(code, offset);
    return readString(dataOffset, data);
}

struct SectionData {
    std::span<const uint8_t> data;
};

struct SectionText {
    std::span<const uint8_t> text;
};

struct NativeParam {
    vm_script_export_param_t param;
};

namespace internal {

template <typename T>
struct Result {
    static T get(std::span<const vm_uint8_t> bytecode, size_t offset, size_t /* size */) {
        return swapBytes(*aliasCast<const T*>(bytecode.data() + offset));
    }
};

template <>
struct Result<SectionData> {
    static SectionData get(std::span<const vm_uint8_t> bytecode, size_t offset, size_t size) {
        return SectionData{.data = {bytecode.data() + offset, size}};
    }
};

template <>
struct Result<SectionText> {
    static SectionText get(std::span<const vm_uint8_t> bytecode, size_t offset, size_t size) {
        return SectionText{.text = {bytecode.data() + offset, size}};
    }
};

template <>
struct Result<NativeParam> {
    static NativeParam get(std::span<const vm_uint8_t> bytecode, size_t offset, size_t size) {
        return {swapBytes(*aliasCast<const vm_script_export_param_t*>(bytecode.data() + offset))};
    }
};

template <typename>
struct Offset {};

template <>
struct Offset<vm_script_header_t> {
    [[nodiscard]] static constexpr std::pair<size_t, size_t>
    offset(std::span<const vm_uint8_t> /* bytecode */, size_t i, size_t j) noexcept {
        assert(i == 0u);
        assert(j == 0u);
        return {0, sizeof(vm_script_header_t)};
    }
};

template <>
struct Offset<vm_script_table_t> {
    [[nodiscard]] static constexpr std::pair<size_t, size_t>
    offset(std::span<const vm_uint8_t> /* bytecode */, size_t i, size_t j) noexcept {
        assert(i == 0u);
        assert(j == 0u);
        return {sizeof(vm_script_header_t), sizeof(vm_script_table_t)};
    }
};

template <>
struct Offset<SectionData> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<SectionText> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_var_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_struct_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_field_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_param_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_func_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<vm_script_export_native_t> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

template <>
struct Offset<NativeParam> {
    [[nodiscard]] static std::pair<size_t, size_t> offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept;
};

} // namespace internal

template <typename Section>
[[nodiscard]] UTILS_FORCE_INLINE Section read(std::span<const vm_uint8_t> bytecode, size_t i = 0, size_t j = 0) noexcept {
    const auto [offset, size] = internal::Offset<Section>::offset(bytecode, i, j);
    return internal::Result<Section>::get(bytecode, offset, size);
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<SectionData>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    assert(i == 0u);
    assert(j == 0u);
    const auto result = read<vm_script_table_t>(bytecode);
    return {result.data_offset, result.data_size};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<SectionText>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    assert(i == 0u);
    assert(j == 0u);
    const auto result = read<vm_script_table_t>(bytecode);
    return {result.text_offset, result.text_size};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    assert(i == 0u);
    assert(j == 0u);
    const auto result = read<vm_script_table_t>(bytecode);
    return {result.export_offset, result.export_size};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_var_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto [offset, _] = internal::Offset<vm_script_export_t>::offset(bytecode, 0, 0);
    const auto exports = read<vm_script_export_t>(bytecode);
    return {offset + sizeof(vm_script_export_t) + exports.struct_size + sizeof(vm_script_export_var_t) * i, sizeof(vm_script_export_var_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_struct_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    assert(j == 0u);
    const auto [exportOffset, _] = Offset<vm_script_export_t>::offset(bytecode, 0, 0);
    size_t structOffset = exportOffset + sizeof(vm_script_export_t);
    for (size_t index = 0; index < i; ++index) {
        const auto structure = Result<vm_script_export_struct_t>::get(bytecode, structOffset, sizeof(vm_script_export_struct_t));
        structOffset += sizeof(vm_script_export_struct_t) + static_cast<size_t>(structure.field_count) * sizeof(vm_script_export_field_t);
    }
    return {structOffset, sizeof(vm_script_export_struct_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_field_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto [structOffset, _] = Offset<vm_script_export_struct_t>::offset(bytecode, i, 0);
    const auto structure = Result<vm_script_export_struct_t>::get(bytecode, structOffset, sizeof(vm_script_export_struct_t));
    assert(j < structure.field_count);
    return {structOffset + sizeof(vm_script_export_struct_t) + sizeof(vm_script_export_field_t) * j, sizeof(vm_script_export_field_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_param_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto [offset, _] = Offset<vm_script_export_func_t>::offset(bytecode, i, 0);
    return {offset + sizeof(vm_script_export_func_t) + sizeof(vm_script_export_param_t) * j, sizeof(vm_script_export_param_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_func_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto exports = read<vm_script_export_t>(bytecode);
    const auto [exportOffset, _] = Offset<vm_script_export_t>::offset(bytecode, 0, 0);
    size_t funcOffset = exportOffset + sizeof(vm_script_export_t) + exports.struct_size + exports.var_size;
    for (size_t f = 0; f < i; ++f) {
        const auto params = Result<vm_script_export_func_t>::get(bytecode, funcOffset, sizeof(vm_script_export_func_t)).param_count;
        funcOffset += sizeof(vm_script_export_func_t) + params * sizeof(vm_script_export_param_t);
    }
    return {funcOffset, sizeof(vm_script_export_func_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<vm_script_export_native_t>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto [offset, _] = Offset<vm_script_export_t>::offset(bytecode, 0, 0);
    const auto exports = read<vm_script_export_t>(bytecode);
    auto nativeOffset = offset + sizeof(vm_script_export_t) + exports.struct_size + exports.var_size + exports.func_size;
    for (size_t n = 0; n < i; ++n) {
        const auto params = Result<vm_script_export_native_t>::get(bytecode, nativeOffset, sizeof(vm_script_export_native_t)).param_count;
        nativeOffset += sizeof(vm_script_export_native_t) + params * sizeof(vm_script_export_param_t);
    }
    return {nativeOffset, sizeof(vm_script_export_native_t)};
}

UTILS_FORCE_INLINE std::pair<size_t, size_t>
internal::Offset<NativeParam>::offset(std::span<const vm_uint8_t> bytecode, size_t i, size_t j) noexcept {
    const auto [offset, _] = Offset<vm_script_export_native_t>::offset(bytecode, i, 0);
    return {offset + sizeof(vm_script_export_native_t) + sizeof(vm_script_export_param_t) * j, sizeof(vm_script_export_param_t)};
}

[[nodiscard]] inline std::string escape(std::string_view input) {
    std::string result;
    result.reserve(input.size() * 2);
    for (char ch : input) {
        switch (ch) {
        case '\\':
            result += "\\\\";
            break;
        case '"':
            result += "\\\"";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\n':
            result += "\\n";
            break;
        case '\t':
            result += "\\t";
            break;
        default:
            result += ch;
            break;
        }
    }
    return result;
}

[[nodiscard]] inline std::optional<std::string> unescape(std::string_view input) {
    std::string result;
    result.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        char ch = input[i];
        if (ch == '\\') {
            if (i + 1 >= input.size()) {
                return std::nullopt;
            }
            char nextCh = input[++i];
            switch (nextCh) {
            case '\\':
                result += '\\';
                break;
            case '"':
                result += '"';
                break;
            case 'r':
                result += '\r';
                break;
            case 'n':
                result += '\n';
                break;
            case 't':
                result += '\t';
                break;
            default:
                return std::nullopt;
            }
        } else {
            result += ch;
        }
    }
    return result;
}

[[nodiscard]] UTILS_FORCE_INLINE uint32_t adler32(std::ranges::viewable_range auto&& view) noexcept {
    uint32_t a = 1, b = 0;
    for (const uint8_t byte : view) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

#if defined(__EMSCRIPTEN__)

namespace embind {

[[nodiscard]] UTILS_FORCE_INLINE bool isFunction(const emscripten::val& value) noexcept {
    using namespace emscripten;
    return val::global("Function")["prototype"].call<bool>("isPrototypeOf", value);
}

[[noreturn]] UTILS_FORCE_INLINE void throwError(const char* err, const char* message) {
    using namespace emscripten;
    val::global(err).new_(val::u8string(message)).throw_();
}

[[noreturn]] UTILS_FORCE_INLINE void throwReadOnly() {
    throwError("TypeError", "Property is read-only");
}

[[nodiscard]] UTILS_FORCE_INLINE std::vector<vm_uint8_t> readByteBuffer(const emscripten::val& input) {
    using namespace emscripten;
    if (input.isNull() || input.isUndefined()) {
        throwError("TypeError", "Input cannot be null or undefined");
    }
    val bytes = val::undefined();
    if (input.isString()) {
        val encoder = val::global("TextEncoder").new_();
        bytes = encoder.call<val>("encode", input);
    } else if (input.instanceof(val::global("ArrayBuffer"))) {
        bytes = val::global("Uint8Array").new_(input);
    } else if (!input["buffer"].isUndefined() && input["byteLength"].isNumber()) {
        bytes = val::global("Uint8Array").new_(input["buffer"], input["byteOffset"], input["byteLength"]);
    } else {
        throwError("TypeError", "Expected String, ArrayBuffer, or TypedArray");
    }
    double rawLength = bytes["length"].as<double>();
    if (!std::isfinite(rawLength) || rawLength < 0) {
        throwError("TypeError", "Invalid byte buffer length");
    }
    const auto length = static_cast<size_t>(rawLength);
    if (length == 0) {
        return std::vector<vm_uint8_t>();
    }
    return emscripten::vecFromJSArray<vm_uint8_t>(bytes);
}

} // namespace embind

#endif

} // namespace utils

#include "aligned-allocator.hpp"
#include "flat-map.hpp"
#include "object.hpp"
#include "pool.hpp"
#include "string-pool.hpp"
#include "translator.hpp"
#include "unicode.hpp"

#endif // UTILS_UTILS_HPP
