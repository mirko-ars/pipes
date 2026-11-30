// The allocation counter (allocations.hpp) sees allocations.
#include <cstddef>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "examples/order_gateway/tests/allocations.hpp"

SCENARIO("Allocation counter", "[gateway][allocations]")
{
    // Catch2 may allocate when it enters a section, so the counter is read
    // twice within one section.
    WHEN("A vector is allocated")
    {
        static std::vector<int> *escaped = nullptr;
        const std::size_t before = gateway::allocations();
        escaped = new std::vector<int>(16);
        const std::size_t after = gateway::allocations();
        delete escaped;

        THEN("The counter sees the vector and its buffer")
        {
            REQUIRE(after - before == 2);
        }
    }
}
