// ============================================================================
//  Pipes with a chosen cost  --  experiment harness
//
//  Every pipe below carries a cost written where the pipe is written:
//
//      pipeline{pipe<1, 100>{}, pipe<2, 150>{}, ..., sink<9, 100>{}}
//
//  The number is a count of machine instructions the optimizer is not allowed
//  to remove. A pipe is otherwise the identity pipe wearing a
//  multiply -- phi and rho do not depend on the cost -- so any two spellings
//  of the pipeline compute the same answer and their assembly is directly
//  comparable. Edit the numbers, recompile, read the assembly.
//
//  Nothing in this copy of the library is annotated. always_inline / flatten
//  on compose_two and bind_continuation force the chain flat regardless of
//  size and would make this experiment measure nothing. The library itself
//  carries them by default (ALWAYS_INLINE in include/pipes/core/language.hpp);
//  this copy matches the library built with -DPIPES_ALWAYS_INLINE=0.
//
//  Compile: -std=c++23 -O2   (deducing this: GCC 14+ / Clang 18+)
//
//  No flag sets a cost. Flags are only for watching what the inliner then does
//  with it:
//    clang  -Rpass=inline -Rpass-missed=inline -Rpass-analysis=inline-cost
//           -mllvm -inline-threshold=N            (225 at -O2; lower = sharper)
//    gcc    -fopt-info-inline-all
//           --param max-inline-insns-auto=N --param max-inline-insns-single=N
// ============================================================================
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#if 0
#define ALWAYS_INLINE [[gnu::always_inline, gnu::flatten]]
#else
#define ALWAYS_INLINE
#endif

// ---- language helpers --------------------------------------------------
#define FWD(x) static_cast<decltype(x) &&>(x)

#define RETURNS(expr)                        \
    noexcept(noexcept(expr))->decltype(expr) \
    {                                        \
        return expr;                         \
    }

// ---- bind_first --------------------------------------------------------
template<typename Function, typename FirstArg>
struct bind_first
{
    Function f;
    FirstArg x;

    ALWAYS_INLINE
    auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).f(FWD(self).x, FWD(args)...));
};

template<typename Function, typename FirstArg>
bind_first(Function &&, FirstArg &&) -> bind_first<Function, FirstArg>;

// ---- compose_two -------------------------------------------------------
template<typename PipeP, typename PipeQ>
struct compose_two
{
    PipeP p;
    PipeQ q;

    ALWAYS_INLINE
    auto operator()(this auto &&self, auto &&cont, auto &&...args)
        RETURNS(FWD(self).p(bind_first{FWD(self).q, FWD(cont)}, FWD(args)...));
};

// ---- compose -----------------------------------------------------------
template<typename Pipe0, typename... Pipes>
struct compose : public compose_two<Pipe0, compose<Pipes...>>
{};

template<typename Pipe0, typename Pipe1>
struct compose<Pipe0, Pipe1> : public compose_two<Pipe0, Pipe1>
{};

template<typename... Pipes>
compose(Pipes &&...) -> compose<Pipes...>;

// ---- pipeline ----------------------------------------------------------
template<typename Pipe, typename Function>
struct bind_continuation
{
    Pipe p;
    Function f;

    ALWAYS_INLINE
    auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).p(FWD(self).f, FWD(args)...));
};

template<
    template<typename...> typename Container,
    typename TTuple,
    typename Indices>
struct drop_last_type_impl;

template<
    template<typename...> typename Container,
    typename TTuple,
    std::size_t... I>
struct drop_last_type_impl<Container, TTuple, std::index_sequence<I...>>
{
    using type = Container<std::tuple_element_t<I, TTuple>...>;
};

template<template<typename...> typename Container, typename... Ts>
struct drop_last_type
{
    static constexpr std::size_t n = sizeof...(Ts);
    static constexpr std::size_t head_size = n > 0 ? n - 1 : 0;

    using type = typename drop_last_type_impl<
        Container,
        std::tuple<Ts...>,
        std::make_index_sequence<head_size>>::type;
};

template<typename... T>
struct last_type
{
    using type = typename decltype((std::type_identity<T>{}, ...))::type;
};

template<typename Pipe, typename Function>
struct pipeline : public bind_continuation<Pipe, Function>
{};

template<typename Pipe, typename Function>
pipeline(Pipe &&, Function &&) -> pipeline<Pipe, Function>;

template<typename A, typename B, typename... Rest>
pipeline(A &&, B &&, Rest &&...) -> pipeline<
    typename drop_last_type<compose, A, B, Rest...>::type,
    typename last_type<A, B, Rest...>::type>;

// ============================================================================
//  What one unit of cost is
// ============================================================================
//  The ballast must survive every pass that runs before the inliner decides,
//  so it has to be both unfoldable and observable. One unit is one arithmetic
//  operation against a constant that fits in a 32-bit immediate, and the two
//  kinds alternate: an exclusive-or does not commute with an addition, so no
//  two neighbours fold into one, and every unit stays exactly one instruction.
//  The volatile cell at the ends stops the whole chain from being dropped as
//  dead. Measured with clang -O2: cost N in a pipe of its own compiles to
//  N + 8 instructions, linear from N = 1 to N = 5000.
//
//  Inline asm would be the obvious ballast and is the wrong choice: LLVM's
//  cost model charges 0 per asm instruction by default
//  (-inline-asm-instr-cost), so a clang build would see no weight at all.
//
//  Reading the assembly. The constant is not arbitrary: it spells out where
//  the instruction came from, in decimal,
//
//      Id * 1'000'000  +  phase * 100'000  +  unit
//
//  with phase 1 forward, 2 backward, 5 rejecting. So
//
//      add  rcx, 7100004
//      xor  rcx, 7100005
//
//  is units 4 and 5 of the forward phase of the pipe whose Id is 7, and
//  2500000 is the first unit of the rejecting arm of pipe 2. Give every pipe
//  in the pipeline a distinct Id and no instruction is anonymous.
//
//  Two things to expect when reading. Unit 0 of a pipe usually appears as a
//  pair, because the compiler fuses the volatile load with the first addition:
//
//      mov  qword ptr [rcx], rax     the previous pipe stores its cell
//      mov  eax, 1100000             pipe 1 begins here
//      add  rax, qword ptr [rcx]
//      xor  rax, 1100001
//
//  The number is still in plain sight, and the store-load pair is a reliable
//  marker of the seam between two pipes. And number the pipes from 1: an Id of
//  0 contributes no leading digits, so its units read as 100094 rather than
//  0100094.

inline constexpr std::size_t id_scale = 1'000'000;
inline constexpr std::size_t phase_scale = 100'000;
inline constexpr std::size_t forward_phase = 1;
inline constexpr std::size_t backward_phase = 2;
inline constexpr std::size_t reject_phase = 3;

inline volatile std::uint64_t ballast_cell = 0;

template<std::size_t Id, std::size_t Phase, std::size_t Unit>
[[gnu::always_inline]] inline std::uint64_t ballast_step(std::uint64_t x)
{
    constexpr std::uint64_t k = Id * id_scale + Phase * phase_scale + Unit;

    if constexpr (Unit % 2 == 0) {
        return x + k;
    }
    else {
        return x ^ k;
    }
}

template<std::size_t Id, std::size_t Phase, std::size_t First, std::size_t... I>
[[gnu::always_inline]] inline std::uint64_t
ballast_chunk(std::uint64_t x, std::index_sequence<I...>)
{
    ((x = ballast_step<Id, Phase, First + I>(x)), ...);
    return x;
}

//  Chunked, because a fold expression may not exceed the compiler's expression
//  nesting limit (256 in clang) and a cost of a few thousand is a fair thing
//  to ask for.
template<
    std::size_t Id,
    std::size_t Phase,
    std::size_t N,
    std::size_t First = 0>
[[gnu::always_inline]] inline std::uint64_t ballast(std::uint64_t x)
{
    constexpr std::size_t chunk = 64;

    static_assert(
        Id < 2'000,
        "id too large: the constant would no longer fit a 32-bit "
        "immediate and one unit would stop being one instruction");
    static_assert(
        N < phase_scale,
        "cost too large: the unit number would run into the next phase");

    if constexpr (N > chunk) {
        return ballast<Id, Phase, N - chunk, First + chunk>(
            ballast_chunk<Id, Phase, First>(
                x, std::make_index_sequence<chunk>{}));
    }
    else {
        return ballast_chunk<Id, Phase, First>(
            x, std::make_index_sequence<N>{});
    }
}

// ============================================================================
//  Pipes that cost what you say they cost
// ============================================================================
//  Every one takes an Id, which only makes the type distinct so that two pipes
//  of equal cost are still two pipes, and a cost in instructions.
//
//  pipe<Id, N>              N instructions on the forward phase, before the
//                           call to the continuation
//  back_pipe<Id, N>         N instructions on the backward phase, on the
//                           return path, which also keeps the frame alive
//                           across that call
//  opaque_pipe<Id, N>       the limit case, a pipe of infinite cost.
//                           Everything downstream is its continuation, so
//                           forbidding the inliner leaves the whole tail of
//                           the pipeline behind one call. As written, only the
//                           rejection overload is noinline; uncomment the
//                           attribute above the other one to bar both paths.
//  fallible_pipe<Id, A, R>  either continues at cost A or emits a rejection at
//                           cost R, so the pipeline carries a sum from there on
//  sink<Id, N>              the sink: an ordinary function, not a pipe, with
//                           one overload per summand

//  A value the compiler cannot fold, so the branch in fallible_pipe stays a
//  branch and both arms are compiled.
volatile extern int branch_input;
inline volatile std::uint64_t reject_ballast_cell = 0;
struct rejection
{};

template<std::size_t Id, std::size_t AcceptCost, std::size_t RejectCost>
struct fallible_pipe
{
    decltype(auto) operator()(auto &&k, std::int64_t x) const
    {
        if (branch_input > 4) {
            ballast_cell = ballast<Id, forward_phase, AcceptCost>(ballast_cell);
            return FWD(k)(x * 3 + 1);
        }
        else {
            reject_ballast_cell =
                ballast<Id, reject_phase, RejectCost>(reject_ballast_cell);
            return FWD(k)(rejection{}, x * 3 + 1);
        }
    }
};

template<std::size_t Id, std::size_t Cost>
struct pipe
{
    decltype(auto) operator()(auto &&k, std::int64_t x) const
    {
        ballast_cell = ballast<Id, forward_phase, Cost>(ballast_cell);
        return FWD(k)(x * 3 + 1);
    }
    decltype(auto) operator()(auto &&k, rejection r, std::int64_t x) const
    {
        return FWD(k)(r, x);
    }
};

template<std::size_t Id, std::size_t Cost>
struct back_pipe
{
    decltype(auto) operator()(auto &&k, std::int64_t x) const
    {
        //  Naming the answer materialises it, so a backward cost is never
        //  quite free even at one instruction. Compare back_pipe against
        //  back_pipe, not against pipe.
        decltype(auto) answer = FWD(k)(x * 3 + 1);
        ballast_cell = ballast<Id, backward_phase, Cost>(ballast_cell);
        return answer;
    }

    decltype(auto) operator()(auto &&k, rejection r, std::int64_t x) const
    {
        return FWD(k)(r, x);
    }
};

template<std::size_t Id, std::size_t Cost>
struct opaque_pipe
{
    // [[gnu::noinline]]
    decltype(auto) operator()(auto &&k, std::int64_t x) const
    {
        ballast_cell = ballast<Id, forward_phase, Cost>(ballast_cell);
        return FWD(k)(x * 3 + 1);
    }

    [[gnu::noinline]]
    decltype(auto) operator()(auto &&k, rejection r, std::int64_t x) const
    {
        ballast_cell = ballast<Id, reject_phase, Cost>(ballast_cell);
        return FWD(k)(r, x * 3 + 1);
    }
};

template<std::size_t Id, std::size_t Cost>
struct sink
{
    // [[gnu::noinline]]
    std::int64_t operator()(std::int64_t x) const
    {
        ballast_cell = ballast<Id, forward_phase, Cost>(ballast_cell);
        return x;
    }
    [[gnu::noinline]]
    std::int64_t operator()(rejection, std::int64_t x) const
    {
        ballast_cell = ballast<Id, reject_phase, Cost>(ballast_cell);
        return x;
    }
};

// ============================================================================
//  The pipeline. This is the line to edit.
// ============================================================================
std::int64_t run(std::int64_t x)
{
    auto handle = pipeline{
        fallible_pipe<330, 80, 80>{},
        pipe<10, 20>{},
        pipe<20, 20>{},
        pipe<30, 20>{},
        pipe<40, 20>{},
        pipe<50, 20>{},
        pipe<60, 20>{},
        pipe<70, 20>{},
        pipe<80, 20>{},
        pipe<90, 20>{},
        pipe<100, 20>{},
        pipe<110, 20>{},
        pipe<120, 20>{},
        pipe<130, 20>{},
        pipe<140, 20>{},
        pipe<150, 20>{},
        pipe<160, 20>{},
        pipe<170, 20>{},
        pipe<180, 20>{},
        pipe<190, 20>{},
        opaque_pipe<200, 80>{},
        sink<210, 80>{},
    };

    return handle(x);
}

// ============================================================================
//  A note on what the positions mean
//
//  The pipeline nests inwards: run calls the first pipe, which calls its
//  continuation -- the composition of everything after it -- and so on down to
//  the sink. The last pipe is the innermost function, the first pipe the
//  outermost. Both GCC's IPA inliner and LLVM's CGSCC inliner work bottom-up
//  over that call graph, so by the time the inliner asks whether to fold the
//  composition at level i into level i-1, that body already contains every
//  pipe after i.
//
//  A pipe is therefore weighed once for itself and once more at every level
//  above it, which is the reason to expect the position of a cost to matter at
//  all. It does not follow that late is always worse: what the inliner does
//  depends on where the accumulated size of each level falls relative to the
//  threshold, and the answer moves with the rest of the costs and with
//  -inline-threshold. That is the thing to measure rather than assume.
//
//  A pipeline of all zeros makes the one interesting cost the only thing being
//  weighed, and the position washes out almost entirely. Give the other pipes
//  a baseline so the rest of the chain is not free before reading anything
//  into a sweep.
// ============================================================================
