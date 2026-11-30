#pragma once

#include <chrono>
#include <cstdio>
#include <format>
#include <ostream>
#include <print>
#include <string_view>
#include <type_traits>

#include <pipes/core/language.hpp>

namespace pipes {

template<typename T>
constexpr decltype(auto) printable(const T &x)
{
    if constexpr (std::formattable<T, char>) {
        return (x);
    }
    else {
        return std::string_view{"<?>"};
    }
}

/**
 * @brief Writes its arguments and passes them on unchanged.
 *
 * Writes each argument followed by a space, then a newline, with `std::print`.
 * It can be inserted between any two stages.
 *
 * @tparam Out Where to write: a `std::FILE *`, as in `debug{stderr}`, or a
 *         `std::ostream`, as in `debug{log}`. A stream given as an lvalue is
 *         held by reference and must outlive the pipe.
 *
 * Values print as `{}` prints them, so a `bool` prints as `true` and a
 * `double` in its shortest exact form, and the flags of a stream do not apply.
 * An argument that is not formattable with `std::format`, such as a rejection
 * tag, prints as `<?>`: a type with only an `operator<<` needs a
 * `std::formatter` to print.
 *
 * It returns what the continuation returns and drops out of overload resolution
 * when the continuation does not accept the arguments.
 */
template<typename Out>
struct debug
{
    Out out;

    auto operator()(auto &&k, auto &&...args) const
        -> decltype(FWD(k)(FWD(args)...))
    {
        (std::print(out, "{} ", printable(args)), ...);
        std::println(out, "");
        return FWD(k)(FWD(args)...);
    }
};

template<typename Out>
debug(Out &&) -> debug<Out>;

/**
 * @brief Writes the arguments on the way in and the answer on the way out.
 *
 * Writes each argument on a line of its own after `-> `, passes the arguments
 * on, then writes the continuation's answer after `<- ` and returns it, all
 * with `std::print`.
 *
 * @tparam Out Where to write, as for debug.
 *
 * The arguments and the answer print as for debug, `<?>` included; a
 * continuation that returns `void` writes `<- void`. It returns what the
 * continuation returns, a reference included, and drops out of overload
 * resolution when the continuation does not accept the arguments.
 */
template<typename Out>
struct debug_both
{
    Out out;

    auto operator()(auto &&k, auto &&...args) const
        -> decltype(FWD(k)(FWD(args)...))
    {
        (std::println(out, "-> {}", printable(args)), ...);
        if constexpr (std::is_void_v<decltype(FWD(k)(FWD(args)...))>) {
            FWD(k)(FWD(args)...);
            std::println(out, "<- void");
        }
        else {
            decltype(auto) answer = FWD(k)(FWD(args)...);
            std::println(out, "<- {}", printable(answer));
            return answer;
        }
    }
};

template<typename Out>
debug_both(Out &&) -> debug_both<Out>;

/**
 * @brief Measures how long the rest of the chain takes.
 *
 * Reads `Clock::now()` before calling the continuation and after it returns,
 * passes the difference to `histogram.record`, and returns the continuation's
 * answer.
 *
 * @tparam Histogram Has `record(Clock::duration)`. Pass the histogram as an
 *         lvalue, which the trace then refers to: a histogram held by value is
 *         const inside the call, so its record would have to be const.
 * @tparam Clock Defaults to `std::chrono::steady_clock`; a test can substitute
 *         a clock it controls.
 *
 * It returns what the continuation returns and drops out of overload resolution
 * when the continuation does not accept the arguments.
 */
template<typename Histogram, typename Clock = std::chrono::steady_clock>
struct trace
{
    Histogram histogram;

    auto operator()(auto &&k, auto &&...args) const
        -> decltype(FWD(k)(FWD(args)...))
    {
        const auto start = Clock::now();
        if constexpr (std::is_void_v<decltype(FWD(k)(FWD(args)...))>) {
            FWD(k)(FWD(args)...);
            histogram.record(Clock::now() - start);
        }
        else {
            decltype(auto) answer = FWD(k)(FWD(args)...);
            histogram.record(Clock::now() - start);
            return answer;
        }
    }
};

template<typename Histogram>
trace(Histogram &&) -> trace<Histogram>;

}  // namespace pipes
