#pragma once

#include <pipes/core/bind.hpp>
#include <pipes/core/composition.hpp>
#include <pipes/core/language.hpp>
#include <pipes/core/pack.hpp>

namespace pipes {

/**
 * @brief An ordinary function made of pipes and a sink.
 *
 * `pipeline{p0, ..., pn, sink}(args...)` runs @c p0, ..., @c pn in order on
 * @c args and hands their result to @c sink, an ordinary function that ends the
 * computation. It returns what the chain returns: the sink's answer, unless a
 * pipe changes it. It takes at least one pipe and a sink.
 *
 * @tparam Pipe The pipe; for several pipes, their compose.
 * @tparam Function The sink.
 *
 * Each stage given as an lvalue is held by reference, and each given as an
 * rvalue by value, as in compose.
 *
 * @code
 * auto handle = pipes::pipeline{
 *     decode{},
 *     validate{},
 *     submit{session},
 * };
 * const bool sent = handle(bytes);
 * @endcode
 */
template<typename Pipe, typename Function>
struct pipeline : public bind_continuation<Pipe, Function>
{};

/**
 * @brief Deduces a pipeline of one pipe and a sink.
 */
template<typename Pipe, typename Function>
pipeline(Pipe &&, Function &&) -> pipeline<Pipe, Function>;

/**
 * @brief Deduces a pipeline of several pipes, composed, and a sink.
 */
template<typename P0, typename P1, typename... Rest>
pipeline(P0 &&, P1 &&, Rest &&...)
    -> pipeline<
        typename drop_last_type<compose, P0, P1, Rest...>::type,
        typename last_type<P0, P1, Rest...>::type>;

}  // namespace pipes
