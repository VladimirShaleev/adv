#ifndef UTILS_UNICODE_HPP
#define UTILS_UNICODE_HPP

#include "utils.hpp"

namespace utils {

enum class Utf8Error : uint8_t {
    None = 0,
    Truncated,
    InvalidLead,
    InvalidContinuation,
    Overlong,
    Surrogate,
    OutOfRange,
    LengthOverflow
};

struct Utf8Symbol {
    uint32_t value = 0;
    uint8_t length = 0;
};

struct Utf8StepResult {
    Utf8Symbol symbol{};
    Utf8Error error{Utf8Error::None};
    size_t errorOffset{};
};

struct Utf8Result {
    bool isAscii{true};
    Utf8Error error{};
    size_t errorOffset{};
    size_t codePoints{};
    std::vector<uint32_t> cpToByte;
};

[[nodiscard]] UTILS_FORCE_INLINE bool utf8LeadByte(uint8_t b0, Utf8Symbol& out) noexcept {
    if (b0 < 0b10000000) {
        out = {static_cast<uint32_t>(b0), 1};
        return true;
    }
    if ((b0 & 0b11100000) == 0b11000000) {
        out = {static_cast<uint32_t>(b0 & 0b00011111), 2};
        return true;
    }
    if ((b0 & 0b11110000) == 0b11100000) {
        out = {static_cast<uint32_t>(b0 & 0b00001111), 3};
        return true;
    }
    if ((b0 & 0b11111000) == 0b11110000) {
        out = {static_cast<uint32_t>(b0 & 0b00000111), 4};
        return true;
    }
    out = {0, 0};
    return false;
}

[[nodiscard]] UTILS_FORCE_INLINE bool
utf8TrailingByte(const uint8_t*& it, const uint8_t* end, uint32_t& acc, Utf8Error& err, size_t& errOffset, const uint8_t* base) noexcept {
    if (it >= end) {
        err = Utf8Error::Truncated;
        errOffset = static_cast<size_t>(end - base);
        return false;
    }
    const uint8_t bx = *it;
    if ((bx & 0b11000000) != 0b10000000) {
        err = Utf8Error::InvalidContinuation;
        errOffset = static_cast<size_t>(it - base);
        return false;
    }
    acc = (acc << 6) | static_cast<uint32_t>(bx & 0x3F);
    ++it;
    return true;
}

[[nodiscard]] UTILS_FORCE_INLINE Utf8StepResult utf8Next(const uint8_t*& it, const uint8_t* end, const uint8_t* base) noexcept {
    Utf8StepResult res{};
    const uint8_t* start = it;
    const size_t startOffset = static_cast<size_t>(start - base);

    Utf8Symbol sym{};
    if (!utf8LeadByte(static_cast<uint8_t>(*it), sym)) {
        res.error = Utf8Error::InvalidLead;
        res.errorOffset = startOffset;
        return res;
    }

    ++it;

    for (uint8_t k = 1; k < sym.length; ++k) {
        if (!utf8TrailingByte(it, end, sym.value, res.error, res.errorOffset, base)) {
            return res;
        }
    }

    uint32_t minCp = 0;
    if (sym.length == 2) {
        minCp = 0x80;
    } else if (sym.length == 3) {
        minCp = 0x800;
    } else if (sym.length == 4) {
        minCp = 0x10000;
    }

    if (sym.value < minCp) {
        res.error = Utf8Error::Overlong;
        res.errorOffset = startOffset;
        return res;
    }
    if (sym.value >= 0xD800 && sym.value <= 0xDFFF) {
        res.error = Utf8Error::Surrogate;
        res.errorOffset = startOffset;
        return res;
    }
    if (sym.value > 0x10FFFF) {
        res.error = Utf8Error::OutOfRange;
        res.errorOffset = startOffset;
        return res;
    }

    res.symbol = sym;
    return res;
}

[[nodiscard]] UTILS_FORCE_INLINE Utf8Result utf8Parse(vm_utf8_t data, size_t size, bool createIndices) {
    assert(data != nullptr || size == 0);

    Utf8Result out{};
    if (size == 0) {
        return out;
    }

    if (size > std::numeric_limits<uint32_t>::max()) {
        out.error = Utf8Error::LengthOverflow;
        out.errorOffset = 0;
        return out;
    }

    const uint8_t* base = reinterpret_cast<const uint8_t*>(data);
    const uint8_t* it = base;
    const uint8_t* end = base + size;

    while (it < end && *it < 0b10000000) {
        ++it;
    }

    const size_t asciiPrefix = static_cast<size_t>(it - base);
    out.codePoints = asciiPrefix;

    if (it == end) {
        out.isAscii = true;
        return out;
    }

    out.isAscii = false;

    if (createIndices) {
        out.cpToByte.reserve(asciiPrefix + (size - asciiPrefix) / 2 + 1);
        for (size_t i = 0; i < asciiPrefix; ++i) {
            out.cpToByte.push_back(static_cast<uint32_t>(i));
        }
    }

    while (it < end) {
        const uint32_t byteOffset = static_cast<uint32_t>(it - base);
        const auto step = utf8Next(it, end, base);
        if (step.error != Utf8Error::None) {
            out.error = step.error;
            out.errorOffset = step.errorOffset;
            out.cpToByte.clear();
            return out;
        }
        if (createIndices) {
            out.cpToByte.push_back(byteOffset);
        }
        ++out.codePoints;
    }

    if (createIndices) {
        out.cpToByte.push_back(static_cast<uint32_t>(size));
    }

    return out;
}

} // namespace utils

#endif // UTILS_UNICODE_HPP
