#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/bind.hpp>

namespace {

struct add
{
    constexpr auto operator()(auto &&k, int x, int y) const
    {
        return FWD(k)(x + y);
    }
};

struct return_result
{
    constexpr int operator()(int x) const
    {
        return x;
    }
};

}  // namespace

SCENARIO("Bind first argument", "[pipes][core][bind_first]")
{
    GIVEN("A binary function with its first argument bound to 3")
    {
        auto binary_function = [](int a, int b) { return a + b; };
        auto unary_function = pipes::bind_first{binary_function, 3};

        WHEN("It is called with 2")
        {
            const int result = unary_function(2);

            THEN("The function receives 3 and 2")
            {
                REQUIRE(result == 5);
            }
        }
    }
}

SCENARIO(
    "bind_continuation turns a pipe into an ordinary function",
    "[pipes][core][bind_continuation]")
{
    STATIC_REQUIRE(pipes::bind_continuation{add{}, return_result{}}(2, 3) == 5);
}

SCENARIO("bind_continuation is bind_first", "[pipes][core][bind_continuation]")
{
    STATIC_REQUIRE(
        std::is_same_v<
            pipes::bind_continuation<add, return_result>,
            pipes::bind_first<add, return_result>>);
    STATIC_REQUIRE(
        std::is_same_v<
            decltype(pipes::bind_continuation{add{}, return_result{}}),
            pipes::bind_first<add, return_result>>);
}

SCENARIO(
    "bind_front fixes any number of leading arguments, in order",
    "[pipes][core][bind_front]")
{
    constexpr auto ternary = [](int a, int b, int c) {
        return a * 100 + b * 10 + c;
    };

    STATIC_REQUIRE(pipes::bind_front{ternary}(1, 2, 3) == 123);
    STATIC_REQUIRE(pipes::bind_front{ternary, 1}(2, 3) == 123);
    STATIC_REQUIRE(pipes::bind_front{ternary, 1, 2}(3) == 123);
    STATIC_REQUIRE(pipes::bind_front{ternary, 1, 2, 3}() == 123);
}

SCENARIO(
    "bind_front holds an lvalue by reference and a temporary by value",
    "[pipes][core][bind_front]")
{
    auto f = [](int a, int b) { return a + b; };
    int x = 1;

    STATIC_REQUIRE(
        std::is_same_v<
            decltype(pipes::bind_front{f, x, 2}),
            pipes::bind_front<decltype(f) &, int &, int>>);

    GIVEN("A function with an lvalue bound")
    {
        auto g = pipes::bind_front{f, x};

        WHEN("The lvalue changes before the call")
        {
            x = 10;

            THEN("The function receives the new value")
            {
                REQUIRE(g(2) == 12);
            }
        }
    }
}

SCENARIO(
    "bind_front is callable only when the function accepts the arguments",
    "[pipes][core][bind_front]")
{
    using binary = decltype([](int a, int b) { return a + b; });

    STATIC_REQUIRE(std::is_invocable_v<pipes::bind_front<binary, int>, int>);
    STATIC_REQUIRE(!std::is_invocable_v<pipes::bind_front<binary, int>>);
    STATIC_REQUIRE(
        !std::is_invocable_v<pipes::bind_front<binary, int, int>, int>);
}
