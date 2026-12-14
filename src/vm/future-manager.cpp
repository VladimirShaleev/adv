#include "future-manager.hpp"

namespace vm {

FuturePool& FutureManager::futures() noexcept { return _futures; }

void FutureManager::setGcIteration(vm_uint8_t gcIteration) noexcept { _gcIteration = gcIteration; }

} // namespace vm
