// The monadic formulation, with recovery by or_else as stage 5. It is a
// template on its collaborators, so that the benchmark can run it against
// collaborators of its own; order_path runs it against those of
// domain/collaborators.hpp. A stage that holds a collaborator is a template on
// that collaborator's type.
#pragma once

#include <expected>
#include <string_view>
#include <utility>
#include <variant>

#include <pipes/core/language.hpp>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway::monadic {

// One error type for the whole chain.
using reject = std::variant<
    truncated,
    bad_version,
    malformed,
    unknown_symbol,
    off_tick,
    bad_lot_size,
    risk_breach>;

// The packages a one-value return forces into existence.
struct raw_order
{
    std::string_view symbol;
    side direction;
    price_ticks price;
    quantity size;
};

struct resolved_order
{
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};

// The stages.
struct decode_header
{
    std::expected<byte_view, reject> operator()(byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            return std::unexpected{truncated{bytes.size()}};
        }

        const auto version = read_version(bytes);
        if (version != protocol_version) {
            return std::unexpected{bad_version{version}};
        }

        return bytes.subspan(header_size);
    }
};

struct decode_body
{
    std::expected<raw_order, reject> operator()(byte_view body) const
    {
        if (body.size() != body_size) {
            return std::unexpected{malformed{body.size()}};
        }
        return raw_order{
            read_symbol(body),
            read_side(body),
            read_price(body),
            read_quantity(body)};
    }
};

template<typename Symbols>
struct resolve_instrument
{
    const Symbols &symbols;

    std::expected<resolved_order, reject> operator()(raw_order order) const
    {
        const auto entry = symbols.find(order.symbol);
        if (entry == symbols.end()) {
            return std::unexpected{unknown_symbol{order.symbol}};
        }
        return resolved_order{
            entry->second, order.direction, order.price, order.size};
    }
};

struct validate_price
{
    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        if (order.price % order.inst.tick_size != 0) {
            return std::unexpected{
                off_tick{order.inst, order.direction, order.price, order.size}};
        }
        return order;
    }
};

struct validate_quantity
{
    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        if (order.size % order.inst.lot_size != 0) {
            return std::unexpected{bad_lot_size{order.inst, order.size}};
        }
        return order;
    }
};

template<typename Positions>
struct check_risk
{
    const Positions &positions;

    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        const quantity exposure =
            positions.exposure_after(order.inst, order.direction, order.size);
        if (exposure > order.inst.position_limit) {
            return std::unexpected{
                risk_breach{exposure, order.inst.position_limit}};
        }
        return order;
    }
};

struct accepted_order
{
    order_id id;
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};

template<typename Ids>
struct assign_id
{
    Ids &ids;

    accepted_order operator()(resolved_order order) const
    {
        return accepted_order{
            ids.next(), order.inst, order.direction, order.price, order.size};
    }
};

struct encode
{
    wire_buffer operator()(accepted_order order) const
    {
        return build_wire_order(
            order.id, order.inst, order.direction, order.price, order.size);
    }
};

// Stage 5: recovery.
struct round_to_tick
{
    std::expected<resolved_order, reject> operator()(reject r) const
    {
        if (const auto *tick = std::get_if<off_tick>(&r)) {
            return resolved_order{
                tick->inst,
                tick->direction,
                nearest_tick(tick->price, tick->inst.tick_size),
                tick->size};
        }
        return std::unexpected{std::move(r)};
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

    // The chain.
    bool handle(byte_view bytes) const
    {
        const auto result = decode_header{}(bytes)
                                .and_then(decode_body{})
                                .and_then(resolve_instrument{symbols})
                                .and_then(validate_price{})
                                .or_else(round_to_tick{})
                                .and_then(validate_quantity{})
                                .and_then(check_risk{positions})
                                .transform(assign_id{ids})
                                .transform(encode{});

        if (!result) {
            std::visit([&](auto &&r) { log.rejected(FWD(r)); }, result.error());
            return false;
        }
        return out.write(*result);
    }
};

using order_path = basic_order_path<collaborators>;

}  // namespace gateway::monadic
