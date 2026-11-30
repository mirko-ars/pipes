// The order path of examples/order_gateway written imperatively, as a monadic
// chain and as a pipeline of pipes in three variants, timed on the same
// messages, one benchmark per formulation and outcome. Each formulation is a
// file named after its benchmark suffix, which runs the gateway's formulation
// against the opaque collaborators of opaque_collaborators.hpp, except
// pipeline_library_inlining, which is pipeline.cpp built with the library's
// ALWAYS_INLINE on (the default):
//
//   imperative.cpp
//   monadic_chain.cpp
//   pipeline.cpp                              pipeline_library_inlining
//   pipeline_error_handlers_out_of_line.cpp
//   pipeline.cpp, -DPIPES_ALWAYS_INLINE=0     pipeline
//
// BUILD.bazel compiles each one as a translation unit of its own, with its
// collaborators in a namespace of its own, and links all five into this
// program. Here they are only called, through their entry points.
//
// Where code lands in memory changes its cost by a few cycles, with no
// instruction changed. cycles.py therefore builds this file several
// times with LAYOUT_SHIFT bytes of padding placed ahead of all its functions.
// This file's object is linked ahead of the formulations, so the padding moves
// every function of the benchmark by that much, and the script averages over
// the layouts.

#ifdef LAYOUT_SHIFT
#define LAYOUT_STRING(x) #x
#define LAYOUT_EXPAND(x) LAYOUT_STRING(x)
asm(".pushsection .text.layout_shift,\"axR\",@progbits\n"
    "layout_shift_padding:\n"
    ".skip " LAYOUT_EXPAND(LAYOUT_SHIFT) ", 0xcc\n"
    ".popsection\n");
#endif

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <benchmark/benchmark.h>

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"

// The entry points of the formulations, each in the namespace BUILD.bazel
// gives it.
namespace imperative {
bool handle(gateway::byte_view bytes);
}
namespace monadic {
bool handle(gateway::byte_view bytes);
}
namespace piped_inlined {
bool handle(gateway::byte_view bytes);
}
namespace piped_handlers_out_of_line {
bool handle(gateway::byte_view bytes);
}
namespace piped {
bool handle(gateway::byte_view bytes);
}

namespace {

using entry_point = bool (*)(gateway::byte_view);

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

void order_path(benchmark::State &state, entry_point handle, message_spec spec)
{
    const std::vector<std::byte> m = make_message(spec);
    if (handle(m) != spec.accepted) {
        state.SkipWithError(
            "the message did not take the path the benchmark is named for");
        return;
    }

    for (auto _ : state) {
        // The compiler must assume the message changed, so no work on it leaves
        // the loop.
        gateway::byte_view bytes{m};
        benchmark::DoNotOptimize(bytes);
        benchmark::DoNotOptimize(handle(bytes));
    }
}

struct outcome
{
    const char *name;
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

struct formulation
{
    const char *name;
    entry_point handle;
};

const formulation formulations[] = {
    {"imperative", imperative::handle},
    {"monadic_chain", monadic::handle},
    {"pipeline_library_inlining", piped_inlined::handle},
    {"pipeline_error_handlers_out_of_line", piped_handlers_out_of_line::handle},
    {"pipeline", piped::handle},
};

[[maybe_unused]] const bool registered = [] {
    for (const auto &[outcome_name, spec] : outcomes) {
        for (const auto &[formulation_name, handle] : formulations) {
            benchmark::RegisterBenchmark(
                std::string{outcome_name} + "/" + formulation_name,
                order_path,
                handle,
                spec);
        }
    }
    return true;
}();

}  // namespace
