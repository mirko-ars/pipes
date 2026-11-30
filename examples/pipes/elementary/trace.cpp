// trace measures how long the rest of the chain takes, and hands the
// duration to a histogram.
#include <chrono>
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/debug.hpp>

namespace {

// A histogram of one value: the last duration recorded.
struct last_duration
{
    long long ns = 0;

    void record(std::chrono::steady_clock::duration d)
    {
        ns = std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
    }
};

}  // namespace

int main()
{
    last_duration timing;
    const auto f = pipes::pipeline{
        pipes::trace{timing},
        [](int x) { return x + 1; },
    };

    f(1);
    std::println("the sink took {} ns", timing.ns);
}
