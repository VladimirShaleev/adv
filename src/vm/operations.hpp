#ifndef VM_OPERATIONS_HPP
#define VM_OPERATIONS_HPP

#include "collection-manager.hpp"

namespace vm {

template <typename T>
concept Numeric = std::signed_integral<T> || std::floating_point<T>;

template <typename T>
concept Trivial = std::integral<T> || std::floating_point<T>;

// clang-format off

struct BitwiseNot {
    static constexpr bool isUnary = true;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, visitor {
            [](auto) { return vm_value_t{}; },
            [](vm_sint32_t a) { return valueFrom(~a); }
        });
    }
};

struct LogicalNot {
    static constexpr bool isUnary = true;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, visitor {
            [](auto) { return vm_value_t{}; },
            [](bool a) { return valueFrom(!a); }
        });
    }
};

struct NumericNegation {
    static constexpr bool isUnary = true;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, visitor {
            [](auto) { return vm_value_t{}; },
            [](Numeric auto a) { return valueFrom(-a); }
        });
    }
};

struct And {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) { return valueFrom(a & b); }
        });
    }
};

struct Or {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) { return valueFrom(a | b); }
        });
    }
};

struct Xor {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) { return valueFrom(a ^ b); }
        });
    }
};

struct ShiftLeft {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) {
                const auto shift = static_cast<uint32_t>(b) & 31U;
                return valueFrom(static_cast<vm_sint32_t>(static_cast<uint32_t>(a) << shift));
            }
        });
    }
};

struct LogicShiftRight {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) {
                const auto shift = static_cast<vm_uint32_t>(b) & 31U;
                return valueFrom(static_cast<vm_sint32_t>(static_cast<uint32_t>(a) >> shift));
            }
        });
    }
};

struct ArithmeticShiftRight {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) {
                const auto shift = static_cast<vm_uint32_t>(b) & 31U;
                return valueFrom(a >> shift);
            }
        });
    }
};

struct Add {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& collections) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Numeric auto a, Numeric auto b) { return valueFrom(a + b); },
            [&](vm_string_h a, vm_string_h b) {            
                const auto [strA, infoA] = collections.getStringWithInfo(a);
                const auto [strB, infoB] = collections.getStringWithInfo(b);
                const auto len = strA.length() + strB.length();
                const auto isAscii = infoA.isAscii && infoB.isAscii;
                const auto codePoints = infoA.codePoints + infoB.codePoints;
                if (len < 128) {
                    char buffer[128];
                    std::memcpy(buffer, strA.data(), strA.length());
                    std::memcpy(buffer + strA.length(), strB.data(), strB.length());
                    std::string_view str{buffer, len};
                    return valueFrom(collections.newString(str, isAscii, codePoints));
                } else {
                    std::string str;
                    str.reserve(len);
                    str += strA;
                    str += strB;
                    return valueFrom(collections.newString(str, isAscii, codePoints));
                }
            }
        });
    }
};

struct Sub {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Numeric auto a, Numeric auto b) { return valueFrom(a - b); }
        });
    }
};

struct Mul {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Numeric auto a, Numeric auto b) { return valueFrom(a * b); }
        });
    }
};

struct Div {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Numeric auto a, Numeric auto b) { return valueFrom(a / b); }
        });
    }
};

struct Mod {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](vm_sint32_t a, vm_sint32_t b) { return valueFrom(a % b); }
        });
    }
};

struct Equal {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return {}; // valueFrom(a == b); TODO
    }
};

struct NotEqual {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& /* collections */) noexcept {
        return {}; // valueFrom(a != b); TODO
    }
};

struct Less {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& collections) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Trivial auto a, Trivial auto b) { return valueFrom(a < b); },
            [&](vm_string_h a, vm_string_h b) { return valueFrom(a == b ? false : collections.getString(a) < collections.getString(b)); }
        });
    }
};

struct LessEqual {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& collections) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Trivial auto a, Trivial auto b) { return valueFrom(a <= b); },
            [&](vm_string_h a, vm_string_h b) { return valueFrom(a == b ? true : collections.getString(a) <= collections.getString(b)); }
        });
    }
};

struct Great {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& collections) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Trivial auto a, Trivial auto b) { return valueFrom(a > b); },
            [&](vm_string_h a, vm_string_h b) { return valueFrom(a == b ? false : collections.getString(a) > collections.getString(b)); }
        });
    }
};

struct GreatEqual {
    static constexpr bool isUnary = false;
    [[nodiscard]] static vm_value_t op(const vm_value_t& a, const vm_value_t& b, CollectionManager& collections) noexcept {
        return acceptValue(a, b, visitor {
            [](auto, auto) { return vm_value_t{}; },
            [](Trivial auto a, Trivial auto b) { return valueFrom(a >= b); },
            [&](vm_string_h a, vm_string_h b) { return valueFrom(a == b ? true : collections.getString(a) >= collections.getString(b)); }
        });
    }
};

// clang-format on

} // namespace vm

#endif // VM_OPERATIONS_HPP
