#ifndef VM_STANDARD_LIBRARY_HPP
#define VM_STANDARD_LIBRARY_HPP

#include "vm.hpp"

namespace vm {

template <typename VM>
class StandardLibrary {
public:
    static void registerNatives(NativeManager& native) {
        (void)native.registerFunc("print", nativePrint);
        (void)native.registerFunc("println", nativePrintLn);
        (void)native.registerFunc("abs", unaryFloat<[](float x) { return std::fabs(x); }>);
        (void)native.registerFunc("min", binaryFloat<[](float x, float y) { return std::fmin(x, y); }>);
        (void)native.registerFunc("max", binaryFloat<[](float x, float y) { return std::fmax(x, y); }>);
        (void)native.registerFunc("fma", ternaryFloat<[](float a, float b, float c) { return std::fma(a, b, c); }>);
        (void)native.registerFunc("copysign", binaryFloat<[](float x, float y) { return std::copysign(x, y); }>);
        (void)native.registerFunc("ceil", unaryFloat<[](float x) { return std::ceil(x); }>);
        (void)native.registerFunc("floor", unaryFloat<[](float x) { return std::floor(x); }>);
        (void)native.registerFunc("round", unaryFloat<[](float x) { return std::round(x); }>);
        (void)native.registerFunc("trunc", unaryFloat<[](float x) { return std::trunc(x); }>);
        (void)native.registerFunc("isinf", floatPredicate<[](float x) { return std::isinf(x); }>);
        (void)native.registerFunc("isnan", floatPredicate<[](float x) { return std::isnan(x); }>);
        (void)native.registerFunc("modf", nativeModf);
        (void)native.registerFunc("frexp", nativeFrexp);
        (void)native.registerFunc("ldexp", nativeLdexp);
        (void)native.registerFunc("float_to_bits", nativeFloatToBits);
        (void)native.registerFunc("bits_to_float", nativeBitsToFloat);
        (void)native.registerFunc("exp", unaryFloat<[](float x) { return std::exp(x); }>);
        (void)native.registerFunc("exp2", unaryFloat<[](float x) { return std::exp2(x); }>);
        (void)native.registerFunc("log", unaryFloat<[](float x) { return std::log(x); }>);
        (void)native.registerFunc("log2", unaryFloat<[](float x) { return std::log2(x); }>);
        (void)native.registerFunc("log10", unaryFloat<[](float x) { return std::log10(x); }>);
        (void)native.registerFunc("cbrt", unaryFloat<[](float x) { return std::cbrt(x); }>);
        (void)native.registerFunc("pow", binaryFloat<[](float x, float y) { return std::pow(x, y); }>);
        (void)native.registerFunc("sqrt", unaryFloat<[](float x) { return std::sqrt(x); }>);
        (void)native.registerFunc("sin", unaryFloat<[](float x) { return std::sin(x); }>);
        (void)native.registerFunc("cos", unaryFloat<[](float x) { return std::cos(x); }>);
        (void)native.registerFunc("tan", unaryFloat<[](float x) { return std::tan(x); }>);
        (void)native.registerFunc("asin", unaryFloat<[](float x) { return std::asin(x); }>);
        (void)native.registerFunc("acos", unaryFloat<[](float x) { return std::acos(x); }>);
        (void)native.registerFunc("atan", unaryFloat<[](float x) { return std::atan(x); }>);
        (void)native.registerFunc("atan2", binaryFloat<[](float y, float x) { return std::atan2(y, x); }>);
        (void)native.registerFunc("sinh", unaryFloat<[](float x) { return std::sinh(x); }>);
        (void)native.registerFunc("cosh", unaryFloat<[](float x) { return std::cosh(x); }>);
        (void)native.registerFunc("tanh", unaryFloat<[](float x) { return std::tanh(x); }>);
        (void)native.registerFunc("asinh", unaryFloat<[](float x) { return std::asinh(x); }>);
        (void)native.registerFunc("acosh", unaryFloat<[](float x) { return std::acosh(x); }>);
        (void)native.registerFunc("atanh", unaryFloat<[](float x) { return std::atanh(x); }>);
        (void)native.registerFunc("bitfield_extract", nativeBitfieldExtract);
        (void)native.registerFunc("ubitfield_extract", nativeUbitfieldExtract);
        (void)native.registerFunc("bitfield_insert", nativeBitfieldInsert);
        (void)native.registerFunc("imul_extended", nativeImulExtended);
        (void)native.registerFunc("umul_extended", nativeUmulExtended);
        (void)native.registerFunc("uadd_carry", nativeUaddCarry);
        (void)native.registerFunc("usub_borrow", nativeUsubBorrow);
        (void)native.registerFunc("is_little_endian", nativeIsLittleEndian);
        (void)native.registerFunc(
            "sign", unaryFloat<[](float x) { return std::isnan(x) ? x : static_cast<float>((x > 0.0f) - (x < 0.0f)); }>);
        (void)native.registerFunc("round_even", unaryFloat<[](float x) {
            const float i = std::floor(x);
            const float f = x - i;
            if (f < 0.5f) {
                return i;
            }
            if (f > 0.5f) {
                return i + 1.0f;
            }
            return (std::fmod(i, 2.0f) == 0.0f) ? i : (i + 1.0f);
        }>);
        (void)native.registerFunc(
            "bit_count",
            unaryInt<[](vm_sint32_t value) { return static_cast<vm_sint32_t>(std::popcount(static_cast<vm_uint32_t>(value))); }>);
        (void)native.registerFunc(
            "byte_swap",
            unaryInt<[](vm_sint32_t value) { return static_cast<vm_sint32_t>(utils::swapBytes(static_cast<vm_uint32_t>(value))); }>);
        (void)native.registerFunc("rotl", binaryInt<[](vm_sint32_t value, vm_sint32_t shift) {
            return static_cast<vm_sint32_t>(std::rotl(static_cast<vm_uint32_t>(value), shift));
        }>);
        (void)native.registerFunc("rotr", binaryInt<[](vm_sint32_t value, vm_sint32_t shift) {
            return static_cast<vm_sint32_t>(std::rotr(static_cast<vm_uint32_t>(value), shift));
        }>);
        (void)native.registerFunc(
            "is_power_of_two",
            intPredicate<[](vm_sint32_t value) { return value > 0 && std::has_single_bit(static_cast<vm_uint32_t>(value)); }>);
        (void)native.registerFunc("find_lsb", unaryInt<[](vm_sint32_t value) {
            if (value == 0) {
                return -1;
            }
            return static_cast<vm_sint32_t>(std::countr_zero(static_cast<vm_uint32_t>(value)));
        }>);
        (void)native.registerFunc("find_msb", unaryInt<[](vm_sint32_t value) {
            const vm_uint32_t u = value < 0 ? ~static_cast<vm_uint32_t>(value) : static_cast<vm_uint32_t>(value);
            if (u == 0) {
                return -1;
            }
            return 31 - static_cast<vm_sint32_t>(std::countl_zero(u));
        }>);
        (void)native.registerFunc("ufind_msb", unaryInt<[](vm_sint32_t value) {
            if (value == 0) {
                return -1;
            }
            return 31 - static_cast<vm_sint32_t>(std::countl_zero(static_cast<vm_uint32_t>(value)));
        }>);
        (void)native.registerFunc("bitfield_reverse", unaryInt<[](vm_sint32_t value) {
            vm_uint32_t v = static_cast<vm_uint32_t>(value);
            v = ((v >> 1) & 0x55555555u) | ((v & 0x55555555u) << 1);
            v = ((v >> 2) & 0x33333333u) | ((v & 0x33333333u) << 2);
            v = ((v >> 4) & 0x0F0F0F0Fu) | ((v & 0x0F0F0F0Fu) << 4);
            v = ((v >> 8) & 0x00FF00FFu) | ((v & 0x00FF00FFu) << 8);
            v = (v >> 16) | (v << 16);
            return static_cast<vm_sint32_t>(v);
        }>);
        (void)native.registerFunc("rand_create", +[](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
            auto* engine = static_cast<VM*>(vm);
            if (const auto seedArg = engine->getThreadArg(thread, 0); seedArg && seedArg->type == VM_VALUE_TYPE_INT) {
                Pcg32 rng{};
                rng.seed(static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(seedArg->i32)));
                rng.pack(engine, thread, 0);
            }
        });
        (void)native.registerFunc("rand_create_entropy", +[](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
            auto* engine = static_cast<VM*>(vm);
            std::random_device rd;
            const auto s = (static_cast<vm_uint64_t>(rd()) << 32) | static_cast<vm_uint64_t>(rd());
            const auto seq = (static_cast<vm_uint64_t>(rd()) << 32) | static_cast<vm_uint64_t>(rd());

            Pcg32 rng{};
            rng.seed(s, seq);
            rng.pack(engine, thread, 0);
        });
        (void)native.registerFunc("rand_step_int", +[](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
            auto* engine = static_cast<VM*>(vm);
            auto rng = Pcg32::unpack(engine, thread, 0);
            const auto val = static_cast<vm_sint32_t>(rng.nextU32());
            rng.pack(engine, thread, 0);
            engine->setThreadResult(thread, 4, valueFromInt32(val));
        });
        (void)native.registerFunc("rand_step_int_range", +[](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
            auto* engine = static_cast<VM*>(vm);
            auto rng = Pcg32::unpack(engine, thread, 0);
            const auto minArg = engine->getThreadArg(thread, 4);
            const auto maxArg = engine->getThreadArg(thread, 5);
            if (minArg && maxArg && minArg->type == VM_VALUE_TYPE_INT && maxArg->type == VM_VALUE_TYPE_INT) {
                const auto val = rng.nextRange(minArg->i32, maxArg->i32);
                rng.pack(engine, thread, 0);
                engine->setThreadResult(thread, 4, valueFromInt32(val));
            }
        });
        (void)native.registerFunc("rand_step_float", +[](vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
            auto* engine = static_cast<VM*>(vm);
            auto rng = Pcg32::unpack(engine, thread, 0);
            const auto val = rng.nextFloat();
            rng.pack(engine, thread, 0);
            engine->setThreadResult(thread, 4, valueFromFloat(val));
        });
    }

private:
    template <auto Fn>
    static void unaryInt(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromInt32(Fn(x->i32)));
        }
    }

    template <auto Fn>
    static void binaryInt(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromInt32(Fn(x->i32, y->i32)));
        }
    }

    template <auto Fn>
    static void intPredicate(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_INT) {
            engine->setThreadResult(thread, 0, valueFromBool(Fn(x->i32)));
        }
    }

    template <auto Fn>
    static void unaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(x->f32)));
        }
    }

    template <auto Fn>
    static void binaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_FLOAT && y->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(x->f32, y->f32)));
        }
    }

    template <auto Fn>
    static void ternaryFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto a = engine->getThreadArg(thread, 0);
        const auto b = engine->getThreadArg(thread, 1);
        const auto c = engine->getThreadArg(thread, 2);
        if (a && b && c && a->type == VM_VALUE_TYPE_FLOAT && b->type == VM_VALUE_TYPE_FLOAT && c->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromFloat(Fn(a->f32, b->f32, c->f32)));
        }
    }

    template <auto Fn>
    static void floatPredicate(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            engine->setThreadResult(thread, 0, valueFromBool(Fn(x->f32)));
        }
    }

    static void print(VM* vm, vm_thread_h thread, bool nl) {
        if (const auto arg = vm->getThreadArg(thread, 0); arg && arg->type == VM_VALUE_TYPE_STRING) {
            std::cout << vm->getString(arg->str);
            if (nl) {
                std::cout << std::endl;
            }
        }
    }

    static void nativePrint(vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t /* data */) {
        print(static_cast<VM*>(vm), thread, false);
    }

    static void nativePrintLn(vm_t vm, vm_thread_h thread, vm_native_h /* native */, vm_uint16_t /* argCount */, vm_data_t /* data */) {
        print(static_cast<VM*>(vm), thread, true);
    }

    static void nativeModf(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            float whole = 0.0f;
            const float fract = std::modf(x->f32, &whole);
            engine->setThreadResult(thread, 0, valueFromFloat(whole));
            engine->setThreadResult(thread, 1, valueFromFloat(fract));
        }
    }

    static void nativeFrexp(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto x = engine->getThreadArg(thread, 0); x && x->type == VM_VALUE_TYPE_FLOAT) {
            int exp = 0;
            const float sig = std::frexp(x->f32, &exp);
            engine->setThreadResult(thread, 0, valueFromFloat(sig));
            engine->setThreadResult(thread, 1, valueFromInt32(exp));
        }
    }

    static void nativeLdexp(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto exp = engine->getThreadArg(thread, 1);

        if (x && exp && x->type == VM_VALUE_TYPE_FLOAT && exp->type == VM_VALUE_TYPE_INT) {
            const float res = std::ldexp(x->f32, exp->i32);
            engine->setThreadResult(thread, 0, valueFromFloat(res));
        }
    }

    static void nativeFloatToBits(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto val = engine->getThreadArg(thread, 0); val && val->type == VM_VALUE_TYPE_FLOAT) {
            const auto bits = std::bit_cast<vm_sint32_t>(val->f32);
            engine->setThreadResult(thread, 0, valueFromInt32(bits));
        }
    }

    static void nativeBitsToFloat(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        if (const auto bits = engine->getThreadArg(thread, 0); bits && bits->type == VM_VALUE_TYPE_INT) {
            const auto val = std::bit_cast<vm_float32_t>(bits->i32);
            engine->setThreadResult(thread, 0, valueFromFloat(val));
        }
    }

    static void nativeUbitfieldExtract(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto val = engine->getThreadArg(thread, 0);
        const auto off = engine->getThreadArg(thread, 1);
        const auto bits = engine->getThreadArg(thread, 2);
        if (val && off && bits && val->type == VM_VALUE_TYPE_INT && off->type == VM_VALUE_TYPE_INT && bits->type == VM_VALUE_TYPE_INT) {
            const vm_uint32_t u = static_cast<vm_uint32_t>(val->i32);
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(0));
                return;
            }
            const vm_uint32_t mask = (b >= 32) ? 0xFFFFFFFFu : ((1u << b) - 1u);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>((u >> o) & mask)));
        }
    }

    static void nativeBitfieldExtract(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto val = engine->getThreadArg(thread, 0);
        const auto off = engine->getThreadArg(thread, 1);
        const auto bits = engine->getThreadArg(thread, 2);
        if (val && off && bits) {
            const vm_uint32_t u = static_cast<vm_uint32_t>(val->i32);
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(0));
                return;
            }
            if (b >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(val->i32 >> o));
                return;
            }
            const vm_uint32_t mask = (1u << b) - 1u;
            vm_uint32_t extracted = (u >> o) & mask;
            if (extracted & (1u << (b - 1))) {
                extracted |= ~mask;
            }
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(extracted)));
        }
    }

    static void nativeBitfieldInsert(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto base = engine->getThreadArg(thread, 0);
        const auto ins = engine->getThreadArg(thread, 1);
        const auto off = engine->getThreadArg(thread, 2);
        const auto bits = engine->getThreadArg(thread, 3);
        if (base && ins && off && bits && base->type == VM_VALUE_TYPE_INT && ins->type == VM_VALUE_TYPE_INT &&
            off->type == VM_VALUE_TYPE_INT && bits->type == VM_VALUE_TYPE_INT) {
            const vm_sint32_t o = off->i32;
            const vm_sint32_t b = bits->i32;
            if (b <= 0 || o < 0 || o >= 32) {
                engine->setThreadResult(thread, 0, valueFromInt32(base->i32));
                return;
            }
            if (b >= 32 && o == 0) {
                engine->setThreadResult(thread, 0, valueFromInt32(ins->i32));
                return;
            }
            const vm_uint32_t mask = ((b >= 32) ? 0xFFFFFFFFu : ((1u << b) - 1u)) << o;
            const vm_uint32_t res = (static_cast<vm_uint32_t>(base->i32) & ~mask) | ((static_cast<vm_uint32_t>(ins->i32) << o) & mask);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(res)));
        }
    }

    static void nativeImulExtended(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            const vm_sint64_t prod = static_cast<vm_sint64_t>(x->i32) * static_cast<vm_sint64_t>(y->i32);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(prod >> 32)));
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_sint32_t>(prod)));
        }
    }

    static void nativeUmulExtended(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y && x->type == VM_VALUE_TYPE_INT && y->type == VM_VALUE_TYPE_INT) {
            const vm_uint64_t prod =
                static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(x->i32)) * static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(y->i32));
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_uint32_t>(prod >> 32)));
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_uint32_t>(prod)));
        }
    }

    static void nativeUaddCarry(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y) {
            const vm_uint64_t sum =
                static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(x->i32)) + static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(y->i32));
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_uint32_t>(sum)));       // sum
            engine->setThreadResult(thread, 1, valueFromInt32(static_cast<vm_uint32_t>(sum >> 32))); // carry (0 или 1)
        }
    }

    static void nativeUsubBorrow(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        auto* engine = static_cast<VM*>(vm);
        const auto x = engine->getThreadArg(thread, 0);
        const auto y = engine->getThreadArg(thread, 1);
        if (x && y) {
            const vm_uint32_t ux = static_cast<vm_uint32_t>(x->i32);
            const vm_uint32_t uy = static_cast<vm_uint32_t>(y->i32);
            engine->setThreadResult(thread, 0, valueFromInt32(static_cast<vm_sint32_t>(ux - uy)));
            engine->setThreadResult(thread, 1, valueFromInt32(ux < uy ? 1 : 0));
        }
    }

    static void nativeIsLittleEndian(vm_t vm, vm_thread_h thread, vm_native_h, vm_uint16_t, vm_data_t) noexcept {
        static_cast<VM*>(vm)->setThreadResult(thread, 0, valueFromBool(std::endian::native == std::endian::little));
    }

private:
    struct Pcg32 {
        static constexpr vm_uint64_t defaultState = 0x853c49e6748fea9bULL;
        static constexpr vm_uint64_t defaultInc = 0xda3e39cb94b95bdbULL;
        static constexpr vm_uint64_t multiplier = 6364136223846793005ULL;

        vm_uint64_t state = defaultState;
        vm_uint64_t inc = defaultInc;

        void seed(vm_uint64_t initState, vm_uint64_t initSeq = defaultInc) noexcept {
            state = 0U;
            inc = (initSeq << 1u) | 1u;
            (void)nextU32();
            state += initState;
            (void)nextU32();
        }

        [[nodiscard]] vm_uint32_t nextU32() noexcept {
            const vm_uint64_t oldstate = state;
            state = oldstate * multiplier + inc;
            const uint32_t xorshifted = static_cast<uint32_t>(((oldstate >> 18u) ^ oldstate) >> 27u);
            const uint32_t rot = static_cast<uint32_t>(oldstate >> 59u);
            return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
        }

        [[nodiscard]] vm_float32_t nextFloat() noexcept {
            return static_cast<float>(nextU32() >> 8) * 0x1.0p-24f;
        }

        [[nodiscard]] vm_sint32_t nextRange(vm_sint32_t minVal, vm_sint32_t maxVal) noexcept {
            if (minVal >= maxVal) {
                return minVal;
            }
            const vm_uint32_t range = static_cast<vm_uint32_t>(maxVal) - static_cast<vm_uint32_t>(minVal) + 1u;
            if (range == 0u) {
                return static_cast<vm_sint32_t>(nextU32());
            }
            vm_uint64_t m = static_cast<vm_uint64_t>(nextU32()) * static_cast<vm_uint64_t>(range);
            vm_uint32_t l = static_cast<vm_uint32_t>(m);
            if (l < range) {
                vm_uint32_t t = -range;
                if (t >= range) {
                    t -= range;
                    if (t >= range) {
                        t %= range;
                    }
                }
                while (l < t) {
                    m = static_cast<vm_uint64_t>(nextU32()) * static_cast<vm_uint64_t>(range);
                    l = static_cast<vm_uint32_t>(m);
                }
            }
            return static_cast<vm_sint32_t>(static_cast<vm_uint32_t>(minVal) + static_cast<vm_uint32_t>(m >> 32));
        }

        void pack(VM* engine, vm_thread_h thread, vm_uint16_t baseSlot = 0) const noexcept {
            engine->setThreadResult(thread, baseSlot + 0, valueFromInt32(static_cast<vm_sint32_t>(state)));
            engine->setThreadResult(thread, baseSlot + 1, valueFromInt32(static_cast<vm_sint32_t>(state >> 32)));
            engine->setThreadResult(thread, baseSlot + 2, valueFromInt32(static_cast<vm_sint32_t>(inc)));
            engine->setThreadResult(thread, baseSlot + 3, valueFromInt32(static_cast<vm_sint32_t>(inc >> 32)));
        }

        [[nodiscard]] static Pcg32 unpack(VM* engine, vm_thread_h thread, vm_uint16_t baseSlot = 0) noexcept {
            const auto sLo = engine->getThreadArg(thread, baseSlot + 0);
            const auto sHi = engine->getThreadArg(thread, baseSlot + 1);
            const auto iLo = engine->getThreadArg(thread, baseSlot + 2);
            const auto iHi = engine->getThreadArg(thread, baseSlot + 3);

            Pcg32 rng{};
            if (sLo && sHi && iLo && iHi && sLo->type == VM_VALUE_TYPE_INT && sHi->type == VM_VALUE_TYPE_INT &&
                iLo->type == VM_VALUE_TYPE_INT && iHi->type == VM_VALUE_TYPE_INT) {
                rng.state = (static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(sHi->i32)) << 32) |
                            static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(sLo->i32));
                rng.inc = (static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(iHi->i32)) << 32) |
                          static_cast<vm_uint64_t>(static_cast<vm_uint32_t>(iLo->i32));
            }
            return rng;
        }
    };
};

} // namespace vm

#endif // VM_STANDARD_LIBRARY_HPP
