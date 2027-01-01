#ifndef VM_TYPE_CONVERSION_HPP
#define VM_TYPE_CONVERSION_HPP

#include "cache.hpp"

namespace vm {

template <typename From, typename To>
struct Cast {};

template <>
struct Cast<bool, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(vm_sint32_t{value.b ? 1 : 0});
    }
};

template <>
struct Cast<bool, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(value.b ? 1.0f : 0.0f);
    }
};

template <>
struct Cast<bool, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        return valueFrom(value.b ? cache.strTrue() : cache.strFalse());
    }
};

template <>
struct Cast<vm_sint32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(value.i32 != 0);
    }
};

template <>
struct Cast<vm_sint32_t, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(static_cast<vm_float32_t>(value.i32));
    }
};

template <>
struct Cast<vm_sint32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        if (auto interned = cache.strInt(value.i32); interned != Undefined) {
            return valueFrom(interned);
        }
        return valueFrom(cache.pool.insert(std::to_string(value.i32))); // TODO: use newString
    }
};

template <>
struct Cast<vm_float32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(value.f32 != 0.0f);
    }
};

template <>
struct Cast<vm_float32_t, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(static_cast<vm_sint32_t>(value.f32));
    }
};

template <>
struct Cast<vm_float32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& /* failed */) noexcept {
        if (std::isnan(value.f32)) {
            return valueFrom(cache.strNan());
        }
        if (std::isinf(value.f32)) {
            return valueFrom(value.f32 < 0.0f ? cache.strNegInf() : cache.strInf());
        }
        auto str = fmt::format("{:g}", value.f32);
        if (str.find_first_of(".eE") == std::string::npos) {
            using namespace std::literals;
            str += ".0"s;
        }
        return valueFrom(cache.pool.insert(str)); // TODO: use newString
    }
};

template <>
struct Cast<vm_string_h, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& /* cache */, bool& /* failed */) noexcept {
        return valueFrom(value.str != Undefined);
    }
};

template <>
struct Cast<vm_string_h, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& failed) noexcept {
        // TODO: use collection manager
        // if (const auto result = parseString<vm_sint32_t>(value.str, cache.pool)) {
        //     return valueFrom(vm_sint32_t{result.value()});
        // }
        failed = true;
        return valueFrom(vm_sint32_t{0});
    }
};

template <>
struct Cast<vm_string_h, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, Cache& cache, bool& failed) noexcept {
        if (value.str == cache.strInf()) {
            return valueFrom(std::numeric_limits<float>::infinity());
        }
        if (value.str == cache.strNegInf()) {
            return valueFrom(-std::numeric_limits<float>::infinity());
        }
        if (value.str == cache.strNan()) {
            return valueFrom(std::numeric_limits<float>::quiet_NaN());
        }
        // TODO: use newString
        // auto view = cache.pool[value.str];
        // if (!view.empty()) {
        //     const char first = view.front();
        //     const char second = view.size() > 1 ? view[1] : '\0';
        //     const bool isNumberStart = (first >= '0' && first <= '9') || (first == '-' && second >= '0' && second <= '9');
        //     if (!isNumberStart) {
        //         failed = true;
        //         return valueFrom(0.0f);
        //     }
        // }
        // if (const auto result = parseString<vm_float32_t>(value.str, cache.pool)) {
        //     return valueFrom(result.value());
        // }
        // failed = true;
        return valueFrom(0.0f);
    }
};

} // namespace vm

#endif // VM_TYPE_CONVERSION_HPP
