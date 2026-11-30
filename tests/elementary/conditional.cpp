#include <cmath>
#include <expected>
#include <memory>
#include <string>
#include <system_error>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/conditional.hpp>
#include <pipes/elementary/identity.hpp>

namespace {

constexpr auto value = [](int x) { return x; };
constexpr auto any_value = [](const auto &) { return 0; };

constexpr auto is_negative = [](int x) { return x < 0; };
constexpr auto always = [](const auto &...) { return true; };
constexpr auto negate = [](auto &&k, int x) { return FWD(k)(-x); };
constexpr auto text_only = [](auto &&k, const std::string &) {
    return FWD(k)(0);
};
constexpr auto as_text = [](auto &&, int) { return std::string{}; };
constexpr auto as_number = [](auto &&, int) { return 0; };

template<typename Predicate, typename PipeP, typename PipeQ, typename... Args>
constexpr bool callable = std::is_invocable_v<
    pipes::conditional<Predicate, PipeP, PipeQ>,
    decltype(any_value),
    Args...>;

struct negative
{
    int x;
};

struct describe_value_or_negative
{
    std::string operator()(int x) const
    {
        return std::to_string(x);
    }
    std::string operator()(negative n) const
    {
        return "negative: " + std::to_string(n.x);
    }
};

struct square_root_or_reason
{
    double operator()(int x) const
    {
        return std::sqrt(x);
    }
    std::errc operator()(negative) const
    {
        return std::errc::argument_out_of_domain;
    }
};

}  // namespace

SCENARIO(
    "A conditional chooses a stage on the value",
    "[pipes][elementary][conditional]")
{
    GIVEN("A conditional that negates negative numbers")
    {
        constexpr auto f = pipes::pipeline{
            pipes::conditional{
                [](int x) { return x < 0; },
                [](auto &&k, int x) { return FWD(k)(-x); },
                pipes::identity{},
            },
            value,
        };

        THEN("A negative number is negated and a positive one passes")
        {
            STATIC_REQUIRE(f(-3) == 3);
            STATIC_REQUIRE(f(3) == 3);
        }
    }
}

SCENARIO(
    "Branches with different output types open alternative paths",
    "[pipes][elementary][conditional]")
{
    GIVEN("A conditional whose branches pass on different types")
    {
        auto f = pipes::pipeline{
            pipes::conditional{
                [](int x) { return x < 0; },
                [](auto &&k, int x) { return FWD(k)(negative{x}); },
                pipes::identity{},
            },
            describe_value_or_negative{},
        };

        WHEN("It receives a negative and a positive number")
        {
            const auto from_negative = f(-3);
            const auto from_positive = f(3);

            THEN("Each reaches the overload of the sink for its type")
            {
                REQUIRE(from_negative == "negative: -3");
                REQUIRE(from_positive == "3");
            }
        }
    }
}

SCENARIO(
    "Branches with different answer types bring them into one codomain",
    "[pipes][elementary][conditional]")
{
    GIVEN("A conditional whose branches wrap the answer in std::expected")
    {
        auto f = pipes::pipeline{
            pipes::conditional{
                [](int x) { return x < 0; },
                [](auto &&k, int x) -> std::expected<double, std::errc> {
                    return std::unexpected(FWD(k)(negative{x}));
                },
                [](auto &&k, int x) -> std::expected<double, std::errc> {
                    return FWD(k)(x);
                },
            },
            square_root_or_reason{},
        };

        WHEN("It receives a positive and a negative number")
        {
            const auto from_positive = f(4);
            const auto from_negative = f(-4);

            THEN("The answer holds the value or the error")
            {
                REQUIRE(from_positive == 2.0);
                REQUIRE(
                    from_negative.error() == std::errc::argument_out_of_domain);
            }
        }
    }
}

SCENARIO(
    "The predicate inspects the arguments, and the branch taken receives them",
    "[pipes][elementary][conditional]")
{
    GIVEN("A conditional whose branches take a move-only argument by value")
    {
        auto f = pipes::pipeline{
            pipes::conditional{
                [](const std::unique_ptr<int> &p) { return *p < 0; },
                [](auto &&k, std::unique_ptr<int> p) { return FWD(k)(-*p); },
                [](auto &&k, std::unique_ptr<int> p) { return FWD(k)(*p); },
            },
            value,
        };

        WHEN("It receives a negative and a positive number")
        {
            const int from_negative = f(std::make_unique<int>(-3));
            const int from_positive = f(std::make_unique<int>(3));

            THEN("The branch taken receives the argument the predicate saw")
            {
                REQUIRE(from_negative == 3);
                REQUIRE(from_positive == 3);
            }
        }
    }
}

SCENARIO(
    "A conditional is callable only when its predicate and both branches "
    "accept the arguments and the branches share a result type",
    "[pipes][elementary][conditional]")
{
    using is_negative_t = decltype(is_negative);
    using always_t = decltype(always);
    using negate_t = decltype(negate);

    STATIC_REQUIRE(callable<is_negative_t, negate_t, pipes::identity, int>);
    STATIC_REQUIRE(!callable<
                   is_negative_t,
                   pipes::identity,
                   pipes::identity,
                   std::string>);
    STATIC_REQUIRE(!callable<always_t, negate_t, decltype(text_only), int>);
    STATIC_REQUIRE(
        !callable<always_t, decltype(as_text), decltype(as_number), int>);
}
