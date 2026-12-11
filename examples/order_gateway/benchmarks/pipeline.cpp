// The order path of examples/order_gateway as a PIPELINE of the library's
// pipes (src/piped), run against the opaque collaborators of
// opaque_collaborators.hpp on one message per call.
//
// Usage: pipeline <outcome> [iterations]
// The program builds the message named by <outcome>, checks that it takes the
// path it is named for, and hands it to the order path [iterations] times (1 by
// default). cycles.py runs it under perf with two iteration counts.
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
#include <cstdint>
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
    const gateway::piped::basic_order_path<opaque::collaborators> path{
        opaque::dummies};
    [[clang::always_inline]] return path.handle(bytes);
}

// A message, by default one that is accepted. The opaque collaborators reject
// the symbol UNLISTED, a price off a tick of 5, a quantity off a lot of 10, and
// a quantity above the position limit of 1'000'000.
struct message_spec
{
    std::size_t length = gateway::header_size + gateway::body_size;
    std::uint16_t version = gateway::protocol_version;
    std::string_view symbol = "ACMECORP";
    gateway::price_ticks price = 100;
    gateway::quantity size = 10;
    bool accepted = true;
};

// The message in the gateway's input format, cut or padded to the length the
// spec gives.
std::vector<std::byte> make_message(const message_spec &spec)
{
    auto bytes = gateway::make_message(
        spec.symbol, gateway::side::buy, spec.price, spec.size, spec.version);
    bytes.resize(spec.length);
    return bytes;
}

struct outcome
{
    std::string_view name;
    message_spec spec;
};

// In the order of the stages that decide them.
const outcome outcomes[] = {
    {"accepted", {}},
    {"truncated", {.length = 4, .accepted = false}},
    {"bad_version", {.version = 2, .accepted = false}},
    {"malformed",
     {.length = gateway::header_size + gateway::body_size - 1,
      .accepted = false}},
    {"unknown_symbol", {.symbol = "UNLISTED", .accepted = false}},
    {"off_tick_repaired", {.price = 101}},
    {"bad_lot_size", {.size = 7, .accepted = false}},
    {"risk_breach", {.size = 2'000'000, .accepted = false}},
};

int usage(std::string_view program)
{
    std::println(stderr, "usage: {} <outcome> [iterations]", program);
    std::print(stderr, "outcomes:");
    for (const auto &[name, spec] : outcomes) {
        std::print(stderr, " {}", name);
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

    const outcome *chosen = nullptr;
    for (const auto &o : outcomes) {
        if (o.name == argv[1]) {
            chosen = &o;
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

    const std::vector<std::byte> m = make_message(chosen->spec);
    if (handle(m) != chosen->spec.accepted) {
        std::println(
            stderr,
            "the message did not take the path the benchmark is named for");
        return 1;
    }

    for (long i = 0; i < iterations; ++i) {
        // The compiler must assume the message changed, so no work on it leaves
        // the loop.
        gateway::byte_view bytes{m};
        benchmark::DoNotOptimize(bytes);
        benchmark::DoNotOptimize(handle(bytes));
    }
}
