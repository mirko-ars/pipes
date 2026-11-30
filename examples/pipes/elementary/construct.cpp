// construct<T> builds a T from its arguments and passes it on.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/construct.hpp>

namespace {

struct point
{
    int x;
    int y;
};

}  // namespace

int main()
{
    const auto f = pipes::pipeline{
        pipes::construct<point>{},
        [](point p) { std::println("x = {}, y = {}", p.x, p.y); },
    };

    f(3, 4);  // prints x = 3, y = 4
}
