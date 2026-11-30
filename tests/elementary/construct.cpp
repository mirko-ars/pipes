#include <array>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/construct.hpp>

namespace {

struct point
{
    int x;
    int y;
};

constexpr auto as_digits = [](int a, int b) { return 10 * a + b; };

constexpr auto may_throw = [](int, int) { return 0; };
constexpr auto cannot_throw = [](int, int) noexcept { return 0; };

}  // namespace

SCENARIO(
    "construct packs its arguments into one value",
    "[pipes][elementary][construct]")
{
    constexpr auto f = pipes::pipeline{
        pipes::construct<point>{},
        [](point p) { return p.x + p.y; },
    };

    STATIC_REQUIRE(f(2, 3) == 5);
}

SCENARIO(
    "decompose unpacks one value into its elements",
    "[pipes][elementary][decompose]")
{
    constexpr auto f = pipes::pipeline{pipes::decompose{}, as_digits};

    STATIC_REQUIRE(f(std::pair{1, 2}) == 12);
    STATIC_REQUIRE(f(std::tuple{3, 4}) == 34);
    STATIC_REQUIRE(f(std::array{5, 6}) == 56);
}

SCENARIO(
    "decompose drops out of overload resolution when the call is invalid",
    "[pipes][elementary][decompose]")
{
    using continuation = decltype(as_digits);

    STATIC_REQUIRE(
        std::is_invocable_v<
            pipes::decompose,
            continuation,
            std::pair<int, int>>);
    STATIC_REQUIRE(!std::is_invocable_v<
                   pipes::decompose,
                   continuation,
                   std::tuple<int, int, int>>);
    STATIC_REQUIRE(!std::is_invocable_v<pipes::decompose, continuation, int>);
}

SCENARIO(
    "decompose propagates noexcept from the continuation",
    "[pipes][elementary][decompose]")
{
    constexpr std::pair<int, int> two{1, 2};

    STATIC_REQUIRE(!noexcept(pipes::decompose{}(may_throw, two)));
    STATIC_REQUIRE(noexcept(pipes::decompose{}(cannot_throw, two)));
}

SCENARIO(
    "construct followed by decompose is the identity for tuple-like types",
    "[pipes][elementary][construct][decompose]")
{
    constexpr auto round_trip = pipes::pipeline{
        pipes::construct<std::pair<int, int>>{}, pipes::decompose{}, as_digits};

    STATIC_REQUIRE(round_trip(1, 2) == as_digits(1, 2));
}

SCENARIO(
    "construct and decompose pass move-only values through",
    "[pipes][elementary][construct][decompose]")
{
    GIVEN(
        "A pipeline that builds a pair holding a unique_ptr and takes it apart")
    {
        auto f = pipes::pipeline{
            pipes::construct<std::pair<std::unique_ptr<int>, int>>{},
            pipes::decompose{},
            [](std::unique_ptr<int> p, int x) { return *p + x; },
        };

        WHEN("It is called with a unique_ptr")
        {
            const int result = f(std::make_unique<int>(40), 2);

            THEN("The unique_ptr is moved through both pipes to the sink")
            {
                REQUIRE(result == 42);
            }
        }
    }
}
