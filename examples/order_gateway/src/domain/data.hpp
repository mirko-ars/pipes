// The order path, a computation with many stages: the data it works on, which
// every formulation of it shares.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace gateway {

using byte_view = std::span<const std::byte>;
using price_ticks = std::int64_t;
using quantity = std::int64_t;
using order_id = std::uint64_t;

enum class side
{
    buy,
    sell
};

// A side as one byte, as the input format carries it, and back.
inline std::byte side_to_byte(side s)
{
    return static_cast<std::byte>(s);
}

inline side side_from_byte(std::byte b)
{
    return static_cast<side>(std::to_integer<int>(b));
}

struct instrument
{
    std::uint32_t id;
    price_ticks tick_size;
    quantity lot_size;
    quantity position_limit;
};

// The price an off-tick order is moved to by stage 5, in every formulation.
inline price_ticks nearest_tick(price_ticks price, price_ticks tick_size)
{
    return (price + tick_size / 2) / tick_size * tick_size;
}

}  // namespace gateway
