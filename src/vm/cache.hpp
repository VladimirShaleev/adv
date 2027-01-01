#ifndef VM_CACHE_HPP
#define VM_CACHE_HPP

#include "vm.hpp"

namespace vm {

class Cache {
public:
    utils::StringPool pool;

    void init() {
        _strTrue = pool.insert("true");
        _strFalse = pool.insert("false");
        _strNan = pool.insert("nan");
        _strInf = pool.insert("inf");
        _strNegInf = pool.insert("-inf");
        for (size_t i = 0; i < _ascii.size(); ++i) {
            char symbol = static_cast<char>(i);
            _ascii[i] = pool.insert(std::string_view{&symbol, 1});
        }
        for (size_t i = 0; i < _strIntFrom10to50.size(); ++i) {
            _strIntFrom10to50[i] = pool.insert(std::to_string(i + 10));
        }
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
