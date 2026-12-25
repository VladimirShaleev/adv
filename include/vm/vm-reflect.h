/**
 * @file      vm-reflect.h
 * @brief     Reflection utilities for the virtual machine.
 * @details   Defines C reflection metadata structures used to describe VM
 *            primitive values, flattened structures, handle-backed containers
 *            (futures, mono values, arrays, and maps), and registered native
 *            function signatures and slot layouts.
 * @author    Vladimir Shaleev <vladimirshaleev@gmail.com>
 * @ingroup   vm_files
 * @copyright MIT License
 */
#ifndef VM_REFLECT_H
#define VM_REFLECT_H

#include "vm-value.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Forward declaration of a reflect struct.
 * @details The struct definition follows below; pointers to this type are used
 *          to link types into reflection.
 * @ingroup vm_types
 */
typedef struct vm_reflect_struct_t vm_reflect_struct_t;

/**
 * @brief   Forward declaration of a reflected collection.
 * @details The struct definition follows below; pointers to this type describe
 *          reflected arrays and maps.
 * @ingroup vm_types
 */
typedef struct vm_reflect_collection_t vm_reflect_collection_t;

/**
 * @brief   Forward declaration of a reflected type.
 * @details The struct definition follows below; pointers to this type are used
 *          to describe primitive values, structures, and collections.
 * @ingroup vm_types
 */
typedef struct vm_reflect_type_t vm_reflect_type_t;

/**
 * @brief   Reflected collection category identifiers.
 * @details Identifies which collection or handle-backed container layout a
 *          ::vm_reflect_collection_t describes in reflection metadata.
 * @ingroup vm_enums
 */
typedef enum
{
    VM_REFLECT_COLLECTION_KIND_FUTURE      = 0, /**< Future handle container. */
    VM_REFLECT_COLLECTION_KIND_MONO        = 1, /**< Heap-allocated 0- or 1-element value container. */
    VM_REFLECT_COLLECTION_KIND_ARRAY       = 2, /**< Contiguous array collection. */
    VM_REFLECT_COLLECTION_KIND_MAP         = 3, /**< Key-value map collection. */
    VM_REFLECT_COLLECTION_KIND_COUNT_ENUMS = 4, /**< Number of entries in the enumeration. */
    VM_REFLECT_COLLECTION_KIND_MAX_ENUM    = 0x7FFFFFFF /**< Max value of enum (not used). */
} vm_reflect_collection_kind_t;

/**
 * @brief   Description of a reflected array or map.
 * @details @p value_type describes the array element type or map value type.
 *          The map key type is stored in the containing ::vm_reflect_type_t.
 * @ingroup vm_structs
 */
struct vm_reflect_collection_t
{
    const vm_reflect_type_t*     value_type; /**< Array element type, map value type, or future result type. */
    vm_reflect_collection_kind_t kind; /**< Collection type (future, mono, array, map). */
};

/**
 * @brief   Reference to a primitive value type, reflected structure, or collection.
 * @details If @p structure is non-NULL, it identifies a structure. If
 *          @p collection is non-NULL, it identifies an array or map. For maps,
 *          @p primitive_type identifies the primitive key type. Otherwise,
 *          @p primitive_type identifies the primitive value type.
 * @ingroup vm_structs
 */
struct vm_reflect_type_t
{
    vm_value_type_t                primitive_type; /**< Primitive type or map key type. */
    const vm_reflect_struct_t*     structure; /**< Reflected structure, or NULL when not a structure. */
    const vm_reflect_collection_t* collection; /**< Reflected collection, or NULL when not a collection. */
};

/**
 * @brief   Field information for a reflected structure.
 * @details Describes the name and type of one structure field. The slot range
 *          is relative to the start of the containing structure.
 * @ingroup vm_structs
 */
typedef struct
{
    vm_utf8_t         name; /**< UTF-8 field name. */
    vm_reflect_type_t type; /**< Type of the field value. */
    vm_uint16_t       slot_index; /**< First slot occupied by the field in its containing structure. */
    vm_uint16_t       slot_count; /**< Number of slots occupied by the field. */
} vm_reflect_field_t;

/**
 * @brief   Reflection information for a structure.
 * @details The array referenced by @p fields contains @p field_count entries.
 *          Structure values are flattened in field order; nested structures
 *          contribute all of their leaf-field slots. @p slot_count is the
 *          total number of VM slots occupied by the flattened structure.
 * @ingroup vm_structs
 */
struct vm_reflect_struct_t
{
    vm_utf8_t                 name; /**< UTF-8 structure name. */
    const vm_reflect_field_t* fields;  /**< Structure field information. */
    vm_uint16_t               field_count; /**< Number of fields. */
    vm_uint16_t               slot_count; /**< Total number of VM slots occupied by the structure. */
};

/**
 * @brief   Parameter information for a registered native function.
 * @details Describes the name and type of one native function parameter. The
 *          slot range is relative to the beginning of the native call's
 *          argument slots.
 * @ingroup vm_structs
 */
typedef struct
{
    vm_utf8_t         name; /**< UTF-8 parameter name. */
    vm_reflect_type_t type; /**< Type of the parameter value. */
    vm_uint16_t       slot_index; /**< First VM argument slot occupied by the parameter. */
    vm_uint16_t       slot_count; /**< Number of VM argument slots occupied by the parameter. */
} vm_reflect_param_t;

/**
 * @brief   Reflection information for a registered native function.
 * @details Describes the function name and parameters. @p return_type points
 *          to the single return type when the function returns a value, or is
 *          NULL for a function with no return value. The return value occupies
 *          @p return_slot_count VM slots; zero means there is no return value.
 * @ingroup vm_structs
 */
typedef struct
{
    vm_utf8_t                 name; /**< UTF-8 function name. */
    const vm_reflect_param_t* params; /**< Function parameter information. */
    const vm_reflect_type_t*  return_type; /**< Single return type, or NULL for no return value. */
    vm_uint16_t               param_count; /**< Number of parameters. */
    vm_uint16_t               return_slot_count; /**< Number of VM slots occupied by the return value. */
} vm_reflect_func_t;

#ifdef __cplusplus
}
#endif

#endif /* VM_REFLECT_H */
