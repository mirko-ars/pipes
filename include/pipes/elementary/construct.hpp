#pragma once

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Builds one @p T from its arguments and passes it to the continuation.
 *
 * `construct<T>{}(k, args...)` is `k(T{args...})`, the arguments forwarded. The
 * braces aggregate-initialize @p T, reject narrowing conversions, and prefer a
 * `std::initializer_list` constructor: `construct<std::vector<int>>` called
 * with `(3, 0)` builds `{3, 0}`, not three zeros.
 *
 * @tparam T The type to build.
 */
template<typename T>
struct construct
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&...args) const
        RETURNS(FWD(k)(T{FWD(args)...}))
};

/**
 * @brief Passes the elements of a tuple-like value to the continuation.
 *
 * `decompose{}(k, t)` is `k(get<0>(t), ..., get<n-1>(t))`, each element with
 * the value category of @c t. It takes `std::tuple`, `std::pair` and
 * `std::array`, and undoes construct<T> when @c T is one of them; it does not
 * take aggregates apart. It drops out of overload resolution when the value is
 * not tuple-like or the continuation does not accept its elements.
 */
struct decompose
{
    // Calls k with the elements of t, each with the value category of t.
    template<std::size_t... I>
    static constexpr auto
    call_with_elements(auto &&k, auto &&t, std::index_sequence<I...>)
        RETURNS(FWD(k)(std::get<I>(FWD(t))...));

    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&t) const
        RETURNS(call_with_elements(
            FWD(k),
            FWD(t),
            std::make_index_sequence<
                std::tuple_size<std::remove_cvref_t<decltype(t)>>::value>{}))
};

}  // namespace pipes
