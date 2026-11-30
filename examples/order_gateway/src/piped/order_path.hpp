// The pipes formulation. Each stage rejects through the continuation and
// inherits forwards_rejections to pass on the rejections of the stages
// before it, including stage 5, which repairs one rejection and forwards the
// others.
//
// It is a template on its collaborators, so that the benchmark can run it
// against collaborators of its own; order_path runs it against those of
// domain/collaborators.hpp. A stage that holds a collaborator is a template on
// that collaborator's type.
#pragma once

#include <string_view>

#include <pipes/core.hpp>
#include <pipes/error.hpp>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway::piped {

// Errors. A rejection is a tag followed by the values that describe the
// failure.
struct bad_version : pipes::error_tag
{};
struct truncated : pipes::error_tag
{};
struct malformed : pipes::error_tag
{};
struct unknown_symbol : pipes::error_tag
{};
struct off_tick : pipes::error_tag
{};
struct bad_lot_size : pipes::error_tag
{};
struct risk_breach : pipes::error_tag
{};

// The stages. A stage derives from forwards_rejections, so its first
// initializer is the base's, written {}: resolve_instrument{{}, symbols}
// rather than resolve_instrument{symbols}.
struct decode_header : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(auto &&k, byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            return FWD(k)(truncated{}, bytes.size());
        }

        const auto version = read_version(bytes);
        if (version != protocol_version) {
            return FWD(k)(bad_version{}, version);
        }

        return FWD(k)(bytes.subspan(header_size));
    }
};

struct decode_body : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(auto &&k, byte_view body) const
    {
        if (body.size() != body_size) {
            return FWD(k)(malformed{}, body.size());
        }
        return FWD(k)(
            read_symbol(body),
            read_side(body),
            read_price(body),
            read_quantity(body));
    }
};

template<typename Symbols>
struct resolve_instrument : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    const Symbols &symbols;

    auto operator()(
        auto &&k,
        std::string_view symbol,
        side direction,
        price_ticks price,
        quantity size) const
    {
        const auto entry = symbols.find(symbol);
        if (entry == symbols.end()) {
            return FWD(k)(unknown_symbol{}, symbol);
        }
        return FWD(k)(entry->second, direction, price, size);
    }
};

struct validate_price : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        if (price % inst.tick_size != 0) {
            return FWD(k)(off_tick{}, inst, direction, price, size);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

struct validate_quantity : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        if (size % inst.lot_size != 0) {
            return FWD(k)(bad_lot_size{}, inst, size);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

template<typename Positions>
struct check_risk : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    const Positions &positions;

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        const quantity exposure =
            positions.exposure_after(inst, direction, size);
        if (exposure > inst.position_limit) {
            return FWD(k)(risk_breach{}, exposure, inst.position_limit);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

template<typename Ids>
struct assign_id : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    Ids &ids;

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(ids.next(), inst, direction, price, size);
    }
};

struct encode : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(
        auto &&k,
        order_id id,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(build_wire_order(id, inst, direction, price, size));
    }
};

// Stage 5: repair.
struct round_to_tick : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(inst, direction, price, size);
    }

    auto operator()(
        auto &&k,
        off_tick,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(
            inst, direction, nearest_tick(price, inst.tick_size), size);
    }
};

// The final step.
template<typename Session, typename Log>
struct submit
{
    Session &out;
    Log &log;

    bool operator()(const wire_buffer &buffer) const
    {
        return out.write(buffer);
    }

    bool operator()(unknown_symbol, std::string_view symbol) const
    {
        log.unknown(symbol);
        return false;
    }

    bool operator()(risk_breach, quantity exposure, quantity limit) const
    {
        log.breach(exposure, limit);
        return false;
    }

    bool operator()(pipes::rejection auto &&tag, auto &&...payload) const
    {
        log.rejected(FWD(tag), FWD(payload)...);
        return false;
    }
};

template<typename Collaborators>
struct basic_order_path
{
    const decltype(Collaborators::symbols) &symbols;
    const decltype(Collaborators::positions) &positions;
    decltype(Collaborators::ids) &ids;
    decltype(Collaborators::out) &out;
    decltype(Collaborators::log) &log;

    // The complete order path.
    bool handle(byte_view bytes) const
    {
        auto handle_order = pipes::pipeline{
            decode_header{},
            decode_body{},
            resolve_instrument{{}, symbols},
            validate_price{},
            round_to_tick{},
            validate_quantity{},
            check_risk{{}, positions},
            assign_id{{}, ids},
            encode{},
            submit{out, log},
        };

        return handle_order(bytes);
    }
};

using order_path = basic_order_path<collaborators>;

}  // namespace gateway::piped
