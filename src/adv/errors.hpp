#ifndef ADV_ERRORS_HPP
#define ADV_ERRORS_HPP

#include "compiler.hpp"

namespace adv {

template <adv_status_t Status, typename... Args>
inline std::string err(Args&&... args) {
    std::string str;
    if constexpr (Status == ADV_STATUS_N1001) {
        str = fmt::format("Symbol '{}' name shadowing in an outer scope (defined at {})", args...);
    } else if constexpr (Status == ADV_STATUS_N1002) {
        str = fmt::format("Structure '{}' has no fields", args...);
    } else if constexpr (Status == ADV_STATUS_W2001) {
        str = fmt::format("{} with value {} out of range [{}, {}]", args...);
    } else if constexpr (Status == ADV_STATUS_W2002) {
        str = fmt::format("Implicit conversion from '{}' to '{}' in return statement may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2003) {
        str = fmt::format("Implicit conversion from '{}' to '{}' in binary operation may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2004) {
        str = fmt::format("Implicit conversion from '{}' to '{}' for argument '{}' in call to '{}' may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2005) {
        str = fmt::format("Implicit conversion from '{}' to '{}' in assignment may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2006) {
        str = fmt::format("Implicit conversion from '{}' to '{}' in variable '{}' initialization may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2007) {
        str = fmt::format("Implicit conversion from '{}' to '{}' in array bound operation may lose precision", args...);
    } else if constexpr (Status == ADV_STATUS_W2008) {
        str =
            fmt::format("The compiled module '{}' contains a different module name '{}'; the name from the loader will be used.", args...);
    } else if constexpr (Status == ADV_STATUS_E3001) {
        if constexpr (sizeof...(args) > 0) {
            str = fmt::format("Syntax error '{}'", args...);
        } else {
            str = fmt::format("Syntax error");
        }
    } else if constexpr (Status == ADV_STATUS_E3002) {
        str = fmt::format("Unknown error");
    } else if constexpr (Status == ADV_STATUS_E3003) {
        str = fmt::format("String closing character not found in string: {}", args...);
    } else if constexpr (Status == ADV_STATUS_E3004) {
        str = fmt::format("Unterminated block comment");
    } else if constexpr (Status == ADV_STATUS_E3005) {
        str = fmt::format("Invalid escape character, {}", args...);
    } else if constexpr (Status == ADV_STATUS_E3006) {
        str = fmt::format("Failed to infer the argument '{}' type", args...);
    } else if constexpr (Status == ADV_STATUS_E3007) {
        str = fmt::format("Variable '{}' declaration requires a type annotation or an initializer", args...);
    } else if constexpr (Status == ADV_STATUS_E3008) {
        str = fmt::format("Symbol '{}' is already declared in this scope", args...);
    } else if constexpr (Status == ADV_STATUS_E3009) {
        str = fmt::format("Symbol '{}' not found", args...);
    } else if constexpr (Status == ADV_STATUS_E3010) {
        str = fmt::format("Unknown target type '{}' in explicit cast expression", args...);
    } else if constexpr (Status == ADV_STATUS_E3011) {
        str = fmt::format("Unknown return type '{}' in declaration of function '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3012) {
        str = fmt::format("Unknown target type '{}' in explicit cast expression", args...);
    } else if constexpr (Status == ADV_STATUS_E3013) {
        str = fmt::format("Function '{}' with no return type cannot return a value", args...);
    } else if constexpr (Status == ADV_STATUS_E3014) {
        str = fmt::format("Non-void function '{}' must return a value", args...);
    } else if constexpr (Status == ADV_STATUS_E3015) {
        str = fmt::format("Cannot convert return expression of type '{}' to return type '{}' in function '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3016) {
        str = fmt::format("Parameter '{}' must have an explicit type annotation", args...);
    } else if constexpr (Status == ADV_STATUS_E3017) {
        str = fmt::format("Unknown type '{}' specified for parameter '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3018) {
        str = fmt::format("Variable or symbol '{}' is used before its type is resolved", args...);
    } else if constexpr (Status == ADV_STATUS_E3019) {
        str = fmt::format("Invalid operands to binary expression, incompatible types '{}' and '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3020) {
        str = fmt::format("Call to undeclared function '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3021) {
        str = fmt::format("Symbol '{}' is not a function and cannot be called", args...);
    } else if constexpr (Status == ADV_STATUS_E3022) {
        str = fmt::format("Function '{}' expects {} argument(s), but {} were provided", args...);
    } else if constexpr (Status == ADV_STATUS_E3023) {
        str = fmt::format("Cannot convert argument '{}' from type '{}' to parameter type '{}' in call to '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3024) {
        str = fmt::format("Cannot assign value of type '{}' to target of type '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3025) {
        str = fmt::format("Variable declaration '{}' must have either an explicit type annotation or an initializer", args...);
    } else if constexpr (Status == ADV_STATUS_E3026) {
        str = fmt::format("Unknown type '{}' in declaration of variable '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3027) {
        str = fmt::format("Cannot initialize variable '{}' of type '{}' with expression of type '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3028) {
        str = fmt::format("Logical NOT requires 'bool' operand, but the actual type is '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3029) {
        str = fmt::format("Bitwise NOT ('~') requires 'int' operand, but the actual type is '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3030) {
        str = fmt::format("Unary minus requires numeric operand ('int' or 'float'), but the actual type is '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3031) {
        str = fmt::format("Logical operations require 'bool', but the types '{}' and '{}' are actually used", args...);
    } else if constexpr (Status == ADV_STATUS_E3032) {
        str = fmt::format("Bitwise ops require 'int', but the types '{}' and '{}' are actually used", args...);
    } else if constexpr (Status == ADV_STATUS_E3033) {
        str = fmt::format("Unsupported '{}' and '{}' comparison", args...);
    } else if constexpr (Status == ADV_STATUS_E3034) {
        str = fmt::format("Condition must be a boolean expression, but the actual type is '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3035) {
        str = fmt::format("Return statement is not allowed outside of a function body");
    } else if constexpr (Status == ADV_STATUS_E3036) {
        str = fmt::format("Condition in 'while' statement must evaluate to 'bool', but the actual type is '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3037) {
        str = fmt::format("Cannot resolve import file '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3038) {
        str = fmt::format("Could not read imported file '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3039) {
        str = fmt::format("Import path cannot be empty");
    } else if constexpr (Status == ADV_STATUS_E3040) {
        str = fmt::format("The 'wait' statement requires a numeric argument ('int'), got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3041) {
        str = fmt::format("Missing argument for 'wait' statement");
    } else if constexpr (Status == ADV_STATUS_E3042) {
        if constexpr (sizeof...(args) > 0) {
            str = fmt::format("Translate Advt (text assembler) failed: {}", args...);
        } else {
            str = fmt::format("Translate Advt (text assembler) failed");
        }
    } else if constexpr (Status == ADV_STATUS_E3043) {
        str = fmt::format("The checksum did not match, actual {}, expected {}", args...);
    } else if constexpr (Status == ADV_STATUS_E3044) {
        str = fmt::format("Unsupported version, script version {}, compiler version {}", args...);
    } else if constexpr (Status == ADV_STATUS_E3045) {
        str = fmt::format("Unknown return type '{}' in declaration of native function '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3046) {
        str = fmt::format("Structure '{}' has infinitely recursive layout through field '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3047) {
        str = fmt::format("Symbol '{}' requires more stack slots than supported", args...);
    } else if constexpr (Status == ADV_STATUS_E3048) {
        str = fmt::format("Unknown type '{}' in declaration of structure field '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3049) {
        str = fmt::format("Type '{}' does not have field '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3050) {
        str = fmt::format("Collection get/set requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3051) {
        str = fmt::format("Array index must have type 'int', got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3052) {
        str = fmt::format("Map key must have a primitive type, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3053) {
        str = fmt::format("Map key must have type '{}', got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3054) {
        str = fmt::format("The 'length' operator requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3055) {
        str = fmt::format("The 'contains' operator requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3056) {
        str = fmt::format("Array 'contains' requires an item of type '{}', got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3057) {
        str = fmt::format("The 'remove' operator requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3058) {
        str = fmt::format("The 'copy' operator requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3059) {
        str = fmt::format("The 'clear' operator requires an array or map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3060) {
        str = fmt::format("The '{}' operator requires a map value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3061) {
        str = fmt::format("The '{}' operator requires an array value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3062) {
        str = fmt::format("Cannot convert '{}' value from type '{}' to array element type '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3063) {
        str = fmt::format("Cannot initialize variable '{}' with an expression that has no value", args...);
    } else if constexpr (Status == ADV_STATUS_E3064) {
        str = fmt::format("Cannot compare structures: {}", args...);
    } else if constexpr (Status == ADV_STATUS_E3065) {
        str = fmt::format("The '{}' operator requires orderable array elements, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3066) {
        str = fmt::format("The unary operation is supported only for primitive types, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3067) {
        str = fmt::format("The 'await' operator requires a future value, got '{}'", args...);
    } else if constexpr (Status == ADV_STATUS_E3068) {
        str = fmt::format("Native function '{}' cannot be started as a coroutine", args...);
    } else {
        assert(!"Unknown status code");
    }
    return str;
}

} // namespace adv

#endif // ADV_ERRORS_HPP
