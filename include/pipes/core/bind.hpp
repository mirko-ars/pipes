#pragma once

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief A function with its first argument fixed.
 *
 * `bind_first{f, x}(args...)` calls `f(x, args...)` and returns what @c f
 * returns.
 *
 * @tparam Function The function. Given as an lvalue, it is deduced as a
 *         reference and held by reference; given as an rvalue, it is held by
 *         value.
 * @tparam FirstArg The fixed first argument, held in the same way.
 */
template<typename Function, typename FirstArg>
struct bind_first
{
    Function f;
    FirstArg x;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).f(FWD(self).x, FWD(args)...))
};

template<typename Function, typename FirstArg>
bind_first(Function &&, FirstArg &&) -> bind_first<Function, FirstArg>;

/**
 * @brief A pipe with its continuation fixed: an ordinary function of the pipe's
 *        arguments.
 *
 * `bind_continuation{p, k}(args...)` calls `p(k, args...)`. It is bind_first
 * under another name, because a pipe's continuation is its first argument, and
 * the deduction guide of bind_first serves it as well.
 *
 * @tparam Pipe The pipe.
 * @tparam Function The continuation.
 */
template<typename Pipe, typename Function>
using bind_continuation = bind_first<Pipe, Function>;

/**
 * @brief A function with its first arguments fixed.
 *
 * `bind_front{f, a, b}(args...)` calls `f(a, b, args...)` and returns what @c f
 * returns. With no arguments fixed, `bind_front{f}(args...)` calls
 * `f(args...)`. It nests bind_first, one per fixed argument, and stores no
 * tuple.
 *
 * @tparam Function The function.
 * @tparam Args The fixed arguments, in the order @c f receives them.
 *
 * Each is held by reference when given as an lvalue and by value when given as
 * an rvalue. std::bind_front would store decayed copies of all of them.
 */
template<typename Function, typename... Args>
struct bind_front;

template<typename Function>
struct bind_front<Function>
{
    Function f;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).f(FWD(args)...))
};

template<typename Function, typename Arg>
struct bind_front<Function, Arg> : public bind_first<Function, Arg>
{};

template<typename Function, typename Arg, typename... Args>
struct bind_front<Function, Arg, Args...>
    : public bind_front<bind_first<Function, Arg>, Args...>
{};

template<typename Function, typename... Args>
bind_front(Function &&, Args &&...) -> bind_front<Function, Args...>;

}  // namespace pipes
