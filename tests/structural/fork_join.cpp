#include <concepts>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/structural/fork_join.hpp>

namespace {

constexpr auto mid = [](auto &&k, int bid, int ask)  //
    RETURNS(FWD(k)((bid + ask) / 2));
constexpr auto spread = [](auto &&k, int bid, int ask)  //
    RETURNS(FWD(k)(ask - bid));
constexpr auto both = [](auto &&k, int bid, int ask)  //
    RETURNS(FWD(k)(bid, ask));
constexpr auto nothing = [](auto &&k, int, int)  //
    RETURNS(FWD(k)());

struct print_two
{
    void operator()(int, int) const {}
};

struct print_three
{
    void operator()(int, int, int) const {}
};

// A branch that counts its calls and hands on the bid.
struct counter
{
    int calls = 0;

    void operator()(auto &&k, int bid, int)
    {
        ++calls;
        FWD(k)(bid);
    }
};

}  // namespace

SCENARIO(
    "A fork-join hands its continuation the outputs of every branch, in the "
    "order of the branches",
    "[pipes][structural][fork_join]")
{
    GIVEN("A fork-join of the mid and the spread of a quote")
    {
        std::vector<int> received;
        auto f = pipes::pipeline{
            pipes::fork_join{mid, spread},
            [&](int m, int s) { received = {m, s}; },
        };

        WHEN("It receives a bid and an ask")
        {
            f(100, 104);

            THEN("The continuation receives the mid, then the spread")
            {
                REQUIRE(received == std::vector{102, 4});
            }
        }
    }

    GIVEN("A fork-join of three branches")
    {
        std::vector<int> received;
        auto f = pipes::pipeline{
            pipes::fork_join{spread, mid, both},
            [&](int s, int m, int b, int a) { received = {s, m, b, a}; },
        };

        WHEN("It receives a bid and an ask")
        {
            f(100, 104);

            THEN("The continuation receives every output, in branch order")
            {
                REQUIRE(received == std::vector{4, 102, 100, 104});
            }
        }
    }

    GIVEN("A fork-join whose first branch hands on nothing")
    {
        std::vector<int> received;
        auto f = pipes::pipeline{
            pipes::fork_join{nothing, spread},
            [&](int s) { received = {s}; },
        };

        WHEN("It receives a bid and an ask")
        {
            f(100, 104);

            THEN("The continuation receives the second branch's output alone")
            {
                REQUIRE(received == std::vector{4});
            }
        }
    }
}

SCENARIO(
    "A fork-join returns what its continuation returns when its branches pass "
    "the answer back unchanged",
    "[pipes][structural][fork_join]")
{
    constexpr auto digits = [](int a, int b) { return a * 10 + b; };
    using fork = pipes::fork_join<decltype(mid), decltype(spread)>;

    STATIC_REQUIRE(pipes::fork_join{mid, spread}(digits, 4, 6) == 52);
    STATIC_REQUIRE(std::is_same_v<
                   std::invoke_result_t<fork, int &(*)(int, int), int, int>,
                   int &>);
    STATIC_REQUIRE(std::is_same_v<
                   std::invoke_result_t<fork, int && (*)(int, int), int, int>,
                   int &&>);
    STATIC_REQUIRE(
        std::is_void_v<std::invoke_result_t<fork, print_two, int, int>>);
}

SCENARIO(
    "The branches of a fork-join transform the answer from the last branch to "
    "the first",
    "[pipes][structural][fork_join]")
{
    constexpr auto times_ten = [](auto &&k, int x) RETURNS(FWD(k)(x) * 10);
    constexpr auto plus_one = [](auto &&k, int x) RETURNS(FWD(k)(x) + 1);
    constexpr auto seven = [](auto...) { return 7; };

    STATIC_REQUIRE(pipes::fork_join{times_ten, plus_one}(seven, 0) == 80);
    STATIC_REQUIRE(pipes::fork_join{plus_one, times_ten}(seven, 0) == 71);
    STATIC_REQUIRE(
        pipes::fork_join{times_ten, plus_one, times_ten}(seven, 0) == 710);
}

SCENARIO(
    "The continuation of a fork-join runs inside every branch",
    "[pipes][structural][fork_join]")
{
    GIVEN("Branches that record their forward and their backward phase")
    {
        std::vector<std::string> events;
        auto branch = [&](std::string_view name) {
            return [&events, name](auto &&k, int x) {
                events.emplace_back(std::string{name} + " in");
                FWD(k)(x);
                events.emplace_back(std::string{name} + " out");
            };
        };
        auto f = pipes::pipeline{
            pipes::fork_join{branch("p"), branch("q")},
            [&](int, int) { events.emplace_back("k"); },
        };

        WHEN("It is called")
        {
            f(1);

            THEN("The branches finish after the continuation, last one first")
            {
                REQUIRE(
                    events ==
                    std::vector<std::string>{
                        "p in", "q in", "k", "q out", "p out"});
            }
        }
    }
}

SCENARIO(
    "A branch that calls its continuation several times runs the rest of the "
    "chain each time",
    "[pipes][structural][fork_join]")
{
    GIVEN("A fork-join of two branches that each hand on two values in turn")
    {
        auto each_of = [](int a, int b) {
            return [a, b](auto &&k) {
                k(a);
                k(b);
            };
        };
        std::vector<int> received;
        auto f = pipes::pipeline{
            pipes::fork_join{each_of(1, 2), each_of(30, 40)},
            [&](int x, int y) { received.push_back(x + y); },
        };

        WHEN("It is called")
        {
            f();

            THEN("The continuation receives every pair")
            {
                REQUIRE(received == std::vector{31, 41, 32, 42});
            }
        }
    }
}

SCENARIO(
    "The branches receive the arguments as const lvalues",
    "[pipes][structural][fork_join]")
{
    auto by_value = [](auto &&k, std::unique_ptr<int> p) RETURNS(FWD(k)(*p));
    auto by_mutable_reference =
        [](auto &&k, std::unique_ptr<int> &p) RETURNS(FWD(k)(*p));
    auto by_const_reference =
        [](auto &&k, const std::unique_ptr<int> &p) RETURNS(FWD(k)(*p));
    using sink = decltype([](int, int) {});

    STATIC_REQUIRE(std::is_invocable_v<
                   pipes::fork_join<
                       decltype(by_const_reference),
                       decltype(by_const_reference)>,
                   sink,
                   std::unique_ptr<int>>);
    STATIC_REQUIRE(!std::is_invocable_v<
                   pipes::fork_join<decltype(by_value), decltype(by_value)>,
                   sink,
                   std::unique_ptr<int>>);
    STATIC_REQUIRE(!std::is_invocable_v<
                   pipes::fork_join<
                       decltype(by_mutable_reference),
                       decltype(by_const_reference)>,
                   sink,
                   std::unique_ptr<int> &>);

    GIVEN("A fork-join whose branches read a move-only argument")
    {
        int received = 0;
        auto f = pipes::pipeline{
            pipes::fork_join{by_const_reference, by_const_reference},
            [&](int a, int b) { received = a + b; },
        };

        WHEN("It receives a temporary")
        {
            f(std::make_unique<int>(3));

            THEN("Both branches read it")
            {
                REQUIRE(received == 6);
            }
        }
    }
}

SCENARIO(
    "A fork-join is callable only when its branches accept the arguments and "
    "its continuation accepts the outputs",
    "[pipes][structural][fork_join]")
{
    using fork = pipes::fork_join<decltype(mid), decltype(spread)>;

    STATIC_REQUIRE(std::invocable<fork &, print_two &, int, int>);
    STATIC_REQUIRE(!std::invocable<fork &, print_two &, std::string>);
    STATIC_REQUIRE(!std::invocable<fork &, print_three &, int, int>);
}

SCENARIO(
    "A fork-join holds a branch given as an lvalue by reference",
    "[pipes][structural][fork_join]")
{
    STATIC_REQUIRE(std::is_same_v<
                   decltype(pipes::fork_join{mid, spread}),
                   pipes::fork_join<decltype(mid) &, decltype(spread) &>>);
    STATIC_REQUIRE(std::is_same_v<
                   decltype(pipes::fork_join{mid, decltype(spread){}}),
                   pipes::fork_join<decltype(mid) &, decltype(spread)>>);

    GIVEN("A fork-join of a branch that counts its calls")
    {
        counter count;
        auto f = pipes::pipeline{
            pipes::fork_join{count, mid},
            [](int, int) {},
        };

        WHEN("It is called twice")
        {
            f(1, 3);
            f(1, 3);

            THEN("The branch itself counted both calls")
            {
                REQUIRE(count.calls == 2);
            }
        }
    }
}
