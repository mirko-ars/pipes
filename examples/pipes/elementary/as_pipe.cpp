// as_pipe makes an ordinary function a pipe that passes on its result.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/as_pipe.hpp>

namespace {

int square(int x)
{
    return x * x;
}

}  // namespace

int main()
{
    const auto f = pipes::pipeline{
        pipes::as_pipe{square},
        [](int x) { return x + 1; },
    };

    std::println("{}", f(3));  // prints 10
}
