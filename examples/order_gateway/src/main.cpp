// Every formulation of the order path is run on one message for each way the
// order path can end, and what each did is printed side by side.
#include <cstddef>
#include <expected>
#include <print>
#include <string_view>
#include <vector>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/imperative/order_path.hpp"
#include "examples/order_gateway/src/monadic/order_path.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

using namespace gateway;

namespace {

struct scenario
{
    std::string_view name;
    std::vector<std::byte> bytes;
};

// One message for each way the order path can end.
std::vector<scenario> scenarios()
{
    const auto valid = msg("ACME", side::buy, 50, 100);

    auto truncated = valid;
    truncated.resize(4);

    auto malformed = valid;
    malformed.push_back(std::byte{0});

    return {
        {"valid order", valid},
        {"truncated", truncated},
        {"bad version", msg("ACME", side::buy, 50, 100, protocol_version - 1)},
        {"malformed", malformed},
        {"unknown symbol", msg("INITECH", side::buy, 50, 100)},
        {"off tick", msg("ACME", side::buy, 51, 100)},
        {"bad lot size", msg("ACME", side::buy, 50, 150)},
        {"risk breach", msg("GLOBEX", side::buy, 10, 100)},
    };
}

// What a formulation does with bytes, against fresh collaborators: it accepts
// the order, or rejects it as the failure the reject log names.
template<typename OrderPath>
std::expected<void, std::string_view> run(byte_view bytes)
{
    // Two instruments and one open position.
    collaborators c;
    c.symbols.emplace(pad_symbol("ACME"), instrument{1, 25, 100, 10'000});
    c.symbols.emplace(pad_symbol("GLOBEX"), instrument{2, 5, 10, 500});
    c.positions.positions[2] = 450;

    const OrderPath path{c};
    if (path.handle(bytes)) {
        return {};
    }
    return std::unexpected(c.log.last);
}

}  // namespace

int main()
{
    std::println(
        "{:<16}{:<16}{:<16}{:<16}",
        "message",
        "imperative",
        "monadic",
        "pipes");

    for (const auto &s : scenarios()) {
        const std::expected<void, std::string_view> results[] = {
            run<imperative::basic_order_path<collaborators>>(s.bytes),
            run<monadic::basic_order_path<collaborators>>(s.bytes),
            run<piped::basic_order_path<collaborators>>(s.bytes),
        };

        std::print("{:<16}", s.name);
        for (const auto &o : results) {
            const std::string_view did = o.has_value() ? "accepted" : o.error();
            std::print("{:<16}", did);
        }
        std::println("");
    }
}
