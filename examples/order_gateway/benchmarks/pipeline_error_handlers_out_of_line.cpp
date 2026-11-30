// The order path as a PIPELINE of the library's pipes, with the composition
// transparent to the inliner through the library's ALWAYS_INLINE, and the error
// path kept out of it: the three error overloads of the sink are noinline.
// flatten does not inline a noinline function, so an error that ends the
// computation leaves the expected path through one call. The repair in
// round_to_tick stays in line, as part of the expected path.
//
// The stages are those of examples/order_gateway/src/piped, in its order; only
// the sink differs from its submit.
#include <string_view>

#include <pipes/core.hpp>
#include <pipes/error.hpp>

#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

static_assert(
    PIPES_ALWAYS_INLINE,
    "this variant measures the library inlined; build it without "
    "-DPIPES_ALWAYS_INLINE=0");

namespace FORMULATION_NAMESPACE {

namespace {

// gateway::piped::submit, with its error overloads out of line.
struct submit
{
    session &out;
    reject_log &log;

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

}  // namespace

bool handle(gateway::byte_view bytes)
{
    namespace piped = gateway::piped;

    auto handle_order = pipes::pipeline{
        piped::decode_header{},
        piped::decode_body{},
        piped::resolve_instrument{{}, dummies.symbols},
        piped::validate_price{},
        piped::round_to_tick{},
        piped::validate_quantity{},
        piped::check_risk{{}, dummies.positions},
        piped::assign_id{{}, dummies.ids},
        piped::encode{},
        submit{dummies.out, dummies.log},
    };

    return handle_order(bytes);
}

}  // namespace FORMULATION_NAMESPACE
