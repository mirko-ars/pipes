// drop_all passes on no arguments.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::drop_all{},
        [] { std::println("no arguments"); },
    };

    f(1, 2, 3);  // prints no arguments
}
