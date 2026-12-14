// The order path of examples/order_gateway as a PIPELINE of the library's
// pipes, with the composition transparent to the inliner through the library's
// ALWAYS_INLINE, and the error path kept out of it: the three error overloads
// of the sink are noinline. flatten does not inline a noinline function, so an
// error that ends the computation leaves the expected path through one call.
// The repair in round_to_tick stays in line, as part of the expected path. It
// runs against the opaque collaborators of opaque_collaborators.hpp on one
// message per call.
//
// Usage: pipeline_error_handlers_out_of_line <outcome> [iterations]
// The program builds the message named by <outcome> and hands it to the order
// path [iterations] times (1 by default). cycles.py runs it under perf with two
// iteration counts.
//
// It measures the library inlined, so BUILD.bazel builds it only with the
// library's ALWAYS_INLINE on, its default: without and with RESULT_WORK rounds
// of work in the session and the log (pipeline_error_handlers_out_of_line,
// pipeline_error_handlers_out_of_line_result_work). See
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

#include <pipes/core.hpp>
#include <pipes/error.hpp>

#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

namespace {

// gateway::piped::submit, with its error overloads out of line.
template<typename Session, typename Log>
struct submit
{
    Session &out;
    Log &log;

    bool operator()(const gateway::wire_buffer &buffer) const
    {
        return out.write(buffer);
    }

    [[gnu::noinline]] bool
    operator()(gateway::piped::unknown_symbol, std::string_view symbol) const
    {
        log.unknown(symbol);
        return false;
    }

    [[gnu::noinline]] bool operator()(
        gateway::piped::risk_breach,
        gateway::quantity exposure,
        gateway::quantity limit) const
    {
        log.breach(exposure, limit);
        return false;
    }

    [[gnu::noinline]] bool
    operator()(pipes::rejection auto &&tag, auto &&...payload) const
    {
        log.rejected(FWD(tag), FWD(payload)...);
        return false;
    }
};

// The entry point the loop of main calls once per message. It stays a call of
// its own, so that no work of one iteration merges with the loop or with the
// next. The stages are those of src/piped, in its order; only the sink differs
// from its submit.
[[gnu::noinline]] bool handle(gateway::byte_view bytes)
{
    using gateway::piped::basic_order_path;
    using opaque::collaborators;
    using opaque::dummies;

    const auto path = basic_order_path<collaborators, submit>{dummies};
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
