// reverse passes on the arguments in reverse order.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::reverse{},
        [](int x, int y, int z) { std::println("{} {} {}", x, y, z); },
    };

    f(1, 2, 3);  // prints 3 2 1
}
