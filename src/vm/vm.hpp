#ifndef VM_VM_HPP
#define VM_VM_HPP

#ifndef VM_STATIC_BUILD
#ifdef _MSC_VER
#define VM_API __declspec(dllexport)
#elif __GNUC__ >= 4
#define VM_API __attribute__((visibility("default")))
#else
#define VM_API
#endif
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <compare>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <regex>
#include <span>
#include <unordered_map>
#include <variant>
#include <vector>

#include "utils/utils.hpp"
#include "vm/vm.h"

namespace vm {

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(bool value) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_BOOL, .b = value};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_sint32_t value) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_INT, .i32 = value};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_float32_t value) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_FLOAT, .f32 = value};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_string_h str) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_STRING, .str = str};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_future_h future) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_FUTURE, .fut = future};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_mono_h mono) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_MONO, .mon = mono};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_array_h array) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_ARRAY, .arr = array};
}

[[nodiscard]] UTILS_FORCE_INLINE static vm_value_t valueFrom(vm_map_h map) noexcept {
    return vm_value_t{.type = VM_VALUE_TYPE_MAP, .map = map};
}

template <typename T>
[[nodiscard]] UTILS_FORCE_INLINE std::optional<T> parseString(vm_string_h str, const utils::StringPool& pool) noexcept {
    T val{};
    auto view = pool[str];
    if constexpr (std::is_floating_point_v<T>) {
        const char first = view.front();
        const char second = view.size() > 1 ? view[1] : '\0';
        const bool startsWithDigitOrDot = (first >= '0' && first <= '9') || first == '.';
        const bool startsWithNegNumber = (first == '-') && ((second >= '0' && second <= '9') || second == '.');
        if (!startsWithDigitOrDot && !startsWithNegNumber) {
            return std::nullopt;
        }
    }
    const auto [ptr, ec] = std::from_chars(view.data(), view.data() + view.length(), val);
    if (ec == std::errc() && ptr == view.data() + view.length()) {
        return val;
    }
    return std::nullopt;
}

[[nodiscard]] vm_value_t* vm_get_native_stack_n(vm_t vm, vm_native_h native, vm_uint16_t offset, vm_uint16_t count) noexcept;

} // namespace vm

namespace utils {
template <>
struct Result<vm_result_t> {
    static constexpr vm_result_t Success = VM_RESULT_SUCCESS;
    static constexpr vm_result_t Error = VM_RESULT_ERROR_UNKNOWN;
    static constexpr vm_result_t OutOfMemory = VM_RESULT_ERROR_OUT_OF_MEMORY;
};
} // namespace utils

#endif // VM_VM_HPP
