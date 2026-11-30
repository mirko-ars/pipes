// pipeline joins pipes and a final function, the sink, into a function.
#include <print>

#include <pipes/core/pipeline.hpp>

namespace {

// A pipe: passes x + 1 to its continuation k.
struct increment
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x + 1);
    }
};

}  // namespace

int main()
{
    const auto f = pipes::pipeline{
        increment{},
        increment{},
        [](int x) { return 10 * x; },
    };

    std::println("{}", f(1));  // prints 30
}
