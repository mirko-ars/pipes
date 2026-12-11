// The imperative baseline. It is a template on its collaborators, so that the
// tests can run it against those of domain/collaborators.hpp and the benchmark
// against collaborators of its own.
#pragma once

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway::imperative {

template<typename Collaborators>
struct basic_order_path
{
    Collaborators &with;

    bool handle(byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            with.log.rejected(truncated{bytes.size()});
            return false;
        }
        const auto version = read_version(bytes);
        if (version != protocol_version) {
            with.log.rejected(bad_version{version});
            return false;
        }
        const auto body = bytes.subspan(header_size);

        if (body.size() != body_size) {
            with.log.rejected(malformed{body.size()});
            return false;
        }
        const auto symbol = read_symbol(body);
        const auto direction = read_side(body);
        auto price = read_price(body);
        const auto size = read_quantity(body);

        const auto entry = with.symbols.find(symbol);
        if (entry == with.symbols.end()) {
            with.log.rejected(unknown_symbol{symbol});
            return false;
        }
        const instrument &inst = entry->second;

        if (price % inst.tick_size != 0) {
            price = nearest_tick(price, inst.tick_size);
        }

        if (size % inst.lot_size != 0) {
            with.log.rejected(bad_lot_size{inst, size});
            return false;
        }

        const quantity exposure =
            with.positions.exposure_after(inst, direction, size);
        if (exposure > inst.position_limit) {
            with.log.rejected(risk_breach{exposure, inst.position_limit});
            return false;
        }

        const order_id id = with.ids.next();
        return with.out.write(
            build_wire_order(id, inst, direction, price, size));
    }
};

}  // namespace gateway::imperative
