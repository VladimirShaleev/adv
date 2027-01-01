/**
 * @file      adv-result.h
 * @brief     Warning/Error codes.
 * @details   Here are the warning and error codes that may occur during compilation.
 * @author    Vladimir Shaleev <vladimirshaleev@gmail.com>
 * @ingroup   adv_files
 * @copyright MIT License
 */
#ifndef ADV_RESULT_H
#define ADV_RESULT_H

#include "adv-ast.h"
#include "adv-symbol.h"
#include "adv-types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Result codes.
 * @details Enumeration of result codes.
 * @ingroup adv_enums
 */
typedef enum
{
    ADV_RESULT_SUCCESS                = 0, /**< Indicates success (this is not an error). */
    ADV_RESULT_COMPILATION_FAILED     = 1, /**< Compilation failed. */
    ADV_RESULT_ERROR_UNKNOWN          = 2, /**< Unknown error. */
    ADV_RESULT_ERROR_OUT_OF_MEMORY    = 3, /**< Out of memory. */
    ADV_RESULT_ERROR_INVALID_ARG      = 4, /**< Invalid argument. */
    ADV_RESULT_ERROR_FILE_CREATE      = 5, /**< Failed to create file. */
    ADV_RESULT_ERROR_SOURCE_NOT_FOUND = 6, /**< Source not found. */
    ADV_RESULT_COUNT_ENUMS            = 7, /**< Count of constants in the enumeration. */
    ADV_RESULT_MAX_ENUM               = 0x7FFFFFFF /**< Max value of enum (not used) */
} adv_result_t;

/**
 * @brief   Compilation statuses.
 * @details This enumeration contains warnings and errors that may occur during compilation.
 * @ingroup adv_enums
 */
typedef enum
{
    ADV_STATUS_N1001       = 1001, /**< Symbol name shadowing in an outer scope. */
    ADV_STATUS_N1002       = 1002, /**< Structure has no fields. */
    ADV_STATUS_W2001       = 2001, /**< Value out of range. */
    ADV_STATUS_W2002       = 2002, /**< Implicit conversion in return statement may lose precision */
    ADV_STATUS_W2003       = 2003, /**< Implicit conversion in binary operation may lose precision. */
    ADV_STATUS_W2004       = 2004, /**< Implicit conversion for argument in call may lose precision. */
    ADV_STATUS_W2005       = 2005, /**< Implicit conversion in assignment may lose precision. */
    ADV_STATUS_W2006       = 2006, /**< Implicit conversion in variable initialization may lose precision. */
    ADV_STATUS_W2007       = 2007, /**< Implicit conversion in an array bound operation may lose precision. */
    ADV_STATUS_W2008       = 2008, /**< The compiled module stores a different module name. */
    ADV_STATUS_E3001       = 3001, /**< Syntax error. */
    ADV_STATUS_E3002       = 3002, /**< Unknown error. */
    ADV_STATUS_E3003       = 3003, /**< String closing character not found. */
    ADV_STATUS_E3004       = 3004, /**< Unterminated block comment. */
    ADV_STATUS_E3005       = 3005, /**< Invalid escape character. */
    ADV_STATUS_E3006       = 3006, /**< Failed to infer the argument type. */
    ADV_STATUS_E3007       = 3007, /**< Variable declaration requires a type annotation or an initializer. */
    ADV_STATUS_E3008       = 3008, /**< Symbol is already declared in this scope. */
    ADV_STATUS_E3009       = 3009, /**< Symbol not found. */
    ADV_STATUS_E3010       = 3010, /**< Unknown target type in explicit cast expression. */
    ADV_STATUS_E3011       = 3011, /**< Unknown return type in declaration of function. */
    ADV_STATUS_E3012       = 3012, /**< Cannot explicitly convert expression. */
    ADV_STATUS_E3013       = 3013, /**< Function with no return type cannot return a value. */
    ADV_STATUS_E3014       = 3014, /**< Non-void function must return a value. */
    ADV_STATUS_E3015       = 3015, /**< Cannot convert return expression of type to return type in function. */
    ADV_STATUS_E3016       = 3016, /**< Parameter must have an explicit type annotation. */
    ADV_STATUS_E3017       = 3017, /**< Unknown type specified for parameter. */
    ADV_STATUS_E3018       = 3018, /**< Variable or symbol is used before its type is resolved. */
    ADV_STATUS_E3019       = 3019, /**< Invalid operands to binary expression, incompatible types. */
    ADV_STATUS_E3020       = 3020, /**< Call to undeclared function. */
    ADV_STATUS_E3021       = 3021, /**< Symbol is not a function and cannot be called. */
    ADV_STATUS_E3022       = 3022, /**< The function does not accept the number of arguments passed to it. */
    ADV_STATUS_E3023       = 3023, /**< Cannot convert argument to parameter type in call. */
    ADV_STATUS_E3024       = 3024, /**< Cannot assign value to target of type. */
    ADV_STATUS_E3025       = 3025, /**< Variable declaration must have either an explicit type annotation or an initializer. */
    ADV_STATUS_E3026       = 3026, /**< Unknown type in declaration of variable. */
    ADV_STATUS_E3027       = 3027, /**< Cannot initialize variable with expression. */
    ADV_STATUS_E3028       = 3028, /**< Logical NOT requires 'bool' operand. */
    ADV_STATUS_E3029       = 3029, /**< Bitwise NOT ('~') requires 'int' operand. */
    ADV_STATUS_E3030       = 3030, /**< Unary minus requires numeric operand ('int' or 'float'). */
    ADV_STATUS_E3031       = 3031, /**< Logical operations require 'bool'. */
    ADV_STATUS_E3032       = 3032, /**< Bitwise ops require 'int'. */
    ADV_STATUS_E3033       = 3033, /**< Unsupported array/map comparison. */
    ADV_STATUS_E3034       = 3034, /**< Condition must be a boolean expression. */
    ADV_STATUS_E3035       = 3035, /**< Return statement is not allowed outside of a function body. */
    ADV_STATUS_E3036       = 3036, /**< Condition in 'while' statement must evaluate to 'bool'. */
    ADV_STATUS_E3037       = 3037, /**< Cannot resolve import file. */
    ADV_STATUS_E3038       = 3038, /**< Could not read imported file. */
    ADV_STATUS_E3039       = 3039, /**< Import path cannot be empty. */
    ADV_STATUS_E3040       = 3040, /**< The 'wait' statement requires a numeric argument ('int'). */
    ADV_STATUS_E3041       = 3041, /**< Missing argument for 'wait' statement. */
    ADV_STATUS_E3042       = 3042, /**< Translate Advt (text assembler) failed. */
    ADV_STATUS_E3043       = 3043, /**< The checksum did not match. */
    ADV_STATUS_E3044       = 3044, /**< Unsupported version. */
    ADV_STATUS_E3045       = 3045, /**< Unknown return type in declaration of native function. */
    ADV_STATUS_E3046       = 3046, /**< Structure contains a recursive field layout. */
    ADV_STATUS_E3047       = 3047, /**< Symbol requires too many stack slots. */
    ADV_STATUS_E3048       = 3048, /**< Unknown type in structure field declaration. */
    ADV_STATUS_E3049       = 3049, /**< Type does not contain the requested field. */
    ADV_STATUS_E3050       = 3050, /**< Collection get/set requires an array or map value. */
    ADV_STATUS_E3051       = 3051, /**< Array index must be an integer. */
    ADV_STATUS_E3052       = 3052, /**< Map key must have a primitive type. */
    ADV_STATUS_E3053       = 3053, /**< Map key type does not match the map declaration. */
    ADV_STATUS_E3054       = 3054, /**< Collection length requires an array or map value. */
    ADV_STATUS_E3055       = 3055, /**< Collection contains requires an array or map value. */
    ADV_STATUS_E3056       = 3056, /**< Array contains item type does not match the element type. */
    ADV_STATUS_E3057       = 3057, /**< Collection remove requires an array or map value. */
    ADV_STATUS_E3058       = 3058, /**< Collection copy requires an array or map value. */
    ADV_STATUS_E3059       = 3059, /**< Collection clear requires an array or map value. */
    ADV_STATUS_E3060       = 3060, /**< Map keys/values requires a map value. */
    ADV_STATUS_E3061       = 3061, /**< Array operator requires an array value. */
    ADV_STATUS_E3062       = 3062, /**< Array bound value cannot be converted to the element type. */
    ADV_STATUS_E3063       = 3063, /**< Variable initializer does not produce a value. */
    ADV_STATUS_E3064       = 3064, /**< Unsupported structure comparison. */
    ADV_STATUS_E3065       = 3065, /**< Array ordering requires orderable element types. */
    ADV_STATUS_E3066       = 3066, /**< The unary operation is supported only for primitive types. */
    ADV_STATUS_E3067       = 3067, /**< The await operator requires a future value. */
    ADV_STATUS_E3068       = 3068, /**< Native functions cannot be started as coroutines. */
    ADV_STATUS_COUNT_ENUMS = 78, /**< Count of constants in the enumeration. */
    ADV_STATUS_MAX_ENUM    = 0x7FFFFFFF /**< Max value of enum (not used) */
} adv_status_t;

/**
 * @brief   Compilation message.
 * @details Detailed description of warning or compilation error.
 * @ingroup adv_structs
 */
typedef struct
{
    adv_status_t status; /**< Compilation status. */
    adv_bool_t   is_error; /**< The message indicates an error. */
    adv_utf8_t   message; /**< Detailed text description. */
    adv_utf8_t   filename; /**< File in which warning or error was detected. */
    adv_uint32_t line; /**< The line number where the warning or error was detected. */
    adv_uint32_t column; /**< The column in which the warning or error was detected. */
} adv_message_t;

/**
 * @brief     Converts error code to descriptive string.
 * @details   Provides a text description for the result code.
 * @param[in] result Result code.
 * @return    Corresponding text description of the result code.
 * @ingroup   adv_functions
 */
ADV_API adv_utf8_t
adv_result_to_string(adv_result_t result);

/**
 * @name Functions of Compilation Result.
 * @brief Functions for opaque type ::adv_compilation_result_t.
 * @{
 */

/**
 * @brief     Increments reference count.
 * @details   Manages compilation result instance lifetime.
 * @param[in] compilation_result Target compilation result instance.
 * @return    Reference to same compilation result.
 * @sa        ::adv_compilation_result_destroy
 * @ingroup   adv_functions
 */
ADV_API adv_compilation_result_t
adv_compilation_result_reference(adv_compilation_result_t compilation_result);

/**
 * @brief     Releases compilation result instance.
 * @details   Destroys when reference count reaches zero.
 * @param[in] compilation_result Compilation result to destroy.
 * @sa        ::adv_compilation_result_reference
 * @ingroup   adv_functions
 */
ADV_API void
adv_compilation_result_destroy(adv_compilation_result_t compilation_result);

/**
 * @brief     Checking if there were notes.
 * @details   Check if there were any notes during compilation.
 * @param[in] compilation_result Target compilation result instance.
 * @return    *TRUE*, if there are notes.
 * @ingroup   adv_functions
 */
ADV_API adv_bool_t
adv_compilation_result_has_notes(adv_compilation_result_t compilation_result);

/**
 * @brief     Checking if there were warnings.
 * @details   Check if there were any warnings during compilation.
 * @param[in] compilation_result Target compilation result instance.
 * @return    *TRUE*, if there are warnings.
 * @ingroup   adv_functions
 */
ADV_API adv_bool_t
adv_compilation_result_has_warnings(adv_compilation_result_t compilation_result);

/**
 * @brief     Checking if there were errors.
 * @details   Check if there were any errors during compilation.
 * @param[in] compilation_result Target compilation result instance.
 * @return    *TRUE*, if there are errors.
 * @ingroup   adv_functions
 */
ADV_API adv_bool_t
adv_compilation_result_has_errors(adv_compilation_result_t compilation_result);

/**
 * @brief         Returns messages with warnings and errors.
 * @details       Returns messages with warnings and errors that occurred during compilation.
 * @param[in]     compilation_result Target compilation result instance.
 * @param[in,out] message_count Number of messages.
 * @param[out]    messages Message array.
 * @ingroup       adv_functions
 */
ADV_API void
adv_compilation_result_get_messages(adv_compilation_result_t compilation_result,
                                    adv_uint32_t* message_count,
                                    adv_message_t* messages);

/**
 * @brief     Get the root node of the syntax tree.
 * @details   Returns the root node resulting from compile the source code via ::adv_compiler_compile.
 * @param[in] compilation_result Target compilation result instance.
 * @return    Root node of the syntactic tree.
 * @ingroup   adv_functions
 */
ADV_API const adv_node_t*
adv_compilation_result_get_root_node(adv_compilation_result_t compilation_result);

/**
 * @brief     Get the global scope of the compilation result.
 * @details   Returns a handle to the top-level global lexical scope of the compiled script.
 * @param[in] compilation_result Target compilation result instance.
 * @return    Handle to the global lexical scope (`adv_scope_h`).
 * @ingroup   adv_functions
 */
ADV_API adv_scope_h
adv_compilation_result_get_global_scope(adv_compilation_result_t compilation_result);

/**
 * @brief     Look up a symbol by name within a specific scope.
 * @details   Searches for a symbol with the given name starting from the specified lexical scope.
 * @param[in] compilation_result Target compilation result instance.
 * @param[in] scope Lexical scope handle to start the lookup from.
 * @param[in] name UTF-8 encoded string name of the symbol to find.
 * @return    Handle to the found symbol, or an invalid handle if not found.
 * @ingroup   adv_functions
 */
ADV_API adv_symbol_h
adv_compilation_result_lookup_symbol(adv_compilation_result_t compilation_result,
                                     adv_scope_h scope,
                                     adv_utf8_t name);

/**
 * @brief         Get symbols visible at a specific source code location.
 * @details       Retrieves all symbol handles that are in scope and accessible at the given source code position.
 * @param[in]     compilation_result Target compilation result instance.
 * @param[in]     filename UTF-8 encoded string of the source file name.
 * @param[in]     line Line number in the source file (1-based).
 * @param[in]     column Column number in the source file (1-based).
 * @param[out]    symbols Pointer to the buffer where visible symbol handles will be written.
 * @param[in,out] symbol_count Pointer to the symbol count; specifies buffer capacity on input and receives the actual number of symbols on output.
 * @ingroup       adv_functions
 */
ADV_API void
adv_compilation_result_get_visible_symbols_at(adv_compilation_result_t compilation_result,
                                              adv_utf8_t filename,
                                              adv_uint32_t line,
                                              adv_uint32_t column,
                                              adv_symbol_h* symbols,
                                              adv_uint32_t* symbol_count);

/**
 * @brief     Get scope details by its handle.
 * @details   Resolves a scope handle into a pointer to the constant ::adv_scope_t structure containing child scopes and symbols.
 * @param[in] compilation_result Target compilation result instance.
 * @param[in] scope Scope handle to resolve.
 * @return    Pointer to the constant scope structure, or NULL if the handle is invalid.
 * @ingroup   adv_functions
 */
ADV_API const adv_scope_t*
adv_compilation_result_get_scope(adv_compilation_result_t compilation_result,
                                 adv_scope_h scope);

/**
 * @brief     Get symbol details by its handle.
 * @details   Resolves a symbol handle into a pointer to the constant ::adv_symbol_t structure containing metadata and attributes.
 * @param[in] compilation_result Target compilation result instance.
 * @param[in] symbol Symbol handle to resolve.
 * @return    Pointer to the constant symbol structure, or NULL if the handle is invalid.
 * @ingroup   adv_functions
 */
ADV_API const adv_symbol_t*
adv_compilation_result_get_symbol(adv_compilation_result_t compilation_result,
                                  adv_symbol_h symbol);

/**
 * @brief      Get C string by string id.
 * @details    Returns the C string by ::vm_string_h.
 * @param[in]  compilation_result Target compilation result instance.
 * @param[in]  string String id.
 * @param[out] length Length of the string, may be NULL.
 * @return     C string.
 * @ingroup    adv_functions
 */
ADV_API adv_utf8_t
adv_compilation_result_get_string(adv_compilation_result_t compilation_result,
                                  vm_string_h string,
                                  adv_uint32_t* length);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* ADV_RESULT_H */
