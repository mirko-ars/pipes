#pragma once

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Runs one of two pipes, chosen by a predicate on the arguments.
 *
 * `conditional{pred, p, q}(k, args...)` runs `p(k, args...)` when
 * `pred(args...)` is true and `q(k, args...)` otherwise. @c pred sees the
 * arguments as lvalues, before the chosen pipe receives them forwarded. The two
 * pipes may pass different values, or a different number of values, to the
 * continuation, which then needs an overload for each; their results must have
 * a common type, which the conditional returns.
 *
 * @tparam Predicate The predicate.
 * @tparam PipeP The pipe run when the predicate holds.
 * @tparam PipeQ The pipe run otherwise.
 *
 * Each is held by reference when given as an lvalue and by value when given as
 * an rvalue.
 */
template<typename Predicate, typename PipeP, typename PipeQ>
struct conditional
{
    Predicate pred;
    PipeP p;
    PipeQ q;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(
            self.pred(args...) ? FWD(self).p(FWD(k), FWD(args)...)
                               : FWD(self).q(FWD(k), FWD(args)...))
};

template<typename Predicate, typename PipeP, typename PipeQ>
conditional(Predicate &&, PipeP &&, PipeQ &&)
    -> conditional<Predicate, PipeP, PipeQ>;

}  // namespace pipes
