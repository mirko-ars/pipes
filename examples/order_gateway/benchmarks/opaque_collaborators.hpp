// The collaborators the benchmark runs every formulation against, in place of
// those of src/domain/collaborators.hpp. They do no more than lets every path
// of the order path be taken: an order is rejected for the symbol UNLISTED, a
// price off a tick of 5, a quantity off a lot of 10, or a quantity above the
// position limit of 1'000'000.
//
// Their functions are defined in opaque_collaborators.cpp, a translation unit
// of its own. The build has no link-time optimization, so the compiler cannot
// look into them while it compiles a formulation, and each stays a real call in
// the chain, as the collaborators of a real gateway, in libraries of their own,
// would.
//
// The session and the log are where a result is handled. Each does RESULT_WORK
// rounds of constant work in line, standing in for what a real one does with a
// result, and then calls out of line. BUILD.bazel sets it for the _result_work
// programs; the default, 0, adds nothing. A round is a dependent multiply-add,
// a few cycles.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

#ifndef RESULT_WORK
#define RESULT_WORK 0
#endif

namespace opaque {

inline void result_work()
{
    std::uint64_t x = 0;
    for (int i = 0; i < RESULT_WORK; ++i) {
        x = x * 31 + static_cast<std::uint64_t>(i);
        asm volatile("" : "+r"(x));
    }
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
    // A failure, or a rejection tag and its payload, goes to the overload of
    // record for its type.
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
    void record(
        gateway::piped::risk_breach,
        gateway::quantity,
        gateway::quantity) const;
};

// What a formulation's basic_order_path refers to, as it refers to those of
// src/domain/collaborators.hpp.
struct collaborators
{
    symbol_table symbols;
    position_book positions;
    id_generator ids;
    session out;
    reject_log log;
};

// The collaborators every formulation runs against.
extern collaborators dummies;

}  // namespace opaque
