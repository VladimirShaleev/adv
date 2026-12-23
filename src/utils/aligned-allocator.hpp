#ifndef UTILS_ALIGNED_ALLOCATOR_HPP
#define UTILS_ALIGNED_ALLOCATOR_HPP

#include "utils.hpp"

namespace utils {

template <typename T, size_t Alignment = 16>
struct AlignedAllocator {
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;

    static_assert(Alignment >= alignof(T), "Alignment must be >= alignof(T)");
    static_assert((Alignment & (Alignment - 1)) == 0, "Alignment must be a power of two");

    template <typename U>
    struct rebind {
        using other = AlignedAllocator<U, Alignment>;
    };

    AlignedAllocator() noexcept = default;

    template <typename U>
    AlignedAllocator(const AlignedAllocator<U, Alignment>&) noexcept {
    }

    template <typename U>
    friend bool operator==(const AlignedAllocator&, const AlignedAllocator<U, Alignment>&) noexcept {
        return true;
    }

    [[nodiscard]] T* allocate(size_t n) {
        if (n > std::numeric_limits<size_t>::max() / sizeof(T)) {
            throw std::bad_array_new_length{};
        }
        return static_cast<T*>(::operator new(align(n), std::align_val_t{Alignment}));
    }

    void deallocate(T* p, size_t n) noexcept {
        if (p) {
            ::operator delete(p, align(n), std::align_val_t{Alignment});
        }
    }

private:
    [[nodiscard]] static constexpr size_t align(size_t n) noexcept {
        const auto rawBytes = n * sizeof(T);
        return (rawBytes + Alignment - 1) & ~(Alignment - 1);
    }
};

} // namespace utils

#endif // UTILS_ALIGNED_ALLOCATOR_HPP
