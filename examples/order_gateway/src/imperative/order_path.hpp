// The imperative baseline. It is a template on its collaborators, so that the
// benchmark can run it against collaborators of its own; order_path runs it
// against those of domain/collaborators.hpp.
#pragma once

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway::imperative {

template<typename Collaborators>
struct basic_order_path
{
    const decltype(Collaborators::symbols) &symbols;
    const decltype(Collaborators::positions) &positions;
    decltype(Collaborators::ids) &ids;
    decltype(Collaborators::out) &out;
    decltype(Collaborators::log) &log;

    bool handle(byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            log.rejected(truncated{bytes.size()});
            return false;
        }
        const auto version = read_version(bytes);
        if (version != protocol_version) {
            log.rejected(bad_version{version});
            return false;
        }
        const auto body = bytes.subspan(header_size);

        if (body.size() != body_size) {
            log.rejected(malformed{body.size()});
            return false;
        }
        const auto symbol = read_symbol(body);
        const auto direction = read_side(body);
        auto price = read_price(body);
        const auto size = read_quantity(body);

        const auto entry = symbols.find(symbol);
        if (entry == symbols.end()) {
            log.rejected(unknown_symbol{symbol});
            return false;
        }
        const instrument &inst = entry->second;

        if (price % inst.tick_size != 0) {
            price = nearest_tick(price, inst.tick_size);
        }

        if (size % inst.lot_size != 0) {
            log.rejected(bad_lot_size{inst, size});
            return false;
        }

        const quantity exposure =
            positions.exposure_after(inst, direction, size);
        if (exposure > inst.position_limit) {
            log.rejected(risk_breach{exposure, inst.position_limit});
            return false;
        }

        const order_id id = ids.next();
        return out.write(build_wire_order(id, inst, direction, price, size));
    }
};

using order_path = basic_order_path<collaborators>;

}  // namespace gateway::imperative
