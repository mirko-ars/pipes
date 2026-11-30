// constant ignores its arguments and passes on a value of its own.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/constant.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::constant{42},
        [](int x) { return x; },
    };

    std::println("{}", f(1, 2, 3));  // prints 42
}
