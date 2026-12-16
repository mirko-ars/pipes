#include <type_traits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <pipes/structural/producer.hpp>

namespace {

struct add
{
    constexpr auto operator()(auto &&k, int x, int y) const
        RETURNS(FWD(k)(x + y))
};

struct return_result
{
    constexpr int operator()(int x) const
    {
        return x;
    }
};

constexpr auto both = [](auto &&k, int x, int y) RETURNS(FWD(k)(x, y));
constexpr auto one = [](auto &&k) RETURNS(FWD(k)(1));
constexpr auto two_and_three = [](auto &&k) RETURNS(FWD(k)(2, 3));
constexpr auto nothing = [](auto &&k) RETURNS(FWD(k)());

constexpr auto digits = [](auto... d) {
    int n = 0;
    ((n = n * 10 + d), ...);
    return n;
};

// A pipe without inputs that counts its calls.
struct counter
{
    int calls = 0;

    void operator()(auto &&k)
    {
        ++calls;
        FWD(k)(calls);
    }
};

}  // namespace

SCENARIO(
    "A producer is a pipe with all of its inputs fixed, called with its "
    "continuation alone",
    "[pipes][structural][producer]")
{
    STATIC_REQUIRE(pipes::producer{add{}, 2, 3}(return_result{}) == 5);
    STATIC_REQUIRE(pipes::producer{both, 1, 2}(digits) == 12);
    STATIC_REQUIRE(pipes::producer{one}(return_result{}) == 1);
}

SCENARIO(
    "A producer is callable only with a continuation that accepts what the "
    "pipe hands on",
    "[pipes][structural][producer]")
{
    using fixed = pipes::producer<add, int, int>;

    STATIC_REQUIRE(std::is_invocable_v<fixed, return_result>);
    STATIC_REQUIRE(!std::is_invocable_v<fixed, return_result, int>);
    STATIC_REQUIRE(
        !std::is_invocable_v<pipes::producer<add, int>, return_result>);
    STATIC_REQUIRE(!std::is_invocable_v<fixed, decltype([] {})>);
}

SCENARIO(
    "A producer holds an lvalue by reference and a temporary by value",
    "[pipes][structural][producer]")
{
    int x = 1;

    STATIC_REQUIRE(
        std::is_same_v<
            decltype(pipes::producer{both, x, 2}),
            pipes::producer<const decltype(both) &, int &, int>>);

    GIVEN("A producer of a pipe that counts its calls, given as an lvalue")
    {
        counter count;
        auto p = pipes::producer{count};

        WHEN("It is called twice")
        {
            p([](int) {});
            p([](int) {});

            THEN("The pipe itself counted both calls")
            {
                REQUIRE(count.calls == 2);
            }
        }
    }

    GIVEN("A producer with an input given as an lvalue")
    {
        auto p = pipes::producer{both, x, 2};

        WHEN("The lvalue changes before the call")
        {
            x = 5;

            THEN("The pipe receives the new value")
            {
                REQUIRE(p(digits) == 52);
            }
        }
    }
}

SCENARIO(
    "A join hands its continuation the values it receives, followed by the "
    "values of its producer",
    "[pipes][structural][join_produced]")
{
    STATIC_REQUIRE(pipes::join_produced{two_and_three}(digits, 1) == 123);
    STATIC_REQUIRE(pipes::join_produced{two_and_three}(digits) == 23);
    STATIC_REQUIRE(pipes::join_produced{nothing}(digits, 1) == 1);
}

SCENARIO(
    "Joined producers hand their continuation the values of every producer, "
    "in order",
    "[pipes][structural][join_producers]")
{
    STATIC_REQUIRE(pipes::join_producers{one, two_and_three}(digits) == 123);
    STATIC_REQUIRE(pipes::join_producers{two_and_three, one}(digits) == 231);
    STATIC_REQUIRE(
        pipes::join_producers{one, nothing, two_and_three}(digits) == 123);
    STATIC_REQUIRE(
        pipes::join_producers{
            pipes::producer{both, 1, 2},
            pipes::producer{add{}, 1, 2},
        }(digits) == 123);

    GIVEN("Producers that record the order in which they run")
    {
        std::vector<int> order;
        auto record = [&](int n) {
            return [&order, n](auto &&k) {
                order.push_back(n);
                return FWD(k)(n);
            };
        };

        WHEN("Their joins are called")
        {
            pipes::join_producers{record(1), record(2), record(3)}(
                [](int, int, int) {});

            THEN("They run in the order they are written")
            {
                REQUIRE(order == std::vector{1, 2, 3});
            }
        }
    }
}
