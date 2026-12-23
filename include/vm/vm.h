/**
 * @file      vm.h
 * @brief     API for the virtual machine.
 * @details   Declares VM result codes and functions for managing VM instances
 *            and loading and executing scripts.
 * @author    Vladimir Shaleev <vladimirshaleev@gmail.com>
 * @ingroup   vm_files
 * @copyright MIT License
 *
 *     MIT License
 *
 *     Copyright (c) 2026 Vladimir Shaleev
 *
 *     Permission is hereby granted, free of charge, to any person obtaining a copy
 *     of this software and associated documentation files (the "Software"), to deal
 *     in the Software without restriction, including without limitation the rights
 *     to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *     copies of the Software, and to permit persons to whom the Software is
 *     furnished to do so, subject to the following conditions:
 *
 *     The above copyright notice and this permission notice shall be included in all
 *     copies or substantial portions of the Software.
 *
 *     THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *     IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *     FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *     AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *     LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *     OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *     SOFTWARE.
 *
 */
#ifndef VM_H
#define VM_H

#include "vm-opcode.h"
#include "vm-script.h"
#include "vm-value.h"
#include "vm-version.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Result codes.
 * @details Enumeration of result codes.
 * @ingroup vm_enums
 */
typedef enum
{
    VM_RESULT_SUCCESS             = 0, /**< Indicates success (this is not an error). */
    VM_RESULT_ERROR_UNKNOWN       = 1, /**< Unknown error. */
    VM_RESULT_ERROR_OUT_OF_MEMORY = 2, /**< Out of memory. */
    VM_RESULT_ERROR_INVALID_ARG   = 3, /**< Invalid argument. */
    VM_RESULT_COUNT_ENUMS         = 4, /**< Count of constants in the enumeration. */
    VM_RESULT_MAX_ENUM            = 0x7FFFFFFF /**< Max value of enum (not used) */
} vm_result_t;

/**
 * @brief   Thread execution states.
 * @details Enumeration of VM thread states.
 * @ingroup vm_enums
 */
typedef enum
{
    VM_THREAD_STATE_DEAD        = 0, /**< Thread has finished or is inactive. */
    VM_THREAD_STATE_RUNNING     = 1, /**< Thread is ready or currently executing. */
    VM_THREAD_STATE_WAITING     = 2, /**< Thread is suspended waiting on a condition or timer. */
    VM_THREAD_STATE_COUNT_ENUMS = 3, /**< Count of constants in the enumeration. */
    VM_THREAD_STATE_MAX_ENUM    = 0x7FFFFFFF /**< Max value of enum (not used) */
} vm_thread_state_t;

/**
 * @brief   Raw bytecode block.
 * @details Represents a contiguous block of compiled VM bytecode in memory.
 *          The buffer may contain either binary bytecode or a textual assembler
 *          representation accepted by the VM loader.
 * @ingroup vm_structs
 */
typedef struct
{
    const vm_char_t* data; /**< Pointer to the bytecode bytes. */
    vm_uint32_t      size; /**< Size of the bytecode block in bytes. */
} vm_bytecode_t;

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
 * @brief   Description of a reflected array or map.
 * @details @p value_type describes the array element type or map value type.
 *          The map key type is stored in the containing ::vm_reflect_type_t.
 * @ingroup vm_structs
 */
struct vm_reflect_collection_t
{
    const vm_reflect_type_t* value_type; /**< Array element type or map value type. */
    vm_bool_t                is_map; /**< *TRUE* for a map; *FALSE* for an array. */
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

/**
 * @brief   VM statistics.
 * @details Byte counts are approximate. GC heap statistics are measured during
 *          sweep; used bytes describe objects remaining after it. GC phase times
 *          measure execution without lock waits or the gap between phases;
 *          their resolution depends on the system clock.
 *          When a read overlaps publication, GC fields may come from different cycles.
 *          Module, thread, stack, global and reflection statistics reflect the
 *          current VM state.
 * @ingroup vm_structs
 */
typedef struct
{
    vm_bool_t   gc_heap_has_statistics; /**< Nonzero after the first completed GC sweep. */
    vm_uint64_t gc_heap_reserved_bytes; /**< Bytes reserved for heap object storage. */
    vm_uint64_t gc_heap_used_bytes;     /**< Estimated bytes allocated for remaining heap object contents. */
    vm_uint64_t gc_heap_freed_bytes;    /**< Estimated object content bytes freed by the last sweep. */
    vm_uint64_t gc_mark_time_ns;        /**< Mark duration in nanoseconds for the last completed GC cycle. */
    vm_uint64_t gc_sweep_time_ns;       /**< Sweep duration in nanoseconds for the last completed GC cycle. */
    vm_uint64_t module_count;           /**< Number of loaded modules. */
    vm_uint64_t module_bytecode_bytes;  /**< Total bytes of bytecode in loaded modules. */
    vm_uint64_t thread_capacity;        /**< Number of thread slots reserved in the pool. */
    vm_uint64_t thread_live_count;      /**< Number of running or waiting script threads. */
    vm_uint64_t stack_reserved_bytes;   /**< Bytes reserved for stacks in the thread pool. */
    vm_uint64_t stack_used_bytes;       /**< Bytes occupied by live threads' active stack slots. */
    vm_uint64_t globals_bytes;          /**< Bytes occupied by materialized global value slots. */
    vm_uint64_t reflection_bytes;       /**< Estimated native reflection metadata and cache bytes. */
} vm_statistics_t;

/**
 * @brief     Native callback invoked by the VM.
 * @details   Called when a registered native function is executed from script
 *            bytecode. The implementation receives the active VM instance, the
 *            calling thread, the native handle, the number of arguments passed,
 *            and any opaque user data associated with the registration.
 * @param[in] vm Active VM instance.
 * @param[in] thread Calling thread context.
 * @param[in] native Native function registration handle.
 * @param[in] arg_count Number of argument slots supplied by the caller.
 * @param[in] data User data registered with the native function.
 * @ingroup   vm_callbacks
 */
typedef void
(*vm_native_callback_t)(vm_t vm,
                        vm_thread_h thread,
                        vm_native_h native,
                        vm_uint16_t arg_count,
                        vm_data_t data);

/**
 * @brief     Import callback used to resolve module dependencies.
 * @details   Called when the VM needs to load an external module by name.
 *            The callback must return a pointer to a bytecode block. The VM 
 *            copies the bytecode for its own use while importing the module.
 * @note      If ::vm_release_import_callback_t is set, the VM calls it
 *            immediately after copying the bytecode and importing the module.
 * @param[in] vm Active VM instance.
 * @param[in] module Module identifier to import.
 * @param[in] data User data passed to the importer.
 * @return    Pointer to a loaded bytecode block, or `NULL` when import fails.
 * @see       ::vm_release_import_callback_t
 * @ingroup   vm_callbacks
 */
typedef vm_bytecode_t*
(*vm_import_callback_t)(vm_t vm,
                        vm_utf8_t module,
                        vm_data_t data);

/**
 * @brief     Finalizer for imported bytecode.
 * @details   Releases any memory or resources associated with a bytecode block
 *            returned by a custom import callback.
 * @param[in] vm Active VM instance.
 * @param[in] bytecode Bytecode block to release.
 * @param[in] data User data passed to the importer.
 * @ingroup   vm_callbacks
 */
typedef void
(*vm_release_import_callback_t)(vm_t vm,
                                vm_bytecode_t* bytecode,
                                vm_data_t data);

/**
 * @brief     VM logging callback.
 * @details   Called when the VM reports a runtime diagnostic, including
 *            garbage collection failures.
 * @param[in] vm Active VM instance.
 * @param[in] thread Thread that produced the diagnostic, or an invalid
 *            handle for a garbage collection failure.
 * @param[in] instruction_pos Bytecode position of the instruction that
 *            produced the diagnostic, or zero for a garbage collection failure.
 * @param[in] message UTF-8 diagnostic message.
 * @param[in] data User data associated with the logger.
 * @see       ::vm_get_logger
 * @see       ::vm_set_logger
 * @ingroup   vm_callbacks
 */
typedef void
(*vm_logger_callback_t)(vm_t vm,
                        vm_thread_h thread,
                        vm_uint32_t instruction_pos,
                        vm_utf8_t message,
                        vm_data_t data);

/**
 * @brief     Gets the VM library version.
 * @details   Returns the version number of the VM library.
 * @return    VM library version.
 * @ingroup   vm_functions
 */
VM_API vm_uint32_t
vm_version(void);

/**
 * @brief     Converts error code to descriptive string.
 * @details   Provides a text description for the result code.
 * @param[in] result Result code.
 * @return    Corresponding text description of the result code.
 * @ingroup   vm_functions
 */
VM_API vm_utf8_t
vm_result_to_string(vm_result_t result);

/**
 * @name Functions for Virtual Machine.
 * @brief Functions for opaque type ::vm_t.
 * @{
 */

/**
 * @brief      Creates a virtual machine instance.
 * @details    Creates an object for virtual machine.
 * @param[out] vm Receives the newly created instance.
 * @return     ::VM_RESULT_SUCCESS on success, or an error result.
 * @ingroup    vm_functions
 */
VM_API vm_result_t
vm_create(vm_t* vm);

/**
 * @brief     Increments the reference count of a VM instance.
 * @details   Returns the same handle after incrementing its internal reference
 *            count. The instance remains alive until all references are
 *            destroyed.
 * @param[in] vm VM instance to reference.
 * @return    The same VM handle.
 * @sa        ::vm_destroy
 * @ingroup   vm_functions
 */
VM_API vm_t
vm_reference(vm_t vm);

/**
 * @brief     Releases a reference to a VM instance.
 * @details   Destroys the instance when its reference count reaches zero.
 *            A null handle is ignored.
 * @param[in] vm VM instance to release.
 * @sa        ::vm_reference
 * @ingroup   vm_functions
 */
VM_API void
vm_destroy(vm_t vm);

/**
 * @brief     Advances the VM execution loop.
 * @details   Processes pending work for the VM and advances time-based waits
 *            by the specified elapsed time. Garbage collection may run after
 *            the tick, on a worker thread by default. Collection values may
 *            only be used during a native callback; retaining them across
 *            callbacks or ticks is not supported.
 * @param[in] vm VM instance to advance.
 * @param[in] elapsed_ms Elapsed time in milliseconds to apply to VM timers.
 * @return    *FALSE*, if no threads remain running after the call
 * @ingroup   vm_functions
 */
VM_API vm_bool_t
vm_tick(vm_t vm,
        vm_uint32_t elapsed_ms);

/**
 * @brief      Loads a script from a file and starts its execution.
 * @details    The input may contain compiled binary data or supported text
 *             script data.
 * @note       File loading is unavailable in WebAssembly builds. Use
 *             ::vm_load_script_from_memory after loading the bytes in the
 *             host environment.
 * @param[in]  vm VM instance that will execute the script.
 * @param[in]  file UTF-8 path to the script file.
 * @return     Handle of the loaded script, or an invalid handle on failure.
 * @ingroup    vm_functions
 */
VM_API vm_script_h
vm_load_script_from_file(vm_t vm,
                         vm_utf8_t file);

/**
 * @brief      Loads a script from memory and starts its execution.
 * @details    The input may contain compiled binary data or supported text
 *             script data.
 * @param[in]  vm VM instance that will execute the script.
 * @param[in]  code Script data.
 * @param[in]  code_size Size of @p code in bytes.
 * @return     Handle of the loaded script, or an invalid handle on failure.
 * @ingroup    vm_functions
 */
VM_API vm_script_h
vm_load_script_from_memory(vm_t vm,
                           const vm_char_t* code,
                           vm_uint32_t code_size);

/**
 * @brief      Creates and starts a VM thread for a script.
 * @details    The returned thread handle begins execution of the provided
 *             script according to the VM runtime scheduling rules.
 * @param[in]  vm VM instance owning the thread.
 * @param[in]  script Script to execute.
 * @return     Thread handle, or an invalid handle on failure.
 * @ingroup    vm_functions
 */
VM_API vm_thread_h
vm_run_thread(vm_t vm,
              vm_script_h script);

/**
 * @brief     Stops and releases a VM thread.
 * @details   Requests shutdown of a thread and releases any resources associated
 *            with its execution context.
 * @param[in] vm VM instance owning the thread.
 * @param[in] thread Thread to shut down.
 * @ingroup   vm_functions
 */
VM_API void
vm_shutdown_thread(vm_t vm,
                   vm_thread_h thread);

/**
 * @brief      Gets the current execution state of a VM thread.
 * @details    Returns the current lifecycle state for the specified thread
 *             within the given VM instance.
 * @param[in]  vm VM instance owning the thread.
 * @param[in]  thread Thread to query.
 * @return     Current execution state of @p thread.
 * @ingroup    vm_functions
 */
VM_API vm_thread_state_t
vm_get_thread_state(vm_t vm,
                    vm_thread_h thread);

/**
 * @brief      Reads an argument passed to the current native call.
 * @details    Native functions may use this helper to read argument slots
 *             supplied by the VM for the currently executing thread. Structure
 *             arguments occupy consecutive slots in field order; use native
 *             function reflection to map those slots to fields.
 * @param[in]  vm VM instance owning the thread.
 * @param[in]  thread Thread to query.
 * @param[in]  index Argument slot index.
 * @return     Argument slot value at @p index.
 * @sa         ::vm_register_native
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_get_thread_arg(vm_t vm,
                  vm_thread_h thread,
                  vm_uint32_t index);

/**
 * @brief     Stores a result value for the current native call.
 * @details   Writes one result entry at the specified index for the given
 *            thread execution context. This is the standard way for a native
 *            callback to return values back into the VM.
 * @param[in] vm VM instance owning the thread.
 * @param[in] thread Thread to update.
 * @param[in] index Result slot index.
 * @param[in] value Result value to store.
 * @sa        ::vm_register_native
 * @ingroup   vm_functions
 */
VM_API void
vm_set_thread_result(vm_t vm,
                     vm_thread_h thread,
                     vm_uint32_t index,
                     const vm_value_t* value);

/**
 * @brief      Retrieves a string from the VM string pool.
 * @details    Returns a UTF-8 pointer for the given interned string handle.
 * @param[in]  vm VM instance owning the string.
 * @param[in]  string String handle to resolve.
 * @param[out] length Optional length of the returned string in characters.
 * @return     UTF-8 text for the string, or empty string if the handle is invalid.
 * @ingroup    vm_functions
 */
VM_API vm_utf8_t
vm_get_string(vm_t vm,
              vm_string_h string,
              vm_uint32_t* length);

/**
 * @brief      Interns a UTF-8 string in the VM.
 * @details    Stores the supplied string in the VM string table and returns a
 *             stable handle for later use.
 * @param[in]  vm VM instance owning the string table.
 * @param[in]  string UTF-8 text to intern.
 * @return     Interned string handle.
 * @ingroup    vm_functions
 */
VM_API vm_string_h
vm_intern_string(vm_t vm,
                 vm_utf8_t string);

/**
 * @brief      Checks whether a collection contains an item at the given key.
 * @details    For arrays, @p key must be a non-negative integer index and the
 *             item is considered present when its first slot is not
 *             ::VM_VALUE_TYPE_UNKNOWN. For maps, @p key is compared with the
 *             stored map keys.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to query.
 * @param[in]  key Array index or map key.
 * @return     Nonzero if the item is present; zero otherwise.
 * @ingroup    vm_functions
 */
VM_API vm_bool_t
vm_value_collection_contains(vm_t vm,
                             const vm_value_t* collection,
                             const vm_value_t* key);

/**
 * @brief      Removes an item from a collection.
 * @details    For arrays, the item slots are cleared without shifting later
 *             elements, so the array length is unchanged. For maps, the entry
 *             associated with @p key is erased.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to modify.
 * @param[in]  key Array index or map key.
 * @return     Nonzero if an item was removed; zero if no item was removed.
 * @ingroup    vm_functions
 */
VM_API vm_bool_t
vm_value_collection_remove(vm_t vm,
                           const vm_value_t* collection,
                           const vm_value_t* key);

/**
 * @brief      Gets the number of items in a collection.
 * @details    For arrays, returns the number of allocated item positions,
 *             including positions cleared by ::vm_value_collection_remove.
 *             For maps, returns the number of stored entries.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to query.
 * @return     Number of array positions or map entries.
 * @ingroup    vm_functions
 */
VM_API vm_uint32_t
vm_value_collection_length(vm_t vm,
                           const vm_value_t* collection);

/**
 * @brief      Removes all items from a collection.
 * @details    Clears all array positions or removes all map entries.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to clear.
 * @ingroup    vm_functions
 */
VM_API void
vm_value_collection_clear(vm_t vm,
                          const vm_value_t* collection);

/**
 * @brief      Creates a copy of a collection.
 * @details    Copies all entries and item slots into a new array or map.
 *             Collection values stored in the item slots are copied as
 *             handles, so nested collections remain shared with the source.
 * @param[in]  vm VM instance that owns the source and copied collections.
 * @param[in]  collection Array or map value to copy.
 * @return     A value containing the copied collection, or a value of type
 *             ::VM_VALUE_TYPE_UNKNOWN if @p collection is not a valid
 *             collection.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_collection_copy(vm_t vm,
                         const vm_value_t* collection);

/**
 * @brief      Returns a pointer to the contiguous payload of a collection.
 * @details    The returned pointer remains valid only until the collection is
 *             mutated or reclaimed by GC. The base allocation of the payload is
 *             padded/rounded up to a multiple of 16 bytes for alignment and
 *             SIMD safety, whereas @p size_bytes reports the actual payload
 *             size in bytes from the returned pointer and may be smaller than
 *             the allocated span (and not necessarily a multiple of 16).
 *
 *             For arrays, @p key is optional and treated as a byte offset
 *             from the start of the payload (slice from @p key to the end);
 *             if @p key is NULL, the slice starts at byte 0. Out-of-range
 *             offsets return NULL. A non-zero @p key can produce an unaligned
 *             pointer — the caller is responsible for checking alignment and
 *             using unaligned SIMD loads (e.g., LoadU) when necessary.
 *
 *             For maps, @p key is required and selects the entry whose aligned
 *             payload buffer is returned; passing NULL returns NULL.
 * 
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to read from.
 * @param[in]  key Optional starting byte offset for arrays; required key for maps.
 * @param[out] size_bytes Optional output receiving the actual byte length
 *             of the payload from the returned pointer.
 * @return     Pointer to raw payload, or NULL on failure, missing key, or
 *             empty collection.
 * @ingroup    vm_functions
 */
VM_API vm_cdata_t
vm_value_collection_get_data(vm_t vm,
                             const vm_value_t* collection,
                             const vm_value_t* key,
                             vm_uint32_t* size_bytes);

/**
 * @brief      Reads an item from a collection.
 * @details    Copies the item's flattened VM slots into @p item. @p item_slots
 *             is the capacity of that buffer. The operation does not write a
 *             partial item when the buffer is too small. A return value of
 *             zero indicates that no slots were written, for example because
 *             the key was not present or the buffer was too small.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to read from.
 * @param[in]  key Array index or map key.
 * @param[out] item Buffer that receives the flattened item slots. It must
 *             contain at least @p item_slots entries.
 * @param[in]  item_slots Capacity of @p item.
 * @return     Number of item slots written, or zero if no slots were written.
 * @ingroup    vm_functions
 */
VM_API vm_uint16_t
vm_value_collection_get(vm_t vm,
                        const vm_value_t* collection,
                        const vm_value_t* key,
                        vm_value_t* item,
                        vm_uint16_t item_slots);

/**
 * @brief      Writes an item to a collection.
 * @details    Copies @p item_slots flattened VM slots into the position
 *             identified by @p key. @p item_slots must match the collection's
 *             item size. For arrays, a non-negative integer key selects the
 *             array index; map keys must be bool, int, float, or string.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  collection Array or map value to modify.
 * @param[in]  key Array index or map key.
 * @param[in]  item Buffer containing the flattened item slots.
 * @param[in]  item_slots Number of slots in @p item.
 * @return     Number of item slots written, or zero if the item was rejected.
 * @ingroup    vm_functions
 */
VM_API vm_uint16_t
vm_value_collection_set(vm_t vm,
                        const vm_value_t* collection,
                        const vm_value_t* key,
                        const vm_value_t* item,
                        vm_uint16_t item_slots);

/**
 * @brief      Creates an array containing a copy of a selected item range.
 * @details    Copies @p item_count consecutive items beginning at
 *             @p start_item into a newly allocated array. Each item occupies
 *             the same number of VM slots as in the source array. Collection
 *             values stored in the item slots are copied as handles, so
 *             nested collections remain shared with the source.
 * @param[in]  vm VM instance that owns the source and new arrays.
 * @param[in]  array Source array value.
 * @param[in]  start_item Zero-based index of the first item to copy.
 * @param[in]  item_count Number of consecutive items to copy.
 * @return     A value containing the array slice, or a value of type
 *             ::VM_VALUE_TYPE_UNKNOWN if @p array is invalid or the requested
 *             range is outside the array.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_array_slice(vm_t vm,
                     const vm_value_t* array,
                     vm_uint32_t start_item,
                     vm_uint32_t item_count);

/**
 * @brief      Sorts an array in place by its flattened item slots.
 * @details    Items are compared lexicographically. Booleans sort false before
 *             true, integers and floats use numeric order, strings use
 *             lexicographic text order, and unknown slots (such as removed
 *             array items) sort before supported values.
 *             NaNs sort after all non-NaN floats and compare equal to each
 *             other. Array and map slots and unsupported value types are
 *             rejected without modifying the array.
 * @param[in]  vm VM instance that owns the array.
 * @param[in]  array Array value to sort.
 * @return     Nonzero on success, including for an empty array; zero for an
 *             invalid array, unsupported slot type, or allocation failure.
 * @ingroup    vm_functions
 */
VM_API vm_bool_t
vm_value_array_sort(vm_t vm,
                    const vm_value_t* array);

/**
 * @brief      Reverses an array in place.
 * @details    Items are moved as flattened slot groups, preserving the order
 *             of slots within each item. Sparse items and nested collection
 *             handles are reversed along with other items.
 * @param[in]  vm VM instance that owns the array.
 * @param[in]  array Array value to reverse.
 * @return     Nonzero on success, including for an empty array; zero for an
 *             invalid array or malformed item layout.
 * @ingroup    vm_functions
 */
VM_API vm_bool_t
vm_value_array_reverse(vm_t vm,
                       const vm_value_t* array);

/**
 * @brief      Finds the first array item that is not less than @p value.
 * @details    The array must already be sorted using the VM's lexicographic
 *             slot ordering. If no item matches, returns the insertion
 *             position, which is the array length when the value belongs last.
 * @param[in]  vm VM instance that owns the array.
 * @param[in]  array Sorted array value.
 * @param[in]  value Flattened value to find.
 * @param[in]  value_slots Number of slots in @p value; must match the array's
 *             item size.
 * @return     First matching-or-greater index, or the insertion position;
 *             returns -1 for invalid input or unsupported slot types.
 * @ingroup    vm_functions
 */
VM_API vm_sint32_t
vm_value_array_lowerbound(vm_t vm,
                          const vm_value_t* array,
                          const vm_value_t* value,
                          vm_uint16_t value_slots);

/**
 * @brief      Finds the first array item greater than @p value.
 * @details    The array must already be sorted using the VM's lexicographic
 *             slot ordering. If no greater item exists, returns the insertion
 *             position, which is the array length.
 * @param[in]  vm VM instance that owns the array.
 * @param[in]  array Sorted array value.
 * @param[in]  value Flattened value to find.
 * @param[in]  value_slots Number of slots in @p value; must match the array's
 *             item size.
 * @return     First greater index, or the insertion position; returns -1 for
 *             invalid input or unsupported slot types.
 * @ingroup    vm_functions
 */
VM_API vm_sint32_t
vm_value_array_upperbound(vm_t vm,
                          const vm_value_t* array,
                          const vm_value_t* value,
                          vm_uint16_t value_slots);

/**
 * @brief      Copies all keys from a map.
 * @details    The key order is unspecified. If @p key_capacity is smaller
 *             than the number of map entries, no keys are written.
 * @param[in]  vm VM instance that owns the map.
 * @param[in]  map Map value to read from.
 * @param[out] keys Buffer that receives the map keys.
 * @param[in]  key_capacity Number of entries available in @p keys.
 * @return     Number of keys written, or zero if the map is invalid, the
 *             buffer is insufficient, or the map is empty.
 * @ingroup    vm_functions
 */
VM_API vm_uint32_t
vm_value_map_copy_keys(vm_t vm,
                       const vm_value_t* map,
                       vm_value_t* keys,
                       vm_uint32_t key_capacity);

/**
 * @brief      Creates an array containing the keys of a map.
 * @details    Keys occupy one slot each. Their order is unspecified.
 * @param[in]  vm VM instance that owns the map and new array.
 * @param[in]  map Map value to read from.
 * @return     The new array, or ::VM_VALUE_TYPE_UNKNOWN on invalid input or allocation failure.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_map_keys(vm_t vm,
                  const vm_value_t* map);

/**
 * @brief      Creates an array containing the values of a map.
 * @details    Values retain their original slot count. Nested collection handles
 *             are shared with the source. The iteration order is unspecified.
 *             Nonempty maps with zero-slot values are not supported.
 * @param[in]  vm VM instance that owns the map and new array.
 * @param[in]  map Map value to read from.
 * @return     The new array, or ::VM_VALUE_TYPE_UNKNOWN on invalid input,
 *             unsupported zero-slot values, or allocation failure.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_map_values(vm_t vm,
                    const vm_value_t* map);

/**
 * @brief      Creates an array value.
 * @details    Each array item occupies @p item_slots consecutive VM slots.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  item_slots Number of VM slots in each array item.
 * @return     A value containing the new array.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_new_array(vm_t vm,
                   vm_uint16_t item_slots);

/**
 * @brief      Creates a map value.
 * @details    Each map value occupies @p item_slots consecutive VM slots.
 *             Map keys are single VM values.
 * @param[in]  vm VM instance that owns the collection.
 * @param[in]  item_slots Number of VM slots in each map value.
 * @return     A value containing the new map.
 * @ingroup    vm_functions
 */
VM_API vm_value_t
vm_value_new_map(vm_t vm,
                 vm_uint16_t item_slots);

/**
 * @brief      Resolves the callback for a native function.
 * @details    Returns the registered callback and optional user data pointer
 *             associated with the native registration.
 * @param[in]  vm VM instance owning the native.
 * @param[in]  native Native function handle.
 * @param[out] data Optional user data pointer associated with the native.
 * @return     Pointer to the native callback function, or `NULL` if unavailable.
 * @ingroup    vm_functions
 */
VM_API vm_native_callback_t
vm_get_native(vm_t vm,
              vm_native_h native,
              vm_data_t* data);

/**
 * @brief      Registers a native function with the VM.
 * @details    Creates a callable native entry that can be invoked by script
 *             bytecode. Registered callbacks can read arguments with
 *             ::vm_get_thread_arg and write results with
 *             ::vm_set_thread_result.
 * @param[in]  vm VM instance to register the native with.
 * @param[in]  name Symbol name exposed to scripts.
 * @param[in]  func Callback implementation to invoke.
 * @param[in]  data Optional user data passed to the callback.
 * @return     Registered native handle, or an invalid handle on failure.
 * @sa         ::vm_unregister_native
 * @ingroup    vm_functions
 */
VM_API vm_native_h
vm_register_native(vm_t vm,
                   vm_utf8_t name,
                   vm_native_callback_t func,
                   vm_data_t data);

/**
 * @brief     Unregisters a native function.
 * @details   Releases the registration associated with a native handle.
 * @param[in] vm VM instance owning the native registration.
 * @param[in] native Native handle to unregister.
 * @sa        ::vm_register_native
 * @ingroup   vm_functions
 */
VM_API void
vm_unregister_native(vm_t vm,
                     vm_native_h native);

/**
 * @brief     Retrieves reflection information for a native function.
 * @details   Returns the function's name, parameters, return types, and
 *            structure definitions referenced by those types. The VM caches
 *            reflection results, so repeated calls incur no additional
 *            reflection cost.
 * @param[in] vm VM instance owning the native.
 * @param[in] native Native function handle.
 * @return    Reflection information, or `NULL` if the script module has not
 *            been loaded yet. A non-`NULL` result is guaranteed when called
 *            from the native's ::vm_native_callback_t callback.
 * @ingroup   vm_functions
 */
VM_API const vm_reflect_func_t*
vm_reflect_native_func(vm_t vm,
                       vm_native_h native);

/**
 * @brief      Retrieves import directories configured for the VM.
 * @details    Copies the active module search paths into the caller-provided
 *             array. The caller is responsible for providing storage for
 *             @p dir_count entries.
 * @note       If @p dirs is `NULL`, the function does not write directory paths
 *             and instead fills @p dir_count with the number of available
 *             entries required to store the full list.
 * @param[in]  vm VM instance to query.
 * @param[out] dir_count Number of directories returned, or the required count
 *             when @p dirs is `NULL`.
 * @param[out] dirs Array of UTF-8 directory paths, or `NULL` to query the
 *             required buffer size.
 * @ingroup    vm_functions
 */
VM_API void
vm_get_import_dirs(vm_t vm,
                   vm_uint32_t* dir_count,
                   vm_utf8_t* dirs);

/**
 * @brief     Replaces the VM import directory list.
 * @details   Updates the module search paths used when resolving imports.
 * @param[in] vm VM instance to update.
 * @param[in] dir_count Number of entries in @p dirs.
 * @param[in] dirs Array of UTF-8 directory paths.
 * @ingroup   vm_functions
 */
VM_API void
vm_set_import_dirs(vm_t vm,
                   vm_uint32_t dir_count,
                   const vm_utf8_t* dirs);

/**
 * @brief      Resolves the active import callback.
 * @details    Returns the current importer callback function and any associated
 *             user data.
 * @param[in]  vm VM instance to query.
 * @param[out] data Optional user data pointer associated with the importer.
 * @return     Current importer callback, or `NULL` when no importer is set.
 * @ingroup    vm_functions
 */
VM_API vm_import_callback_t
vm_get_importer(vm_t vm,
                vm_data_t* data);

/**
 * @brief     Sets the VM module import callback.
 * @details   Configures the importer used when scripts reference external
 *            modules.
 * @param[in] vm VM instance to update.
 * @param[in] callback Import callback implementation.
 * @param[in] data User data passed to the importer.
 * @ingroup   vm_functions
 */
VM_API void
vm_set_importer(vm_t vm,
                vm_import_callback_t callback,
                vm_data_t data);

/**
 * @brief      Resolves the release callback for imported bytecode.
 * @details    Returns the current callback used to clean up bytecode returned
 *             by the import mechanism.
 * @param[in]  vm VM instance to query.
 * @param[out] data Optional user data pointer associated with the release callback.
 * @return     Current release callback, or `NULL` when no callback is set.
 * @ingroup    vm_functions
 */
VM_API vm_release_import_callback_t
vm_get_release_import(vm_t vm,
                      vm_data_t* data);

/**
 * @brief     Sets the release callback used for imported bytecode.
 * @details   Specifies how imported VM bytecode is destroyed after use.
 * @param[in] vm VM instance to update.
 * @param[in] callback Release callback implementation.
 * @param[in] data User data passed to the release callback.
 * @ingroup   vm_functions
 */
VM_API void
vm_set_release_import(vm_t vm,
                      vm_release_import_callback_t callback,
                      vm_data_t data);

/**
 * @brief      Gets the maximum number of execution iterations per step.
 * @details    Returns the configured iteration budget executed in a single VM step.
 * @param[in]  vm VM instance to query.
 * @return     Maximum number of iterations executed per step.
 * @ingroup    vm_functions
 */
VM_API vm_uint32_t
vm_get_max_iterations_per_step(vm_t vm);

/**
 * @brief     Sets the maximum number of execution iterations per step.
 * @details   Configures the iteration budget executed in a single VM step.
 * @param[in] vm VM instance to update.
 * @param[in] max_iterations Maximum number of iterations per step.
 * @ingroup   vm_functions
 */
VM_API void
vm_set_max_iterations_per_step(vm_t vm,
                               vm_uint32_t max_iterations);

/**
 * @brief Gets the minimum interval between garbage collections, in milliseconds.
 * @details The interval is measured using a monotonic clock from the end of the
 *          previous collection. The default is 1000 ms.
 * @param[in] vm VM instance to query.
 * @return Collection interval in milliseconds.
 * @ingroup vm_functions
 */
VM_API vm_uint32_t
vm_get_gc_interval(vm_t vm);

/**
 * @brief Sets the minimum interval between garbage collections.
 * @details A value of zero starts a new collection after every eligible tick.
 *          A pending sweep is completed before starting the next collection.
 * @param[in] vm VM instance to update.
 * @param[in] interval_ms Interval in milliseconds.
 * @ingroup vm_functions
 */
VM_API void
vm_set_gc_interval(vm_t vm,
                   vm_uint32_t interval_ms);

/**
 * @brief Gets whether garbage collection uses a worker thread.
 * @param[in] vm VM instance to query.
 * @return Nonzero if collection runs on a worker.
 * @ingroup vm_functions
 */
VM_API vm_bool_t
vm_get_gc_multithreaded(vm_t vm);

/**
 * @brief Selects worker-thread or synchronous garbage collection.
 * @details The change takes effect when the next collection starts. Collection
 *          on a worker is enabled by default on native builds.
 * @param[in] vm VM instance to update.
 * @param[in] enabled Nonzero to use a worker thread.
 * @ingroup vm_functions
 */
VM_API void
vm_set_gc_multithreaded(vm_t vm,
                        vm_bool_t enabled);

/**
 * @brief      Gets VM statistics.
 * @details    GC statistics become available after the first sweep. If
 *             either argument is `NULL`, @p statistics is unchanged.
 * @param[in]  vm VM instance to query.
 * @param[out] statistics Receives the statistics snapshot.
 * @ingroup    vm_functions
 */
VM_API void
vm_get_statistics(vm_t vm,
                  vm_statistics_t* statistics);

/**
 * @brief      Retrieves the VM logging callback.
 * @details    Returns the current logger and optionally its associated user
 *             data.
 * @param[in]  vm VM instance to query.
 * @param[out] data Optional pointer that receives the logger's user data.
 * @return     Current logger callback, or `NULL` when no logger is set.
 * @see        ::vm_set_logger
 * @ingroup    vm_functions
 */
VM_API vm_logger_callback_t
vm_get_logger(vm_t vm,
              vm_data_t* data);

/**
 * @brief     Sets the VM logging callback.
 * @details   Configures the callback used to report runtime diagnostics.
 *            Passing `NULL` as @p callback disables logging.
 * @param[in] vm VM instance to update.
 * @param[in] callback Logger callback, or `NULL` to disable logging.
 * @param[in] data User data passed to the callback.
 * @see       ::vm_get_logger
 * @see       ::vm_logger_callback_t
 * @ingroup   vm_functions
 */
VM_API void
vm_set_logger(vm_t vm,
              vm_logger_callback_t callback,
              vm_data_t data);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* VM_H */
