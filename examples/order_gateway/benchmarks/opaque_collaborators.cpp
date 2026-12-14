// The opaque collaborators' functions, out of sight of every formulation: see
// opaque_collaborators.hpp.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

namespace opaque {

collaborators dummies;

namespace {

// every symbol but UNLISTED resolves to this one instrument
const symbol_table::entry any_symbol{
    "ANY",
    gateway::instrument{1, 5, 10, 1'000'000},
};

}  // namespace

const symbol_table::entry *symbol_table::find(std::string_view symbol) const
{
    return symbol == "UNLISTED" ? end() : &any_symbol;
}

const symbol_table::entry *symbol_table::end() const
{
    return &any_symbol + 1;
}

gateway::quantity position_book::exposure_after(
    const gateway::instrument &, gateway::side, gateway::quantity size) const
{
    return size;
}

gateway::order_id id_generator::next()
{
    return 1;
}

bool session::send(const gateway::wire_buffer &)
{
    return true;
}

void reject_log::record(gateway::truncated) const {}
void reject_log::record(gateway::bad_version) const {}
void reject_log::record(gateway::malformed) const {}
void reject_log::record(gateway::unknown_symbol) const {}
void reject_log::record(gateway::off_tick) const {}
void reject_log::record(gateway::bad_lot_size) const {}
void reject_log::record(gateway::risk_breach) const {}

void reject_log::record(gateway::piped::bad_version, std::uint16_t) const {}
void reject_log::record(gateway::piped::truncated, std::size_t) const {}
void reject_log::record(gateway::piped::malformed, std::size_t) const {}
void reject_log::record(
    gateway::piped::bad_lot_size,
    const gateway::instrument &,
    gateway::quantity) const
{}
void reject_log::record(gateway::piped::unknown_symbol, std::string_view) const
{}
void reject_log::record(
    gateway::piped::risk_breach, gateway::quantity, gateway::quantity) const
{}

}  // namespace opaque
