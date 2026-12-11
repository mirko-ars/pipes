// The imperative formulation of the order path, on its own: it handles every
// message as expected, repairs an off-tick price, and allocates nothing.
#include <catch2/catch_test_macros.hpp>

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/input_format.hpp"
#include "examples/order_gateway/src/imperative/order_path.hpp"
#include "examples/order_gateway/src/scenarios.hpp"
#include "examples/order_gateway/tests/allocations.hpp"

using namespace gateway;

SCENARIO(
    "The imperative formulation handles every message", "[gateway][imperative]")
{
    GIVEN("Every scenario of the order path")
    {
        WHEN("The formulation handles each")
        {
            THEN(
                "It accepts the valid and the off-tick order and names every "
                "rejection")
            {
                for (const auto &s : scenarios()) {
                    INFO(s.name);
                    const auto o =
                        run<imperative::basic_order_path<collaborators>>(
                            s.bytes);

                    REQUIRE(o.accepted == s.rejection.empty());
                    REQUIRE(o.rejected_as == s.rejection);
                }
            }
        }
    }
}

SCENARIO(
    "The imperative formulation repairs an off-tick price",
    "[gateway][imperative]")
{
    GIVEN("An order whose price is off the tick, and the same order on it")
    {
        const auto off_tick = make_message("ACME", side::buy, 51, 100);
        const auto on_tick = make_message("ACME", side::buy, 50, 100);

        WHEN("The formulation handles both")
        {
            const auto repaired =
                run<imperative::basic_order_path<collaborators>>(off_tick);
            const auto expected =
                run<imperative::basic_order_path<collaborators>>(on_tick);

            THEN("It accepts the first at the nearest tick, as the second")
            {
                REQUIRE(expected.accepted);
                REQUIRE(repaired == expected);
            }
        }
    }
}

SCENARIO(
    "The imperative formulation allocates nothing",
    "[gateway][imperative][allocations]")
{
    GIVEN("Every scenario of the order path")
    {
        WHEN("The formulation handles each")
        {
            THEN("It allocates nothing")
            {
                for (const auto &s : scenarios()) {
                    INFO(s.name);
                    REQUIRE(
                        allocations_while_handling<
                            imperative::basic_order_path<collaborators>>(
                            s.bytes) == 0);
                }
            }
        }
    }
}
