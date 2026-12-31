#ifndef UTILS_STRING_POOL_HPP
#define UTILS_STRING_POOL_HPP

#include "utils.hpp"

namespace utils {

class StringPool final {
public:
    struct Info {
        bool isAscii;
        uint32_t codePoints;
        uint32_t hash;
    };
    
    explicit StringPool(size_t slotCapacity = 1024, size_t bufferCapacity = 65536, size_t hashTableCapacity = 4096);
    ~StringPool();

    [[nodiscard]] std::string_view operator[](vm_string_h str) const noexcept;
    [[nodiscard]] std::string_view get(vm_string_h str) const noexcept;
    [[nodiscard]] std::optional<vm_string_h> find(std::string_view str) const noexcept;
    [[nodiscard]] std::pair<std::optional<vm_string_h>, uint32_t> findAndHash(std::string_view str) const noexcept;
    [[nodiscard]] Info info(vm_string_h str) const noexcept;
    vm_string_h insert(std::string_view str);

    [[nodiscard]] std::size_t memoryUsed() const noexcept;
    [[nodiscard]] std::size_t memoryReserved() const noexcept;

private:
    struct Impl;
    std::shared_ptr<Impl> _impl;
};

} // namespace utils

#endif // UTILS_STRING_POOL_HPP
