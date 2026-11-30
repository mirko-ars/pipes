#include <string>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/constant.hpp>

namespace {

constexpr auto value = [](int x) { return x; };

}  // namespace

SCENARIO("constant ignores its inputs", "[pipes][elementary][constant]")
{
    constexpr auto f = pipes::pipeline{pipes::constant{7}, value};

    STATIC_REQUIRE(f() == 7);
    STATIC_REQUIRE(f(1, 2, 3) == 7);
}

SCENARIO("Constant held by value", "[pipes][elementary][constant]")
{
    GIVEN("A constant built from an rvalue string")
    {
        auto f = pipes::pipeline{
            pipes::constant{std::string{"seven"}},
            [](std::string s) { return s; }};

        WHEN("The pipeline is called twice")
        {
            const auto first = f();
            const auto second = f();

            THEN("The string is not consumed by the first call")
            {
                REQUIRE(first == "seven");
                REQUIRE(second == "seven");
            }
        }
    }
}

SCENARIO("Constant built from an lvalue", "[pipes][elementary][constant]")
{
    GIVEN("A constant built from an lvalue")
    {
        int seven = 7;
        auto f = pipes::pipeline{pipes::constant{seven}, value};

        WHEN("The lvalue changes")
        {
            seven = 8;

            THEN("The constant passes the new value")
            {
                REQUIRE(f() == 8);
            }
        }
    }
}
