// The order path of examples/order_gateway as a PIPELINE of the library's
// pipes (src/piped), run against the opaque collaborators of
// opaque_collaborators.hpp on one message per call.
//
// Usage: pipeline <outcome> [iterations]
// The program builds the message named by <outcome> and hands it to the order
// path [iterations] times (1 by default). cycles.py runs it under perf with two
// iteration counts.
//
// BUILD.bazel builds this program twice. In pipeline the library's call
// operators carry ALWAYS_INLINE, its default: the composition is transparent
// to the inliner, with no annotation in the stages. pipeline_no_inline builds
// it with -DPIPES_ALWAYS_INLINE=0: the library without annotations, leaving
// every inlining decision to the compiler.
// Each is built again with RESULT_WORK rounds of work in the session and the
// log (pipeline_result_work, pipeline_no_inline_result_work): see
// opaque_collaborators.hpp.
//
// Where code lands in memory changes its cost by a few cycles, with no
// instruction changed. cycles.py therefore builds this file several times with
// LAYOUT_SHIFT bytes of padding placed ahead of all its functions, so the
// padding moves every function of the benchmark by that much, and the script
// averages over the layouts.

#ifdef LAYOUT_SHIFT
#define LAYOUT_STRING(x) #x
#define LAYOUT_EXPAND(x) LAYOUT_STRING(x)
asm(".pushsection .text.layout_shift,\"axR\",@progbits\n"
    "layout_shift_padding:\n"
    ".skip " LAYOUT_EXPAND(LAYOUT_SHIFT) ", 0xcc\n"
    ".popsection\n");
#endif

#include <charconv>
#include <cstddef>
#include <cstdio>
#include <print>
#include <string_view>
#include <system_error>
#include <vector>

#include <benchmark/benchmark.h>

#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

namespace {

// The entry point the loop of main calls once per message. It stays a call of
// its own, so that no work of one iteration merges with the loop or with the
// next. The order path's handle is put in line in it, so that no formulation
// pays for a call that the compiler's size thresholds would make for some and
// not for others.
[[gnu::noinline]] bool handle(gateway::byte_view bytes)
{
    using gateway::piped::basic_order_path;
    using opaque::collaborators;
    using opaque::dummies;

    const auto path = basic_order_path<collaborators>{dummies};
    [[clang::always_inline]] return path.handle(bytes);
}

struct scenario
{
    std::string_view name;
    std::vector<std::byte> bytes;
};

// One message per outcome, in the order of the stages that decide them. The
// opaque collaborators reject the symbol UNLISTED, a price off a tick of 5, a
// quantity off a lot of 10, and a quantity above the position limit of
// 1'000'000.
std::vector<scenario> scenarios()
{
    using gateway::msg;
    using gateway::side;

    const auto valid = msg("ACMECORP", side::buy, 100, 10);

    auto truncated = valid;
    truncated.resize(4);

    auto malformed = valid;
    malformed.pop_back();

    return {
        {"accepted", valid},
        {"truncated", truncated},
        {"bad_version", msg("ACMECORP", side::buy, 100, 10, 2)},
        {"malformed", malformed},
        {"unknown_symbol", msg("UNLISTED", side::buy, 100, 10)},
        {"off_tick_repaired", msg("ACMECORP", side::buy, 101, 10)},
        {"bad_lot_size", msg("ACMECORP", side::buy, 100, 7)},
        {"risk_breach", msg("ACMECORP", side::buy, 100, 2'000'000)},
    };
}

int usage(std::string_view program)
{
    std::println(stderr, "usage: {} <outcome> [iterations]", program);
    std::print(stderr, "outcomes:");
    for (const auto &s : scenarios()) {
        std::print(stderr, " {}", s.name);
    }
    std::println(stderr, "");
    return 2;
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        return usage(argv[0]);
    }

    const std::vector<scenario> all = scenarios();
    const scenario *chosen = nullptr;
    for (const auto &s : all) {
        if (s.name == argv[1]) {
            chosen = &s;
        }
    }
    if (chosen == nullptr) {
        return usage(argv[0]);
    }

    long iterations = 1;
    if (argc == 3) {
        const std::string_view count = argv[2];
        const auto [end, error] = std::from_chars(
            count.data(), count.data() + count.size(), iterations);
        if (error != std::errc{} || end != count.data() + count.size()) {
            return usage(argv[0]);
        }
    }

    const std::vector<std::byte> m = chosen->bytes;
    for (long i = 0; i < iterations; ++i) {
        // The compiler must assume the message changed, so no work on it leaves
        // the loop.
        gateway::byte_view bytes{m};
        benchmark::DoNotOptimize(bytes);
        benchmark::DoNotOptimize(handle(bytes));
    }
}
