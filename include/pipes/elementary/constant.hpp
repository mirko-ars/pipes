#pragma once

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Ignores its arguments and passes a fixed value to the continuation.
 *
 * `constant{t}(k, args...)` is `k(t)`. The value is passed with the value
 * category of the pipe, so an rvalue constant moves it out.
 *
 * @tparam T The value. Given as an lvalue, it is held by reference; given as an
 *         rvalue, by value.
 */
template<typename T>
struct constant
{
    T t;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...)
        RETURNS(FWD(k)(FWD(self).t))
};

template<typename T>
constant(T &&) -> constant<T>;

}  // namespace pipes
