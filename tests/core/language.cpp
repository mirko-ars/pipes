#include <cstddef>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/language.hpp>

namespace {

struct category
{
    constexpr char operator()(const int &) const
    {
        return 'l';
    }
    constexpr char operator()(int &&) const
    {
        return 'r';
    }
};

constexpr char through_fwd(auto &&x)
{
    return category{}(FWD(x));
}
constexpr char by_name(auto &&x)
{
    return category{}(x);
}

int may_throw(int x)
{
    return x;
}
int cannot_throw(int x) noexcept
{
    return x;
}

auto call_may_throw(int x) RETURNS(may_throw(x));
auto call_cannot_throw(int x) RETURNS(cannot_throw(x));
auto twice(auto x) RETURNS(x + x);

template<typename T>
concept doubles = requires(T t) { twice(t); };

ALWAYS_INLINE
constexpr int inlined_twice(int x)
{
    return x + x;
}

#define STRINGIZE(...) #__VA_ARGS__
#define EXPANSION_OF(...) STRINGIZE(__VA_ARGS__)

constexpr std::string_view always_inline = EXPANSION_OF(ALWAYS_INLINE);

}  // namespace

SCENARIO("FWD preserves value category", "[pipes][core][FWD]")
{
    GIVEN("An lvalue and an rvalue")
    {
        int lvalue = 1;

        WHEN("Each is passed on through FWD")
        {
            const char from_lvalue = through_fwd(lvalue);
            const char from_rvalue = through_fwd(1);

            THEN("The lvalue arrives as an lvalue and the rvalue as an rvalue")
            {
                REQUIRE(from_lvalue == 'l');
                REQUIRE(from_rvalue == 'r');
            }
        }

        WHEN("The rvalue is passed on by name")
        {
            const char by_name_rvalue = by_name(1);

            THEN("It arrives as an lvalue")
            {
                REQUIRE(by_name_rvalue == 'l');
            }
        }
    }
}

SCENARIO(
    "RETURNS propagates noexcept from the returned expression",
    "[pipes][core][RETURNS]")
{
    STATIC_REQUIRE(!noexcept(call_may_throw(1)));
    STATIC_REQUIRE(noexcept(call_cannot_throw(1)));
    REQUIRE(call_may_throw(1) == call_cannot_throw(1));
}

SCENARIO(
    "RETURNS removes a function from overload resolution when its expression "
    "is ill-formed",
    "[pipes][core][RETURNS]")
{
    STATIC_REQUIRE(doubles<int>);
    STATIC_REQUIRE(!doubles<std::nullptr_t>);
}

SCENARIO(
    "ALWAYS_INLINE expands to the attributes unless PIPES_ALWAYS_INLINE is 0",
    "[pipes][core][ALWAYS_INLINE]")
{
#if PIPES_ALWAYS_INLINE
    STATIC_REQUIRE(always_inline == "[[gnu::always_inline, gnu::flatten]]");
#else
    STATIC_REQUIRE(always_inline.empty());
#endif
}

SCENARIO(
    "A function marked ALWAYS_INLINE is still usable in constant expressions",
    "[pipes][core][ALWAYS_INLINE]")
{
    STATIC_REQUIRE(inlined_twice(2) == 4);
}
