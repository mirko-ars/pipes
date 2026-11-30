// One input message for each way the order path can end, with what the order
// path should do with it, and a way to run any formulation on one of them
// against fresh collaborators.
#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway {

struct scenario
{
    std::string_view name;
    std::vector<std::byte> bytes;
    // What the order path rejects the message as; empty when it accepts it.
    std::string_view rejection;
};

inline std::vector<scenario> scenarios()
{
    const auto valid = make_message("ACME", side::buy, 50, 100);

    auto truncated = valid;
    truncated.resize(4);

    auto malformed = valid;
    malformed.push_back(std::byte{0});

    return {
        {
            "valid order",
            valid,
            "",
        },
        {
            "truncated",
            truncated,
            "truncated",
        },
        {
            "bad version",
            make_message("ACME", side::buy, 50, 100, protocol_version - 1),
            "bad_version",
        },
        {
            "malformed",
            malformed,
            "malformed",
        },
        {
            "unknown symbol",
            make_message("INITECH", side::buy, 50, 100),
            "unknown_symbol",
        },
        {
            "off tick",
            make_message("ACME", side::buy, 51, 100),
            "",
        },
        {
            "bad lot size",
            make_message("ACME", side::buy, 50, 150),
            "bad_lot_size",
        },
        {
            "risk breach",
            make_message("GLOBEX", side::buy, 10, 100),
            "risk_breach",
        },
    };
}

// What a formulation did with one message.
struct outcome
{
    bool accepted;
    std::string_view rejected_as;
    wire_buffer sent;

    friend bool operator==(const outcome &, const outcome &) = default;
};

template<typename OrderPath, auto Handle = &OrderPath::handle>
outcome run(byte_view bytes)
{
    auto c = make_collaborators();
    const auto path = connect<OrderPath>(c);
    const bool accepted = (path.*Handle)(bytes);
    return {accepted, c.log.last, c.out.last};
}

}  // namespace gateway
