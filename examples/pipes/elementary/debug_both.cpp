// debug_both writes the arguments on the way in and the answer on the way
// out.
#include <cstdio>
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/debug.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::debug_both{stdout},
        [](int x) { return 2 * x; },
    };

    f(4);  // prints -> 4, then <- 8
}
