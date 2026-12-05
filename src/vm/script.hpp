#ifndef VM_SCRIPT_HPP
#define VM_SCRIPT_HPP

#include "vm.hpp"

namespace vm {

constexpr size_t StackSize = 256;
constexpr size_t MaxFrames = 32;

struct CallFrame {
    vm_uint32_t returnInstructionPos;
    vm_script_h prevScript;
    vm_uint32_t argCount;
    vm_uint32_t baseStackPos;
    vm_uint32_t staticFrameIndex;
    vm_uint8_t lexicalDepth;
    vm_uint8_t returnCount;
};

struct ScriptThread {
    using Handle = vm_thread_h;

    vm_thread_state_t state;
    vm_script_h script;
    vm_uint32_t instructionPos;
    vm_uint32_t waitTicks;
    Handle waitThread;
    vm_uint32_t stackPos;
    vm_uint32_t frameCount;
    vm_native_h currentNative;
    vm_uint16_t currentNativeParamCount;
    vm_uint16_t currentNativeReturnCount;
    vm_value_t stack[StackSize];
    CallFrame frames[MaxFrames];
};

using ScriptThreadPool = utils::Pool<ScriptThread, utils::IncreaseIndex>;

} // namespace vm

#endif // VM_SCRIPT_HPP
