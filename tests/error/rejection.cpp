#include <string>
#include <type_traits>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/error/rejection.hpp>

namespace {

struct too_small : pipes::error_tag
{};
struct too_large : pipes::error_tag
{};
struct not_a_rejection
{};

struct check_range
{
    auto operator()(auto &&k, int x) const
    {
        if (x < 0) {
            return FWD(k)(too_small{}, x);
        }
        if (x > 100) {
            return FWD(k)(too_large{}, x);
        }
        return FWD(k)(x);
    }
};

// The same stage, made to pass on every rejection it does not handle.
struct forwarding_check_range : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(auto &&k, int x) const
    {
        return check_range{}(FWD(k), x);
    }
};

struct twice : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(2 * x);
    }
};

struct category
{
    char operator()(const too_large &, const int &) const
    {
        return 'l';
    }
    char operator()(too_large &&, int &&) const
    {
        return 'r';
    }
};

struct report
{
    std::string operator()(int x) const
    {
        return "accepted " + std::to_string(x);
    }
    std::string operator()(too_small, int x) const
    {
        return "too small: " + std::to_string(x);
    }
    std::string operator()(pipes::rejection auto &&, auto &&...) const
    {
        return "rejected";
    }
};

}  // namespace

SCENARIO(
    "A rejection tag is any type derived from error_tag",
    "[pipes][error][rejection]")
{
    STATIC_REQUIRE(pipes::rejection<too_small>);
    STATIC_REQUIRE(pipes::rejection<const too_small &>);
    STATIC_REQUIRE(pipes::rejection<too_small &&>);
    STATIC_REQUIRE(!pipes::rejection<not_a_rejection>);
    STATIC_REQUIRE(!pipes::rejection<int>);
}

SCENARIO("Rejecting a value", "[pipes][error][rejection]")
{
    GIVEN("A pipe that rejects values outside [0, 100]")
    {
        auto f = pipes::pipeline{check_range{}, report{}};

        WHEN("It receives a value in range, one too small and one too large")
        {
            const auto in_range = f(42);
            const auto small = f(-1);
            const auto large = f(101);

            THEN(
                "Each rejection reaches the sink as a tag followed by its "
                "payload")
            {
                REQUIRE(in_range == "accepted 42");
                REQUIRE(small == "too small: -1");
                REQUIRE(large == "rejected");
            }
        }
    }
}

SCENARIO(
    "The sink prefers an overload for a specific rejection to the generic one",
    "[pipes][error][rejection]")
{
    GIVEN("A sink with an overload for too_small and one for any rejection")
    {
        const too_small small{};

        THEN("too_small, as an lvalue or an rvalue, takes its own overload")
        {
            REQUIRE(report{}(small, -1) == "too small: -1");
            REQUIRE(report{}(too_small{}, -2) == "too small: -2");
        }

        THEN(
            "Other rejections, with or without a payload, take the generic one")
        {
            REQUIRE(report{}(too_large{}, 101) == "rejected");
            REQUIRE(report{}(too_large{}) == "rejected");
        }
    }
}

SCENARIO(
    "forwards_rejections passes a rejection on untouched",
    "[pipes][error][forwards_rejections]")
{
    GIVEN("A rejection tag and its payload, as lvalues")
    {
        const too_large tag{};
        const int x = 500;

        WHEN("forwards_rejections passes them to a continuation")
        {
            const auto [received_tag, received_x] =
                pipes::forwards_rejections{}(
                    [](const too_large &t, const int &v) {
                        return std::pair{&t, &v};
                    },
                    tag,
                    x);

            THEN("The continuation receives the same objects")
            {
                REQUIRE(received_tag == &tag);
                REQUIRE(received_x == &x);
            }
        }

        THEN("Their value category is kept")
        {
            REQUIRE(pipes::forwards_rejections{}(category{}, tag, x) == 'l');
            REQUIRE(
                pipes::forwards_rejections{}(category{}, too_large{}, 500) ==
                'r');
        }
    }

    GIVEN("A rejection tag without a payload")
    {
        THEN("forwards_rejections passes it on")
        {
            REQUIRE(
                pipes::forwards_rejections{}(report{}, too_large{}) ==
                "rejected");
        }
    }
}

SCENARIO(
    "A stage that inherits forwards_rejections accepts its inputs and any "
    "rejection",
    "[pipes][error][forwards_rejections]")
{
    using sink = decltype(report{});

    STATIC_REQUIRE(std::is_invocable_v<twice, sink, int>);
    STATIC_REQUIRE(std::is_invocable_v<twice, sink, too_small, int>);
    STATIC_REQUIRE(std::is_invocable_v<twice, sink, too_large>);
    STATIC_REQUIRE(!std::is_invocable_v<twice, sink, not_a_rejection>);
}

SCENARIO(
    "Rejections pass through later stages to the sink",
    "[pipes][error][forwards_rejections]")
{
    GIVEN("A pipeline whose stages all inherit forwards_rejections")
    {
        auto f = pipes::pipeline{forwarding_check_range{}, twice{}, report{}};

        WHEN("It receives a value in range and values rejected by the first")
        {
            THEN("The rejections pass the second stage unchanged")
            {
                REQUIRE(f(21) == "accepted 42");
                REQUIRE(f(-1) == "too small: -1");
                REQUIRE(f(101) == "rejected");
            }
        }
    }
}
