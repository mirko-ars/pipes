// take_first passes on only the first argument.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::take_first{},
        [](int x) { std::println("{}", x); },
    };

    f(1, 2, 3);  // prints 1
}
