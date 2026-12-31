#ifndef VM_CACHE_HPP
#define VM_CACHE_HPP

#include "vm.hpp"

namespace vm {

class Cache {
public:
    static constexpr vm_uint32_t InternMask = {0x80000000};

    void init() {
        _strTrue = intern("true");
        _strFalse = intern("false");
        _strNan = intern("nan");
        _strInf = intern("inf");
        _strNegInf = intern("-inf");
        for (size_t i = 0; i < _ascii.size(); ++i) {
            char symbol = static_cast<char>(i);
            _ascii[i] = intern(std::string_view{&symbol, 1});
        }
        for (size_t i = 0; i < _strIntFrom10to50.size(); ++i) {
            _strIntFrom10to50[i] = intern(std::to_string(i + 10));
        }
    }

    [[nodiscard]] static bool isInterned(vm_string_h str) noexcept {
        return (str.handle & InternMask) != 0;
    }

    [[nodiscard]] vm_string_h intern(std::string_view str) {
        return {_pool.insert(str).handle | InternMask};
    }

    [[nodiscard]] std::string_view get(vm_string_h str) const noexcept {
        if (str.handle & InternMask) {
            return _pool.get({str.handle & ~InternMask});
        }
        return {};
    }

    [[nodiscard]] std::optional<vm_string_h> find(std::string_view str) const noexcept {
        if (const auto result = _pool.find(str)) {
            return vm_string_h{result.value().handle | InternMask};
        }
        return std::nullopt;
    }

    [[nodiscard]] std::pair<std::optional<vm_string_h>, vm_uint32_t> findAndHash(std::string_view str) const noexcept {
        auto [result, hash] = _pool.findAndHash(str);
        if (result) {
            return {vm_string_h{result->handle | InternMask}, hash};
        }
        return {std::nullopt, hash};
    }

    [[nodiscard]] utils::StringPool::Info info(vm_string_h str) const noexcept {
        if (str.handle & InternMask) {
            return _pool.info({str.handle & ~InternMask});
        }
        return utils::StringPool::Info{.isAscii = true, .codePoints = 0, .hash = 0};
    }

    [[nodiscard]] vm_string_h strTrue() const noexcept {
        return _strTrue;
    }

    [[nodiscard]] vm_string_h strFalse() const noexcept {
        return _strFalse;
    }

    [[nodiscard]] vm_string_h strNan() const noexcept {
        return _strNan;
    }

    [[nodiscard]] vm_string_h strInf() const noexcept {
        return _strInf;
    }

    [[nodiscard]] vm_string_h strNegInf() const noexcept {
        return _strNegInf;
    }

    [[nodiscard]] vm_string_h strAscii(char ch) const noexcept {
        return ch < _ascii.size() ? _ascii[static_cast<size_t>(ch)] : Undefined;
    }

    [[nodiscard]] vm_string_h strInt(vm_sint32_t value) const noexcept {
        if (value >= 0 && value < 10) {
            return _ascii[static_cast<size_t>('0' + value)];
        }
        if (value >= 10 && value <= 50) {
            return _strIntFrom10to50[static_cast<size_t>(value - 10)];
        }
        return Undefined;
    }

private:
    utils::StringPool _pool;
    vm_string_h _strTrue;
    vm_string_h _strFalse;
    vm_string_h _strNan;
    vm_string_h _strInf;
    vm_string_h _strNegInf;
    std::array<vm_string_h, 128> _ascii;
    std::array<vm_string_h, 41> _strIntFrom10to50;
};

} // namespace vm

#endif // VM_CACHE_HPP
