// fork_join passes its arguments to several pipes and hands their outputs on
// together.
#include <print>

#include <pipes/core/pipeline.hpp>
#include <pipes/structural/fork_join.hpp>

int main()
{
    const auto mid = [](auto &&k, int bid, int ask)  //
        RETURNS(FWD(k)((bid + ask) / 2));
    const auto spread = [](auto &&k, int bid, int ask)  //
        RETURNS(FWD(k)(ask - bid));

    const auto on_quote = pipes::pipeline{
        pipes::fork_join{mid, spread},
        [](int m, int s) { std::println("mid {} spread {}", m, s); },
    };

    on_quote(100, 104);  // prints mid 102 spread 4
}
