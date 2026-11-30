// The failure types, as the imperative and the monadic formulations use them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "examples/order_gateway/src/domain/data.hpp"

namespace gateway {

struct truncated
{
    std::size_t size;
};

struct bad_version
{
    std::uint16_t version;
};

struct malformed
{
    std::size_t offset;
};

struct unknown_symbol
{
    std::string_view symbol;
};

struct off_tick
{
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};

struct bad_lot_size
{
    const instrument &inst;
    quantity size;
};

struct risk_breach
{
    quantity exposure;
    quantity limit;
};

}  // namespace gateway
