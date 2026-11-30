// forwards_rejections passes on, unchanged, a rejection from an earlier stage,
// so that a stage that inherits it handles only the values it expects.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/error/rejection.hpp>

namespace {

struct negative : pipes::error_tag
{};

// Rejects a negative number.
struct check_sign
{
    auto operator()(auto &&k, int x) const
    {
        if (x < 0) {
            return FWD(k)(negative{}, x);
        }
        return FWD(k)(x);
    }
};

// Doubles a number; a rejection goes past it to the sink.
struct twice : pipes::forwards_rejections
{
    using pipes::forwards_rejections::operator();

    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(2 * x);
    }
};

struct print
{
    void operator()(int x) const
    {
        std::println("{}", x);
    }

    void operator()(negative, int x) const
    {
        std::println("rejected {}", x);
    }
};

}  // namespace

int main()
{
    const auto f = pipes::pipeline{
        check_sign{},
        twice{},
        print{},
    };

    f(3);   // prints 6
    f(-3);  // prints rejected -3
}
