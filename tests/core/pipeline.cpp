#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>

namespace {

struct add
{
    constexpr auto operator()(auto &&k, int x, int y) const
    {
        return FWD(k)(x + y);
    }
};

struct add_one
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x + 1);
    }
};

struct square
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x * x);
    }
};

struct return_result
{
    constexpr int operator()(int x) const
    {
        return x;
    }
};

constexpr auto is_positive = [](int x) { return x > 0; };

}  // namespace

SCENARIO("Pipeline of pipes and a sink", "[pipes][core][pipeline]")
{
    GIVEN("A pipeline of one pipe and a sink")
    {
        constexpr auto f = pipes::pipeline{add{}, return_result{}};

        THEN("The sink receives what the pipe passes on")
        {
            STATIC_REQUIRE(f(2, 3) == 5);
        }
    }

    GIVEN("A pipeline of several pipes and a sink")
    {
        constexpr auto f = pipes::pipeline{
            add_one{},
            square{},
            return_result{},
        };

        THEN("The pipes run in the order they are written")
        {
            STATIC_REQUIRE(f(5) == 36);
        }
    }
}

SCENARIO(
    "The answer of a pipeline of strictly forward pipes is the answer of its "
    "sink",
    "[pipes][core][pipeline]")
{
    GIVEN("A pipeline whose sink answers bool")
    {
        constexpr auto f = pipes::pipeline{add_one{}, square{}, is_positive};

        THEN("The pipeline answers bool")
        {
            STATIC_REQUIRE(std::is_same_v<decltype(f(5)), bool>);
            STATIC_REQUIRE(f(5));
            STATIC_REQUIRE(!f(-1));
        }
    }
}

SCENARIO("Pipeline ownership of its stages", "[pipes][core][pipeline]")
{
    GIVEN("Two pipes as lvalues and a sink as an rvalue")
    {
        add_one first;
        square second;

        WHEN("A pipeline is built from them")
        {
            auto f = pipes::pipeline{first, second, return_result{}};

            THEN("It holds the lvalues by reference and the rvalue by value")
            {
                STATIC_REQUIRE(
                    std::is_same_v<
                        decltype(f),
                        pipes::pipeline<
                            pipes::compose<add_one &, square &>,
                            return_result>>);
                REQUIRE(f(2) == 9);
            }
        }
    }
}
