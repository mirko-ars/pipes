// identity passes its arguments on unchanged.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/identity.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::identity{},
        [](int x, int y) { return x + y; },
    };

    std::println("{}", f(2, 3));  // prints 5
}
