// decompose passes on the elements of a tuple, a pair or an array.
#include <print>
#include <tuple>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/construct.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::decompose{},
        [](int x, int y) { return x * y; },
    };

    std::println("{}", f(std::tuple{6, 7}));  // prints 42
}
