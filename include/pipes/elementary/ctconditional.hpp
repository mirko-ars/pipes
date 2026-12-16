#pragma once

#include <type_traits>

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief The first of two objects if the answer is true and the second
 *        otherwise, with its value category kept.
 */
template<bool Answer>
ALWAYS_INLINE constexpr auto &&
choose(std::bool_constant<Answer>, auto &&if_true, auto &&if_false) noexcept
{
    if constexpr (Answer) {
        return FWD(if_true);
    }
    else {
        return FWD(if_false);
    }
}

/**
 * @brief Runs one of two pipes, chosen at compile time by a predicate on the
 * arguments.
 *
 * `ctconditional{pred, p, q}(k, args...)` runs `p(k, args...)` when
 * `pred(args...)` returns `std::true_type` and `q(k, args...)` when it returns
 * `std::false_type`, or a type derived from either, such as
 * `std::is_integral<T>`. @c pred sees the arguments as lvalues, before the
 * chosen pipe receives them forwarded. Only the chosen pipe is instantiated, so
 * the other one need not accept the arguments, and the two need not share a
 * result type.
 *
 * @tparam Predicate The predicate, whose answer is in the type it returns.
 * @tparam PipeP The pipe run when the predicate holds.
 * @tparam PipeQ The pipe run otherwise.
 *
 * Each is held by reference when given as an lvalue and by value when given as
 * an rvalue.
 *
 * @see conditional, for a predicate answered at run time.
 */
template<typename Predicate, typename PipeP, typename PipeQ>
struct ctconditional
{
    Predicate pred;
    PipeP p;
    PipeQ q;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(choose(self.pred(args...), FWD(self).p, FWD(self).q)(
            FWD(k), FWD(args)...))
};

template<typename Predicate, typename PipeP, typename PipeQ>
ctconditional(Predicate &&, PipeP &&, PipeQ &&)
    -> ctconditional<Predicate, PipeP, PipeQ>;

}  // namespace pipes
