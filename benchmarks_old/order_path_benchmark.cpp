// Chapter 6's order path written imperatively (§6.1.3), as a monadic chain
// (§6.2) and as a pipeline of pipes (§6.3) in three variants, timed on the same
// messages, one benchmark per formulation and outcome:
//
//   imperative                            6.1 imperative baseline.cpp
//   monadic_chain                         6.2 monadic chain.cpp
//   pipeline_library_inlining             6.3 pipeline (library-only
//   inlining).cpp pipeline_error_handlers_out_of_line   6.3 pipeline
//   (library-only inlining, error handlers out of line).cpp pipeline 6.3
//   pipeline.cpp
//
// Each file also compiles on its own, for Compiler Explorer. Here they are
// included unchanged, each into a namespace of its own so that all five can
// live in one program. The standard headers they include are included here
// first, which makes their own #include lines no-ops, and their main is
// renamed, because the benchmark library supplies one.
//
// Where code lands in memory changes its cost by a few cycles, with no
// instruction changed. benchmarks/cycles.py therefore builds this file several
// times with LAYOUT_SHIFT bytes of padding placed ahead of all its functions,
// which moves every one of them by that much, and averages over the layouts.

#ifdef LAYOUT_SHIFT
#define LAYOUT_STRING(x) #x
#define LAYOUT_EXPAND(x) LAYOUT_STRING(x)
asm(".pushsection .text.layout_shift,\"axR\",@progbits\n"
    "layout_shift_padding:\n"
    ".skip " LAYOUT_EXPAND(LAYOUT_SHIFT) ", 0xcc\n"
    ".popsection\n");
#endif

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include <benchmark/benchmark.h>

#define main formulation_main

namespace imperative {
#include "6.1 imperative baseline.cpp"
}

namespace monadic {
#include "6.2 monadic chain.cpp"
}

namespace piped_inlined {
#include "6.3 pipeline (library-only inlining).cpp"
}

namespace piped_handlers_out_of_line {
#include "6.3 pipeline (library-only inlining, error handlers out of line).cpp"
}

namespace piped {
#include "6.3 pipeline.cpp"
}

#undef main

namespace {

using entry_point = bool (*)(std::span<const std::byte>);

// A message, by default one that is accepted. The dummy collaborators of the
// formulation files reject the symbol UNLISTED, a price off a tick of 5, a
// quantity off a lot of 10, and a quantity above the position limit of
// 1'000'000.
struct message_spec
{
    std::size_t length = monadic::header_size + monadic::body_size;
    std::uint16_t version = monadic::protocol_version;
    std::string_view symbol = "ACMECORP";
    std::int64_t price = 100;
    std::int64_t size = 10;
    bool accepted = true;
};

struct message
{
    std::array<std::byte, monadic::header_size + monadic::body_size> bytes{};
    std::size_t length = 0;
};

// The layout that read_version, read_symbol, read_side, read_price and
// read_quantity read.
message make_message(const message_spec &spec)
{
    message m;
    m.length = spec.length;

    std::memcpy(m.bytes.data(), &spec.version, sizeof spec.version);

    std::byte *body = m.bytes.data() + monadic::header_size;
    std::memcpy(body, spec.symbol.data(), 8);
    body[8] = std::byte{0};  // side::buy
    std::memcpy(body + 9, &spec.price, sizeof spec.price);
    std::memcpy(body + 17, &spec.size, sizeof spec.size);
    return m;
}

void order_path(benchmark::State &state, entry_point handle, message_spec spec)
{
    const message m = make_message(spec);
    if (handle({m.bytes.data(), m.length}) != spec.accepted) {
        state.SkipWithError(
            "the message did not take the path the benchmark is named for");
        return;
    }

    for (auto _ : state) {
        // The compiler must assume the message changed, so no work on it leaves
        // the loop.
        std::span<const std::byte> bytes{m.bytes.data(), m.length};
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
     {.length = monadic::header_size + monadic::body_size - 1,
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
    {"imperative", imperative::gateway::handle},
    {"monadic_chain", monadic::gateway::handle},
    {"pipeline_library_inlining", piped_inlined::gateway::on_message},
    {"pipeline_error_handlers_out_of_line",
     piped_handlers_out_of_line::gateway::on_message},
    {"pipeline", piped::gateway::on_message},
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
