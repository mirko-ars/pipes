// The collaborators: describe names a failure by its type, without its
// namespaces, and the reject log records that name.
#include <catch2/catch_test_macros.hpp>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/failures.hpp"

namespace gateway::other {

// A failure type of another family, as the pipes formulation has: a tag with
// the same name as gateway::truncated.
struct truncated
{};

}  // namespace gateway::other

namespace {

struct outside_any_namespace
{};

}  // namespace

SCENARIO(
    "describe names a failure's type without its namespaces",
    "[gateway][domain][describe]")
{
    STATIC_REQUIRE(gateway::describe(gateway::truncated{0}) == "truncated");
    STATIC_REQUIRE(
        gateway::describe(gateway::other::truncated{}) == "truncated");
    STATIC_REQUIRE(
        gateway::describe(gateway::risk_breach{1, 2}) == "risk_breach");
    STATIC_REQUIRE(
        gateway::describe(outside_any_namespace{}) == "outside_any_namespace");
}

SCENARIO(
    "The reject log records a failure by its name",
    "[gateway][domain][reject_log]")
{
    GIVEN("A reject log")
    {
        gateway::reject_log log;

        WHEN("It records a failure object, then a tag with its payload")
        {
            log.rejected(gateway::malformed{3});
            const auto first = log.last;
            log.rejected(gateway::other::truncated{}, 4);

            THEN("It keeps the last name and counts both")
            {
                REQUIRE(first == "malformed");
                REQUIRE(log.last == "truncated");
                REQUIRE(log.rejections == 2);
            }
        }
    }
}
