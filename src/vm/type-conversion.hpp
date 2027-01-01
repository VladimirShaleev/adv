#ifndef VM_TYPE_CONVERSION_HPP
#define VM_TYPE_CONVERSION_HPP

#include "cache.hpp"

namespace vm {

template <typename From, typename To>
struct Cast {};

template <>
struct Cast<bool, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(vm_sint32_t{value.b ? 1 : 0});
    }
};

template <>
struct Cast<bool, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(value.b ? 1.0f : 0.0f);
    }
};

template <>
struct Cast<bool, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& collections, bool& /* failed */) noexcept {
        return valueFrom(value.b ? collections.cache().strTrue() : collections.cache().strFalse());
    }
};

template <>
struct Cast<vm_sint32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(value.i32 != 0);
    }
};

template <>
struct Cast<vm_sint32_t, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(static_cast<vm_float32_t>(value.i32));
    }
};

template <>
struct Cast<vm_sint32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& collections, bool& /* failed */) noexcept {
        if (auto interned = collections.cache().strInt(value.i32); interned != Undefined) {
            return valueFrom(interned);
        }
        const auto str = std::to_string(value.i32);
        return collections.newString(str, true, static_cast<vm_uint32_t>(str.length()));
    }
};

template <>
struct Cast<vm_float32_t, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(value.f32 != 0.0f);
    }
};

template <>
struct Cast<vm_float32_t, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(static_cast<vm_sint32_t>(value.f32));
    }
};

template <>
struct Cast<vm_float32_t, vm_string_h> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& collections, bool& /* failed */) noexcept {
        auto& cache = collections.cache();
        if (canonicalizeFloatBits(value.f32) == CanonicalQNaNBits) {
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
        return collections.newString(str, true, static_cast<vm_uint32_t>(str.length()));
    }
};

template <>
struct Cast<vm_string_h, bool> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& /* collections */, bool& /* failed */) noexcept {
        return valueFrom(value.str != Undefined);
    }
};

template <>
struct Cast<vm_string_h, vm_sint32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& collections, bool& failed) noexcept {
        auto str = collections.getString(value.str);
        if (const auto result = parseString<vm_sint32_t>(str)) {
            return valueFrom(vm_sint32_t{result.value()});
        }
        failed = true;
        return valueFrom(vm_sint32_t{0});
    }
};

template <>
struct Cast<vm_string_h, vm_float32_t> {
    [[nodiscard]] static vm_value_t cast(const vm_value_t& value, CollectionManager& collections, bool& failed) noexcept {
        auto& cache = collections.cache();
        if (value.str == cache.strInf()) {
            return valueFrom(std::numeric_limits<vm_float32_t>::infinity());
        }
        if (value.str == cache.strNegInf()) {
            return valueFrom(-std::numeric_limits<vm_float32_t>::infinity());
        }
        if (value.str == cache.strNan()) {
            return valueFrom(std::bit_cast<vm_float32_t>(CanonicalQNaNBits));
        }
        auto view = collections.getString(value.str);
        if (!view.empty()) {
            const char first = view.front();
            const char second = view.size() > 1 ? view[1] : '\0';
            const bool isNumberStart = (first >= '0' && first <= '9') || (first == '-' && second >= '0' && second <= '9');
            if (!isNumberStart) {
                failed = true;
                return valueFrom(0.0f);
            }
        }
        if (const auto result = parseString<vm_float32_t>(view)) {
            return valueFrom(result.value());
        }
        failed = true;
        return valueFrom(0.0f);
    }
};

} // namespace vm

#endif // VM_TYPE_CONVERSION_HPP
