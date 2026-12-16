#pragma once

#include <pipes/core/bind.hpp>
#include <pipes/core/composition.hpp>
#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief A pipe with its first input fixed: bind_first one position later,
 *        after the continuation.
 */
template<typename Pipe, typename Input>
struct producer_one
{
    Pipe p;
    Input x;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...rest)
        RETURNS(FWD(self).p(FWD(k), FWD(self).x, FWD(rest)...))
};

/**
 * @brief A pipe with all of its inputs fixed: a pipe that takes its
 *        continuation alone.
 *
 * `producer{p, x, y}(k)` calls `p(k, x, y)`, and `producer{p}(k)` calls
 * `p(k)`. It nests producer_one, one per input, and stores no tuple.
 *
 * @tparam Pipe The pipe.
 * @tparam Inputs Its inputs, in the order @c p receives them.
 *
 * Each is held by reference when given as an lvalue and by value when given as
 * an rvalue.
 */
template<typename Pipe, typename... Inputs>
struct producer
{
    Pipe p;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k)
        RETURNS(FWD(self).p(FWD(k)))
};

template<typename Pipe, typename First, typename... Rest>
struct producer<Pipe, First, Rest...>
    : public producer<producer_one<Pipe, First>, Rest...>
{};

template<typename Pipe, typename... Inputs>
producer(Pipe &&, Inputs &&...) -> producer<Pipe, Inputs...>;

/**
 * @brief The join of a producer: hands its continuation the values it
 *        receives, followed by the values the producer hands on.
 */
template<typename Producer>
struct join_produced
{
    Producer producer;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(FWD(self).producer(bind_front{FWD(k), FWD(args)...}))
};

template<typename Producer>
join_produced(Producer &&) -> join_produced<Producer>;

/**
 * @brief The composition of the joins of several producers.
 *
 * Called with a continuation alone, it hands the continuation the values of
 * every producer, in order.
 */
template<typename... Producers>
struct join_producers : public compose<join_produced<Producers>...>
{};

template<typename... Producers>
join_producers(Producers &&...) -> join_producers<Producers...>;

}  // namespace pipes
