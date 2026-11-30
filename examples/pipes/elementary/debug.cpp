// debug writes the arguments that pass through it.
#include <cstdio>
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/debug.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::debug{stdout},
        [](int x, int y) { return x + y; },
    };

    f(2, 3);  // prints 2 3
}
