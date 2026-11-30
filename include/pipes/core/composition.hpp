#pragma once

#include <pipes/core/bind.hpp>
#include <pipes/core/language.hpp>

namespace pipes {

template<typename PipeP, typename PipeQ>
struct compose_two
{
    PipeP p;
    PipeQ q;

    ALWAYS_INLINE
    constexpr auto operator()(this auto &&self, auto &&k, auto &&...args)
        RETURNS(                                  //
            FWD(self).p(                          //
                bind_first{FWD(self).q, FWD(k)},  //
                FWD(args)...))
};

/**
 * @brief The pipe that runs the given pipes one after another.
 *
 * `compose{p0, p1, ..., pn}` runs @c p0, then @c p1, ..., then @c pn: each
 * pipe's continuation is the rest of the composition, and the last pipe's is
 * the continuation the composition is called with. A composition is itself a
 * pipe, so it can be composed, extended or finished with a sink like any other,
 * and composition is associative.
 *
 * @tparam Pipe0 The first pipe.
 * @tparam Pipes The pipes after it, at least one.
 *
 * Each pipe given as an lvalue is deduced as a reference and held by reference,
 * and each pipe given as an rvalue is held by value.
 */
template<typename Pipe0, typename... Pipes>
struct compose : public compose_two<Pipe0, compose<Pipes...>>
{};

template<typename Pipe0, typename Pipe1>
struct compose<Pipe0, Pipe1> : public compose_two<Pipe0, Pipe1>
{};

template<typename... Pipes>
compose(Pipes &&...) -> compose<Pipes...>;

}  // namespace pipes
