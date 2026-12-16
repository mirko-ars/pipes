#pragma once

#include <utility>

#include <pipes/core/language.hpp>
#include <pipes/structural/producer.hpp>

namespace pipes {

template<typename First, typename Second>
struct fork_join_two
{
    First first;
    Second second;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(
            void(join_producers{
                producer{FWD(self).first, std::as_const(args)...},
                producer{FWD(self).second, std::as_const(args)...},
            }(FWD(k))))
};

/**
 * @brief Runs several pipes on the same arguments and hands their outputs on
 *        together.
 *
 * `fork_join{p, q}(k, args...)` runs @c p and @c q on @c args, one after
 * another, and calls @c k once with the outputs of @c p followed by the outputs
 * of @c q. Nothing is stored: @c q runs inside the continuation of @c p, and
 * @c k inside the continuation of @c q, so a branch that hands on several
 * values, or calls its continuation several times, needs no storage, and every
 * branch is still in its call when @c k runs.
 *
 * The branches receive the arguments as const lvalues, because each argument
 * has several readers: no branch can move from an argument or modify it, and a
 * branch that must, such as one taking a std::unique_ptr by value, is not
 * viable.
 *
 * A fork-join returns @c void. The answer of @c k still travels back through
 * every branch, and is discarded at the end, because no single branch's result
 * is the answer of the whole: each branch must accept as its continuation's
 * result what the branch after it returns.
 *
 * Every part is written with RETURNS, so a fork-join whose branches or
 * continuation do not accept the values is removed from overload resolution.
 *
 * @tparam Pipe0 The first branch.
 * @tparam Pipes The branches after it, at least one.
 *
 * Each branch given as an lvalue is held by reference, and each branch given as
 * an rvalue is held by value.
 *
 * @note The branches do not run concurrently. The name describes the data flow:
 *       it divides at the arguments and comes together at the continuation.
 *
 * @code
 * auto mid = [](auto &&k, int bid, int ask) RETURNS(FWD(k)((bid + ask) / 2));
 * auto spread = [](auto &&k, int bid, int ask) RETURNS(FWD(k)(ask - bid));
 *
 * pipes::pipeline{pipes::fork_join{mid, spread}, print_two}(100, 104);
 * // print_two receives 102 and 4
 * @endcode
 */
template<typename Pipe0, typename... Pipes>
struct fork_join : public fork_join_two<Pipe0, fork_join<Pipes...>>
{};

template<typename Pipe0, typename Pipe1>
struct fork_join<Pipe0, Pipe1> : public fork_join_two<Pipe0, Pipe1>
{};

template<typename... Pipes>
fork_join(Pipes &&...) -> fork_join<Pipes...>;

}  // namespace pipes
