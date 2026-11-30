// compose joins pipes into one pipe, which still takes a continuation.
#include <print>

#include <pipes/core/composition.hpp>

namespace {

// A pipe: passes x + 1 to its continuation k.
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

}  // namespace

int main()
{
    const auto increment_then_square = pipes::compose{
        increment{},
        square{},
    };
    const auto print = [](int x) { std::println("{}", x); };

    increment_then_square(print, 3);  // prints 16
}
