// drop_first passes on every argument but the first.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::drop_first{},
        [](int x, int y) { std::println("{} {}", x, y); },
    };

    f(1, 2, 3);  // prints 2 3
}
