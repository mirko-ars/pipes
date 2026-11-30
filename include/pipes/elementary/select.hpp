#pragma once

#include <cstddef>
#include <tuple>
#include <utility>

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Passes the arguments at the given positions, in the given order.
 *
 * `select<0, 2>{}(k, a, b, c)` is `k(a, c)`. A position may appear more than
 * once, and its argument is then forwarded more than once: do not repeat an
 * rvalue that the continuation moves from.
 *
 * @tparam I The positions, counted from 0.
 *
 * @note Qualify the name as `pipes::select`: `<sys/select.h>` declares a
 *       function `::select`.
 */
template<std::size_t... I>
struct select
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&...args) const
        RETURNS(FWD(k)(std::get<I>(std::forward_as_tuple(FWD(args)...))...))
};

/**
 * @brief Passes all of its arguments but the first.
 *
 * `drop_first{}(k, a, b, c)` is `k(b, c)`.
 */
struct drop_first
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&, auto &&...rest) const
        RETURNS(FWD(k)(FWD(rest)...))
};

/**
 * @brief Passes only its first argument.
 *
 * `take_first{}(k, a, b, c)` is `k(a)`.
 */
struct take_first
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&first, auto &&...) const
        RETURNS(FWD(k)(FWD(first)))
};

/**
 * @brief Passes none of its arguments.
 *
 * `drop_all{}(k, args...)` is `k()`.
 */
using drop_all = select<>;

template<std::size_t... I>
constexpr auto reversed(std::index_sequence<I...>)
    -> select<(sizeof...(I) - 1 - I)...>
{
    return {};
}

/**
 * @brief Passes its arguments in reverse order.
 *
 * `reverse{}(k, a, b, c)` is `k(c, b, a)`.
 */
struct reverse
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&...args) const RETURNS(reversed(
        std::make_index_sequence<sizeof...(args)>{})(FWD(k), FWD(args)...))
};

}  // namespace pipes
