#ifndef VM_FUTURE_MANAGER_HPP
#define VM_FUTURE_MANAGER_HPP

#include "vm.hpp"

namespace vm {

struct Future {
    using Handle = vm_future_h;

    vm_value_t result[128];
};

using FuturePool = utils::Pool<Future, utils::StartWithOneIndex>;

class FutureManager {
public:
    FuturePool& futures() noexcept;
    void setGcIteration(vm_uint8_t gcIteration) noexcept;

private:
    vm_uint8_t _gcIteration{};
    FuturePool _futures;
};

} // namespace vm

#endif // VM_FUTURE_MANAGER_HPP
