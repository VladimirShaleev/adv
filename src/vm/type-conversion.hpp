#ifndef VM_TYPE_CONVERSION_HPP
#define VM_TYPE_CONVERSION_HPP

#include "cache.hpp"

namespace vm {

template <typename From, typename To>
struct Cast {};

template <>
struct Cast<bool, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromInt32(value.b ? 1 : 0);
    }
};

template <>
struct Cast<bool, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromFloat(value.b ? 1.0f : 0.0f);
    }
};

template <>
struct Cast<bool, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        return valueFromString(value.b ? cache.strTrue : cache.strFalse);
    }
};

template <>
struct Cast<vm_sint32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromBool(value.i32 != 0);
    }
};

template <>
struct Cast<vm_sint32_t, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromFloat(value.i32);
    }
};

template <>
struct Cast<vm_sint32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        if (value.i32 < cache.strInts.size()) {
            return valueFromString(cache.strInts[value.i32]);
        } else {
            return valueFromString(cache.pool.insert(std::to_string(value.i32)));
        }
    }
};

template <>
struct Cast<vm_float32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromBool(value.f32 != 0.0f);
    }
};

template <>
struct Cast<vm_float32_t, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromInt32(static_cast<vm_sint32_t>(value.f32));
    }
};

template <>
struct Cast<vm_float32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        if (std::isnan(value.f32)) {
            return valueFromString(cache.strNan);
        }
        if (std::isinf(value.f32)) {
            return valueFromString(value.f32 < 0.0f ? cache.strNegInf : cache.strInf);
        }
        auto str = fmt::format("{:g}", value.f32);
        if (str.find_first_of(".eE") == std::string::npos) {
            using namespace std::literals;
            str += ".0"s;
        }
        return valueFromString(cache.pool.insert(str));
    }
};

template <>
struct Cast<vm_string_h, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFromBool(value.str.handle != 0);
    }
};

template <>
struct Cast<vm_string_h, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& failed) noexcept {
        if (const auto result = parseString<vm_sint32_t>(value.str, cache.pool)) {
            return valueFromInt32(result.value());
        }
        failed = true;
        return valueFromInt32(0);
    }
};

template <>
struct Cast<vm_string_h, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& failed) noexcept {
        if (value.str == cache.strInf) {
            return valueFromFloat(std::numeric_limits<float>::infinity());
        }
        if (value.str == cache.strNegInf) {
            return valueFromFloat(-std::numeric_limits<float>::infinity());
        }
        if (value.str == cache.strNan) {
            return valueFromFloat(std::numeric_limits<float>::quiet_NaN());
        }
        auto view = cache.pool[value.str];
        if (!view.empty()) {
            const char first = view.front();
            const char second = view.size() > 1 ? view[1] : '\0';
            const bool isNumberStart = (first >= '0' && first <= '9') || (first == '-' && second >= '0' && second <= '9');
            if (!isNumberStart) {
                failed = true;
                return valueFromFloat(0.0f);
            }
        }
        if (const auto result = parseString<vm_float32_t>(value.str, cache.pool)) {
            return valueFromFloat(result.value());
        }
        failed = true;
        return valueFromFloat(0.0f);
    }
};

} // namespace vm

#endif // VM_TYPE_CONVERSION_HPP
