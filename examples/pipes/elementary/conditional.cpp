// conditional passes its arguments to one of two pipes, chosen by a predicate.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/conditional.hpp>
#include <pipes/elementary/identity.hpp>

namespace {

struct negate
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(-x);
    }
};

}  // namespace

int main()
{
    const auto absolute = pipes::pipeline{
        pipes::conditional{
            [](int x) { return x < 0; },
            negate{},
            pipes::identity{},
        },
        [](int x) { return x; },
    };

    std::println("{} {}", absolute(-4), absolute(5));  // prints 4 5
}
