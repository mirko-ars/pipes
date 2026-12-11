// The input format of an order message, the smallest one that serves: where
// each field is, how to read it, and how to build a message.
//   header: protocol version (2 bytes), reserved (6 bytes)
//   body:   symbol (8 bytes, NUL-padded), side (1 byte), price (8 bytes),
//   quantity (8 bytes)
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "examples/order_gateway/src/domain/data.hpp"

namespace gateway {

inline constexpr std::size_t header_size = 8;
inline constexpr std::size_t body_size = 25;
inline constexpr std::size_t symbol_size = 8;
inline constexpr std::uint16_t protocol_version = 3;

namespace detail {

template<typename T>
T read_at(byte_view bytes, std::size_t offset)
{
    T value{};
    std::memcpy(&value, bytes.data() + offset, sizeof value);
    return value;
}

}  // namespace detail

inline std::uint16_t read_version(byte_view bytes)
{
    return detail::read_at<std::uint16_t>(bytes, 0);
}

// A symbol as the message carries it: cut or NUL-padded to symbol_size bytes.
// A symbol table keys its instruments by padded symbols, so that read_symbol
// need not look for where a symbol ends.
inline std::string pad_symbol(std::string_view symbol)
{
    std::string padded(symbol.substr(0, symbol_size));
    padded.resize(symbol_size, '\0');
    return padded;
}

// The symbol with its padding: see pad_symbol.
inline std::string_view read_symbol(byte_view body)
{
    return {reinterpret_cast<const char *>(body.data()), symbol_size};
}

inline side read_side(byte_view body)
{
    return side_from_byte(body[symbol_size]);
}

inline price_ticks read_price(byte_view body)
{
    return detail::read_at<price_ticks>(body, symbol_size + 1);
}

inline quantity read_quantity(byte_view body)
{
    return detail::read_at<quantity>(
        body, symbol_size + 1 + sizeof(price_ticks));
}

// Builds an input message, for the examples and the tests.
inline std::vector<std::byte> make_message(
    std::string_view symbol,
    side direction,
    price_ticks price,
    quantity size,
    std::uint16_t version = protocol_version)
{
    std::vector<std::byte> bytes(header_size + body_size);
    std::byte *const body = bytes.data() + header_size;

    std::memcpy(bytes.data(), &version, sizeof version);
    std::memcpy(body, pad_symbol(symbol).data(), symbol_size);
    body[symbol_size] = side_to_byte(direction);
    std::memcpy(body + symbol_size + 1, &price, sizeof price);
    std::memcpy(body + symbol_size + 1 + sizeof price, &size, sizeof size);
    return bytes;
}

}  // namespace gateway
