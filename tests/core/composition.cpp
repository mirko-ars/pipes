#include <catch2/catch_test_macros.hpp>

#include <pipes/core/composition.hpp>

namespace {

struct increment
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

struct twice
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(2 * x);
    }
};

constexpr auto value = [](int x) { return x; };

}  // namespace

SCENARIO(
    "compose_two passes the second pipe as the continuation of the first",
    "[pipes][core][compose_two]")
{
    STATIC_REQUIRE(pipes::compose_two<increment, square>{}(value, 5) == 36);
}

SCENARIO("Compose runs pipes in written order", "[pipes][core][compose]")
{
    GIVEN("A composition of increment and square, built from lvalues")
    {
        increment inc;
        square sq;
        auto increment_then_square = pipes::compose{inc, sq};

        WHEN("It is called with 5")
        {
            const int result = increment_then_square(value, 5);

            THEN("5 is incremented first and squared second")
            {
                REQUIRE(result == 36);
            }
        }
    }

    GIVEN("A composition of square and increment")
    {
        constexpr auto square_then_increment =
            pipes::compose{square{}, increment{}};

        THEN("5 is squared first and incremented second")
        {
            STATIC_REQUIRE(square_then_increment(value, 5) == 26);
        }
    }
}

SCENARIO("Compose accepts any number of pipes", "[pipes][core][compose]")
{
    STATIC_REQUIRE(
        pipes::compose{increment{}, square{}, twice{}}(value, 2) == 18);
    STATIC_REQUIRE(
        pipes::compose{increment{}, square{}, twice{}, increment{}}(value, 2) ==
        19);
}

SCENARIO("Composition is associative", "[pipes][core][compose]")
{
    GIVEN(
        "Increment, square and twice, grouped from the right and from the left")
    {
        constexpr auto right =
            pipes::compose{increment{}, pipes::compose{square{}, twice{}}};
        constexpr auto left =
            pipes::compose{pipes::compose{increment{}, square{}}, twice{}};

        THEN("Both groupings give the same result for every input")
        {
            for (int x : {-3, 0, 1, 7}) {
                REQUIRE(right(value, x) == left(value, x));
            }
        }
    }
}
