// The collaborators the benchmark runs every formulation against, in place of
// those of src/domain/collaborators.hpp. They do no more than lets every path
// of the order path be taken: an order is rejected for the symbol UNLISTED, a
// price off a tick of 5, a quantity off a lot of 10, or a quantity above the
// position limit of 1'000'000. Each one stays a real call in the chain: DUMMY
// keeps it from being inlined, and the empty asm statements keep the compiler
// from deducing what it returns, or that it has no effect.
//
// This file is included by each formulation file, and BUILD.bazel compiles each
// formulation file as a translation unit of its own, naming in
// FORMULATION_NAMESPACE a namespace of its own for these collaborators. That
// lets the five formulations share one program although ALWAYS_INLINE is chosen
// per translation unit: pipeline_library_inlining and pipeline compile
// pipeline.cpp with the library's annotations on and off. The two see different
// definitions of the library's templates, but every instantiation involves a
// type of its own namespace, so the linker never merges an annotated and an
// unannotated copy.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

#if defined(__clang__)
#define DUMMY [[gnu::noinline]]
#else
#define DUMMY [[gnu::noipa]]
#endif

// The session and the log are where a result is handled. Each does RESULT_WORK
// rounds of constant work in line, standing in for what a real one does with a
// result, and then calls out of line. BUILD.bazel sets it for
// :order_path_result_work; the default, 0, adds nothing. A round is a dependent
// multiply-add, a few cycles.
#ifndef RESULT_WORK
#define RESULT_WORK 0
#endif

namespace FORMULATION_NAMESPACE {

inline void result_work()
{
    std::uint64_t x = 0;
    for (int i = 0; i < RESULT_WORK; ++i) {
        x = x * 31 + static_cast<std::uint64_t>(i);
        asm volatile("" : "+r"(x));
    }
}

template<typename T>
T opaque(T value)
{
    asm volatile("" : "+r"(value));
    return value;
}

// find() and end() as on a map from symbol to instrument
struct symbol_table
{
    using entry = std::pair<std::string_view, gateway::instrument>;
    const entry *find(std::string_view) const;
    const entry *end() const;
};

struct position_book
{
    gateway::quantity exposure_after(
        const gateway::instrument &, gateway::side, gateway::quantity) const;
};

struct id_generator
{
    gateway::order_id next();
};

struct session
{
    bool write(const gateway::wire_buffer &buffer)
    {
        result_work();
        return send(buffer);
    }
    bool send(const gateway::wire_buffer &);
};

// The imperative and the monadic formulations reject with a failure object;
// the pipes formulation with a rejection tag followed by its payload, and
// through unknown() and breach() for the two rejections its sink names.
// off_tick is repaired by stage 5 and never reaches the log of the pipes
// formulation.
struct reject_log
{
    void rejected(const auto &failure, const auto &...payload) const
    {
        result_work();
        record(failure, payload...);
    }
    void unknown(std::string_view symbol) const
    {
        result_work();
        record(gateway::piped::unknown_symbol{}, symbol);
    }
    void breach(gateway::quantity exposure, gateway::quantity limit) const
    {
        result_work();
        record(gateway::piped::risk_breach{}, exposure, limit);
    }

    void record(gateway::truncated) const;
    void record(gateway::bad_version) const;
    void record(gateway::malformed) const;
    void record(gateway::unknown_symbol) const;
    void record(gateway::off_tick) const;
    void record(gateway::bad_lot_size) const;
    void record(gateway::risk_breach) const;

    void record(gateway::piped::bad_version, std::uint16_t) const;
    void record(gateway::piped::truncated, std::size_t) const;
    void record(gateway::piped::malformed, std::size_t) const;
    void record(
        gateway::piped::bad_lot_size,
        const gateway::instrument &,
        gateway::quantity) const;
    void record(gateway::piped::unknown_symbol, std::string_view) const;
    void
    record(gateway::piped::risk_breach, gateway::quantity, gateway::quantity)
        const;
};

// The members gateway::connect hands to a formulation.
struct collaborators
{
    symbol_table symbols;
    position_book positions;
    id_generator ids;
    session out;
    reject_log log;
};

collaborators dummies;

// every symbol but UNLISTED resolves to this one instrument
const symbol_table::entry any_symbol{
    "ANY", gateway::instrument{1, 5, 10, 1'000'000}};

DUMMY const symbol_table::entry *
symbol_table::find(std::string_view symbol) const
{
    return opaque(symbol == "UNLISTED" ? &any_symbol + 1 : &any_symbol);
}

DUMMY const symbol_table::entry *symbol_table::end() const
{
    return opaque(&any_symbol + 1);
}

DUMMY gateway::quantity position_book::exposure_after(
    const gateway::instrument &, gateway::side, gateway::quantity size) const
{
    return opaque(size);
}

DUMMY gateway::order_id id_generator::next()
{
    return opaque(gateway::order_id{1});
}

DUMMY bool session::send(const gateway::wire_buffer &)
{
    return opaque(true);
}

DUMMY void reject_log::record(gateway::truncated) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::bad_version) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::malformed) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::unknown_symbol) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::off_tick) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::bad_lot_size) const
{
    asm volatile("");
}
DUMMY void reject_log::record(gateway::risk_breach) const
{
    asm volatile("");
}

DUMMY void
reject_log::record(gateway::piped::bad_version, std::uint16_t) const
{
    asm volatile("");
}
DUMMY void
reject_log::record(gateway::piped::truncated, std::size_t) const
{
    asm volatile("");
}
DUMMY void
reject_log::record(gateway::piped::malformed, std::size_t) const
{
    asm volatile("");
}
DUMMY void reject_log::record(
    gateway::piped::bad_lot_size,
    const gateway::instrument &,
    gateway::quantity) const
{
    asm volatile("");
}
DUMMY void
reject_log::record(gateway::piped::unknown_symbol, std::string_view) const
{
    asm volatile("");
}
DUMMY void reject_log::record(
    gateway::piped::risk_breach, gateway::quantity, gateway::quantity) const
{
    asm volatile("");
}

}  // namespace FORMULATION_NAMESPACE
