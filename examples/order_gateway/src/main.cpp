// Every formulation of the order path is run on the same messages, and what
// each did is printed side by side.
#include <print>
#include <string_view>

#include "examples/order_gateway/src/imperative/order_path.hpp"
#include "examples/order_gateway/src/monadic/order_path.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"
#include "examples/order_gateway/src/scenarios.hpp"

using namespace gateway;

namespace {

void cell(std::string_view text)
{
    std::print("{:<16}", text);
}

void cell(const outcome &o)
{
    cell(o.accepted ? "accepted" : o.rejected_as);
}

}  // namespace

int main()
{
    cell("message");
    cell("imperative");
    cell("monadic");
    cell("pipes");
    std::println("");

    for (const auto &s : scenarios()) {
        cell(s.name);
        cell(run<imperative::basic_order_path<collaborators>>(s.bytes));
        cell(run<monadic::basic_order_path<collaborators>>(s.bytes));
        cell(run<piped::basic_order_path<collaborators>>(s.bytes));
        std::println("");
    }
}
