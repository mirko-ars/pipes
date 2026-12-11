#include <cstddef>
#include <memory>
#include <string_view>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/ctconditional.hpp>
#include <pipes/elementary/identity.hpp>

namespace {

constexpr auto is_integral = [](const auto &x) {
    return std::is_integral<std::remove_cvref_t<decltype(x)>>{};
};
constexpr auto is_negative = [](int x) { return x < 0; };
constexpr auto integral_only = [](int) { return std::true_type{}; };
constexpr auto int_constant = [](const auto &) {
    return std::integral_constant<int, 1>{};
};

constexpr auto negate = [](auto &&k, int x) { return FWD(k)(-x); };
constexpr auto length = [](auto &&k, std::string_view s) {
    return FWD(k)(s.size());
};

// A sink with a different result type for each input.
struct number_or_length
{
    constexpr int operator()(int x) const
    {
        return x;
    }
    constexpr std::size_t operator()(std::size_t n) const
    {
        return n;
    }
};

template<typename Predicate, typename PipeP, typename PipeQ, typename... Args>
constexpr bool callable = std::is_invocable_v<
    pipes::ctconditional<Predicate, PipeP, PipeQ>,
    number_or_length,
    Args...>;

}  // namespace

SCENARIO(
    "A ctconditional chooses a stage on the type of the arguments",
    "[pipes][elementary][ctconditional]")
{
    GIVEN(
        "A ctconditional that negates an integer and measures a string, each "
        "branch accepting only its own input")
    {
        constexpr auto f = pipes::pipeline{
            pipes::ctconditional{is_integral, negate, length},
            number_or_length{},
        };

        THEN("Each input takes its branch, with its own result type")
        {
            STATIC_REQUIRE(f(3) == -3);
            STATIC_REQUIRE(f(std::string_view{"abcd"}) == 4);
            STATIC_REQUIRE(std::is_same_v<decltype(f(3)), int>);
            STATIC_REQUIRE(
                std::is_same_v<
                    decltype(f(std::string_view{"abcd"})),
                    std::size_t>);
        }
    }
}

SCENARIO(
    "A ctconditional is callable only when its predicate answers at compile "
    "time and the branch chosen accepts the arguments",
    "[pipes][elementary][ctconditional]")
{
    using is_integral_t = decltype(is_integral);
    using negate_t = decltype(negate);
    using length_t = decltype(length);

    STATIC_REQUIRE(callable<is_integral_t, negate_t, length_t, int>);
    STATIC_REQUIRE(
        callable<is_integral_t, negate_t, length_t, std::string_view>);
    STATIC_REQUIRE(!callable<is_integral_t, length_t, negate_t, int>);
    STATIC_REQUIRE(!callable<
                   decltype(is_negative),
                   pipes::identity,
                   pipes::identity,
                   int>);
    STATIC_REQUIRE(!callable<
                   decltype(integral_only),
                   pipes::identity,
                   pipes::identity,
                   std::string_view>);
    STATIC_REQUIRE(!callable<
                   decltype(int_constant),
                   pipes::identity,
                   pipes::identity,
                   int>);
}

SCENARIO(
    "The predicate inspects the arguments, and the branch chosen receives them",
    "[pipes][elementary][ctconditional]")
{
    GIVEN("A ctconditional whose branch takes a move-only argument by value")
    {
        auto f = pipes::pipeline{
            pipes::ctconditional{
                [](const std::unique_ptr<int> &) { return std::true_type{}; },
                [](auto &&k, std::unique_ptr<int> p) { return FWD(k)(*p); },
                pipes::identity{},
            },
            [](int x) { return x; },
        };

        WHEN("It receives a pointer")
        {
            const int received = f(std::make_unique<int>(3));

            THEN("The branch chosen receives the argument the predicate saw")
            {
                REQUIRE(received == 3);
            }
        }
    }
}
