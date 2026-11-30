#include <string>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/as_pipe.hpp>

namespace {

constexpr auto value = [](int x) { return x; };

int negate(int x)
{
    return -x;
}

}  // namespace

SCENARIO(
    "as_pipe passes the result of a function to the continuation",
    "[pipes][elementary][as_pipe]")
{
    static constexpr auto square = [](int x) { return x * x; };
    constexpr auto f = pipes::pipeline{pipes::as_pipe{square}, value};

    STATIC_REQUIRE(f(3) == 9);
}

SCENARIO("Lifting a free function", "[pipes][elementary][as_pipe]")
{
    GIVEN("A pipeline of a lifted free function")
    {
        auto f = pipes::pipeline{pipes::as_pipe{negate}, value};

        WHEN("It is called with 3")
        {
            const int result = f(3);

            THEN("The sink receives the result of the function")
            {
                REQUIRE(result == -3);
            }
        }
    }
}

SCENARIO("Lifted functions compose", "[pipes][elementary][as_pipe]")
{
    GIVEN("A pipeline of two lifted functions with different result types")
    {
        auto f = pipes::pipeline{
            pipes::as_pipe{[](int x) { return x + 1; }},
            pipes::as_pipe{[](int x) { return std::to_string(x); }},
            [](const std::string &s) { return s + "!"; },
        };

        WHEN("It is called with 41")
        {
            const auto result = f(41);

            THEN("Each function receives the result of the previous one")
            {
                REQUIRE(result == "42!");
            }
        }
    }
}
