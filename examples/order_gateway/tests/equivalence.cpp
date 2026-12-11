// The formulations of the order path are equivalent: on every message, each
// does what the imperative baseline does. Each formulation is tested on its own
// in tests/<formulation>/order_path.cpp.
#include <catch2/catch_test_macros.hpp>

#include "examples/order_gateway/src/imperative/order_path.hpp"
#include "examples/order_gateway/src/monadic/order_path.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"
#include "examples/order_gateway/src/scenarios.hpp"

using namespace gateway;

SCENARIO("Equivalence of the formulations", "[gateway][formulations]")
{
    GIVEN("Every scenario of the order path")
    {
        WHEN("Each formulation handles each scenario")
        {
            THEN("Every formulation does what the imperative baseline does")
            {
                for (const auto &s : scenarios()) {
                    INFO(s.name);
                    const auto baseline =
                        run<imperative::basic_order_path<collaborators>>(
                            s.bytes);

                    REQUIRE(
                        run<monadic::basic_order_path<collaborators>>(
                            s.bytes) == baseline);
                    REQUIRE(
                        run<piped::basic_order_path<collaborators>>(s.bytes) ==
                        baseline);
                }
            }
        }
    }
}
