#include <string>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>

namespace {

struct halve
{
    auto operator()(auto &&k, int x) const
    {
        if (x % 2 == 0) {
            return FWD(k)(x / 2);
        }
        return FWD(k)(x / 2, x % 2);
    }
};

struct scale
{
    auto operator()(auto &&k, int half) const
    {
        return FWD(k)(2 * half);
    }
    auto operator()(auto &&k, int half, int remainder) const
    {
        return FWD(k)(2 * half, 2 * remainder);
    }
};

struct restore
{
    auto operator()(auto &&k, int half) const
    {
        return FWD(k)(2 * half);
    }
    auto operator()(auto &&k, int half, int remainder) const
    {
        return FWD(k)(2 * half + remainder);
    }
};

struct describe_result
{
    std::string operator()(int half) const
    {
        return std::to_string(half);
    }

    std::string operator()(int half, int remainder) const
    {
        return std::to_string(half) + " r " + std::to_string(remainder);
    }
};

struct not_a_digit
{
    char c;
};

struct parse_digit
{
    auto operator()(auto &&k, char c) const
    {
        if (c >= '0' && c <= '9') {
            return FWD(k)(c - '0');
        }
        return FWD(k)(not_a_digit{c});
    }
};

struct square
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x * x);
    }
    auto operator()(auto &&k, not_a_digit error) const
    {
        return FWD(k)(error);
    }
};

struct describe_value_or_error
{
    std::string operator()(int value) const
    {
        return std::to_string(value);
    }
    std::string operator()(not_a_digit error) const
    {
        return std::string{"not a digit: "} + error.c;
    }
};

}  // namespace

SCENARIO("A pipe may continue along one of two paths", "[pipes][core][routes]")
{
    GIVEN("A pipe that passes a remainder only for odd numbers")
    {
        auto f = pipes::pipeline{halve{}, describe_result{}};

        WHEN("It receives an even and an odd number")
        {
            const auto even = f(6);
            const auto odd = f(7);

            THEN("Each reaches the overload of the sink for its path")
            {
                REQUIRE(even == "3");
                REQUIRE(odd == "3 r 1");
            }
        }
    }
}

SCENARIO(
    "A stage after a branch handles every path with its own overload",
    "[pipes][core][routes]")
{
    GIVEN("A branching pipe followed by a stage with an overload per path")
    {
        auto f = pipes::pipeline{halve{}, scale{}, describe_result{}};

        WHEN("It receives an even and an odd number")
        {
            const auto even = f(6);
            const auto odd = f(7);

            THEN("The stage transforms each path with its own overload")
            {
                REQUIRE(even == "6");
                REQUIRE(odd == "6 r 2");
            }
        }
    }
}

SCENARIO("Paths that open may rejoin", "[pipes][core][routes]")
{
    GIVEN("A branching pipe followed by a stage that rejoins the paths")
    {
        auto round_trip =
            pipes::pipeline{halve{}, restore{}, [](int x) { return x; }};

        WHEN("It receives an even and an odd number")
        {
            const int even = round_trip(6);
            const int odd = round_trip(7);

            THEN("The sink receives each number back on one path")
            {
                REQUIRE(even == 6);
                REQUIRE(odd == 7);
            }
        }
    }
}

SCENARIO("An error travels its own path to the sink", "[pipes][core][routes]")
{
    GIVEN("A parser, a stage that forwards errors, and a sink")
    {
        auto parse_then_square =
            pipes::pipeline{parse_digit{}, square{}, describe_value_or_error{}};

        WHEN("It receives a digit and a character that is not a digit")
        {
            const auto digit = parse_then_square('7');
            const auto other = parse_then_square('x');

            THEN("The digit is squared and the error reaches the sink")
            {
                REQUIRE(digit == "49");
                REQUIRE(other == "not a digit: x");
            }
        }
    }
}
