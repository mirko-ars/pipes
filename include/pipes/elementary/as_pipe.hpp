#pragma once

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Turns an ordinary function into a pipe.
 *
 * `as_pipe{f}(k, args...)` is `k(f(args...))`.
 *
 * @tparam Function The function. Given as an lvalue, it is held by reference;
 *         given as an rvalue, by value.
 */
template<typename Function>
struct as_pipe
{
    Function f;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(FWD(k)(FWD(self).f(FWD(args)...)))
};

template<typename Function>
as_pipe(Function &&) -> as_pipe<Function>;

}  // namespace pipes
