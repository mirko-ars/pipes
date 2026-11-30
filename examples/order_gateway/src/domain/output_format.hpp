// The output format: the wire order the order path sends. It is written into a
// fixed buffer, so encoding allocates nothing.
#pragma once

#include <array>
#include <cstddef>
#include <cstring>

#include "examples/order_gateway/src/domain/data.hpp"

namespace gateway {

struct wire_buffer
{
    std::array<std::byte, 64> bytes{};
    std::size_t size = 0;

    friend bool operator==(const wire_buffer &, const wire_buffer &) = default;
};

inline wire_buffer build_wire_order(
    order_id id,
    const instrument &inst,
    side direction,
    price_ticks price,
    quantity size)
{
    wire_buffer buffer;
    const auto append = [&buffer](const auto &value) {
        std::memcpy(buffer.bytes.data() + buffer.size, &value, sizeof value);
        buffer.size += sizeof value;
    };

    append(id);
    append(inst.id);
    append(direction);
    append(price);
    append(size);
    return buffer;
}

}  // namespace gateway
