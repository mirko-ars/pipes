// select<I...> passes on the arguments at positions I..., in that order.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/select.hpp>

int main()
{
    const auto f = pipes::pipeline{
        pipes::select<2, 0>{},
        [](int x, int y) { std::println("{} {}", x, y); },
    };

    f(1, 2, 3);  // prints 3 1
}
