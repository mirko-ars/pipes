#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/identity.hpp>

namespace {

struct add
{
    constexpr auto operator()(auto &&k, int x, int y) const
    {
        return FWD(k)(x + y);
    }
};

constexpr auto value = [](int x) { return x; };

int may_throw(int x)
{
    return x;
}
int cannot_throw(int x) noexcept
{
    return x;
}

}  // namespace

SCENARIO("identity is the unit of composition", "[pipes][elementary][identity]")
{
    constexpr auto direct = pipes::pipeline{add{}, value};
    constexpr auto padded =
        pipes::pipeline{pipes::identity{}, add{}, pipes::identity{}, value};

    STATIC_REQUIRE(direct(2, 3) == 5);
    STATIC_REQUIRE(padded(2, 3) == direct(2, 3));
}

SCENARIO("Identity does not copy", "[pipes][elementary][identity]")
{
    GIVEN("A pipeline of identity and a sink that takes a move-only value")
    {
        auto f = pipes::pipeline{
            pipes::identity{}, [](std::unique_ptr<int> p) { return *p; }};

        WHEN("It receives a move-only value")
        {
            const int result = f(std::make_unique<int>(7));

            THEN("The sink receives it")
            {
                REQUIRE(result == 7);
            }
        }
    }
}

SCENARIO(
    "identity is noexcept exactly when its continuation is",
    "[pipes][elementary][identity]")
{
    STATIC_REQUIRE(!noexcept(pipes::identity{}(may_throw, 1)));
    STATIC_REQUIRE(noexcept(pipes::identity{}(cannot_throw, 1)));
    REQUIRE(
        pipes::identity{}(may_throw, 1) == pipes::identity{}(cannot_throw, 1));
}
