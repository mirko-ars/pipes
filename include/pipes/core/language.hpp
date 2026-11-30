#pragma once

/**
 * @brief Forwards @p x with the value category it was declared with.
 *
 * Expands to `static_cast<decltype(x) &&>(x)`. A pipe writes `FWD(k)(...)` to
 * call its continuation and `FWD(x)` to pass an argument on.
 */
#define FWD(x) static_cast<decltype(x) &&>(x)

/**
 * @brief A function body that returns @p expr, written after the parameter
 *        list.
 *
 * Supplies the return type `decltype(expr)`, the body `{ return expr; }`, and
 * `noexcept` exactly when @p expr cannot throw. Because @p expr is part of the
 * return type, a call for which it is ill-formed removes the function from
 * overload resolution instead of failing to compile.
 *
 * @code
 * auto operator()(auto &&k, int x) const RETURNS(FWD(k)(x + 1))
 * @endcode
 */
#define RETURNS(expr)                        \
    noexcept(noexcept(expr))->decltype(expr) \
    {                                        \
        return expr;                         \
    }

/**
 * @brief Switches ALWAYS_INLINE on (1, the default) or off (0).
 *
 * Build with `-DPIPES_ALWAYS_INLINE=0` to leave every inlining decision to the
 * compiler.
 */
#ifndef PIPES_ALWAYS_INLINE
#define PIPES_ALWAYS_INLINE 1
#endif

/**
 * @brief Makes a call operator transparent to the inliner.
 *
 * Expands to `[[gnu::always_inline, gnu::flatten]]`: always_inline puts the
 * operator into its caller, and flatten puts everything the operator calls into
 * it, except functions marked noinline. The composition machinery and the
 * elementary pipes carry it, so that a pipeline compiles to its stages and its
 * sink, with nothing of the composition left between them. Without it, clang
 * stops inlining part-way down a long chain. GCC flattens the chain without it,
 * and the attribute does not get in its way.
 *
 * A stage of your own needs no annotation: the composition's flatten inlines
 * it. Mark a function noinline to keep it out of line, for example an error
 * handler off the expected path.
 *
 * @see PIPES_ALWAYS_INLINE
 */
#if PIPES_ALWAYS_INLINE && defined(__GNUC__)
#define ALWAYS_INLINE [[gnu::always_inline, gnu::flatten]]
#else
#define ALWAYS_INLINE
#endif
