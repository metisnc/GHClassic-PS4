// Included ahead of every C++ file in the PS4 build (cmake/ps4.toolchain.cmake).
//
// OpenOrbis' C++ library is libc++ 11, from before parts of C++20 the code
// uses. What is missing is added here, as later libc++ has it, and only when
// the library has none of its own.
#pragma once

#ifdef __cplusplus
#include <algorithm>
#include <iterator>
#include <type_traits>
#include <version>

namespace std
{
#ifndef __cpp_lib_bit_cast
    // enable_if rather than requires: CMake's compiler checks build as C++17.
    template <class To, class From,
              class = enable_if_t<sizeof(To) == sizeof(From) && is_trivially_copyable_v<To> &&
                                  is_trivially_copyable_v<From>>>
    constexpr To bit_cast(const From &from) noexcept
    {
        return __builtin_bit_cast(To, from);
    }
#endif

#ifndef __cpp_lib_int_pow2
    // C++20's name for what libc++ 11 still called log2p1: the bits a value
    // needs, 0 for 0.
    template <class T, class = enable_if_t<is_unsigned_v<T>>>
    constexpr int bit_width(T value) noexcept
    {
        return value == 0 ? 0 : static_cast<int>(sizeof(unsigned long long) * 8u) -
                                    __builtin_clzll(static_cast<unsigned long long>(value));
    }
#endif

#ifndef __cpp_lib_ranges
    // std::ranges' find and transform over a whole range, the two the runtime
    // calls, on begin() and end().
    namespace ranges
    {
        struct ghc_find_fn
        {
            template <class Range, class T>
            constexpr auto operator()(Range &&range, const T &value) const
            {
                return std::find(std::begin(range), std::end(range), value);
            }
        };
        inline constexpr ghc_find_fn find{};

        struct ghc_transform_fn
        {
            template <class Range, class Out, class Fn>
            constexpr auto operator()(Range &&range, Out out, Fn fn) const
            {
                return std::transform(std::begin(range), std::end(range), out, fn);
            }
        };
        inline constexpr ghc_transform_fn transform{};
    }
#endif
}
#endif
