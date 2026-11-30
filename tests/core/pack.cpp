#include <tuple>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pack.hpp>

SCENARIO(
    "drop_last_type places all types but the last in a template",
    "[pipes][core][drop_last_type]")
{
    STATIC_REQUIRE(
        std::is_same_v<
            pipes::drop_last_type<std::tuple, int, char, double>::type,
            std::tuple<int, char>>);
    STATIC_REQUIRE(
        std::is_same_v<
            pipes::drop_last_type<std::tuple, int &, const char &&, double>::
                type,
            std::tuple<int &, const char &&>>);
    STATIC_REQUIRE(
        std::is_same_v<
            pipes::drop_last_type<std::tuple, int>::type,
            std::tuple<>>);
}

SCENARIO("last_type is the last type of a pack", "[pipes][core][last_type]")
{
    STATIC_REQUIRE(
        std::is_same_v<pipes::last_type<int, char, double>::type, double>);
    STATIC_REQUIRE(std::is_same_v<pipes::last_type<int>::type, int>);
    STATIC_REQUIRE(std::is_same_v<pipes::last_type<int, char &>::type, char &>);
}
