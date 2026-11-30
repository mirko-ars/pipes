#include <tuple>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

namespace {

constexpr auto collect = [](auto... xs) { return std::tuple{xs...}; };

}  // namespace

SCENARIO(
    "select passes the arguments at the given positions, in the given order",
    "[pipes][elementary][select]")
{
    constexpr auto f = pipes::pipeline{pipes::select<0, 2>{}, collect};
    constexpr auto g = pipes::pipeline{pipes::select<1, 0>{}, collect};
    constexpr auto h = pipes::pipeline{pipes::select<0, 0>{}, collect};

    STATIC_REQUIRE(f(1, 2, 3) == std::tuple{1, 3});
    STATIC_REQUIRE(g(1, 2) == std::tuple{2, 1});
    STATIC_REQUIRE(h(1, 2) == std::tuple{1, 1});
}

SCENARIO(
    "drop_first, take_first and drop_all",
    "[pipes][elementary][drop_first][take_first][drop_all]")
{
    constexpr auto f = pipes::pipeline{pipes::drop_first{}, collect};
    constexpr auto g = pipes::pipeline{pipes::take_first{}, collect};
    constexpr auto h = pipes::pipeline{pipes::drop_all{}, collect};

    STATIC_REQUIRE(f(1, 2, 3) == std::tuple{2, 3});
    STATIC_REQUIRE(g(1, 2, 3) == std::tuple{1});
    STATIC_REQUIRE(h(1, 2, 3) == std::tuple{});
}

SCENARIO(
    "reverse passes the arguments in reverse order",
    "[pipes][elementary][reverse]")
{
    constexpr auto f = pipes::pipeline{pipes::reverse{}, collect};

    STATIC_REQUIRE(f(1, 2, 3) == std::tuple{3, 2, 1});
    STATIC_REQUIRE(f(1) == std::tuple{1});
    STATIC_REQUIRE(f() == std::tuple{});
}
