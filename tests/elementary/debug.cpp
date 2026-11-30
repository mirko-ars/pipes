#include <chrono>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <pipes/core/pipeline.hpp>
#include <pipes/elementary/debug.hpp>

namespace {

struct add
{
    constexpr auto operator()(auto &&k, int x, int y) const
    {
        return FWD(k)(x + y);
    }
};

struct increment
{
    constexpr auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x + 1);
    }
};

constexpr auto value = [](int x) { return x; };

// A type with no std::formatter, and a continuation that takes or returns it.
struct opaque
{};
constexpr auto take_opaque = [](opaque) { return 0; };
constexpr auto make_opaque = [](int) { return opaque{}; };

// A clock that moves only when told to.
struct fake_clock
{
    using duration = std::chrono::nanoseconds;
    using time_point = std::chrono::time_point<fake_clock>;

    static inline std::int64_t ticks = 0;

    static time_point now()
    {
        return time_point{duration{ticks}};
    }
};

struct advance_clock
{
    std::int64_t by;

    auto operator()(auto &&k, auto &&...args) const
    {
        fake_clock::ticks += by;
        return FWD(k)(FWD(args)...);
    }
};

struct recording_histogram
{
    std::vector<fake_clock::duration> samples;

    void record(fake_clock::duration d)
    {
        samples.push_back(d);
    }
};

}  // namespace

SCENARIO("Debug writes the arguments", "[pipes][elementary][debug]")
{
    GIVEN("The same pipeline with and without debug in front")
    {
        std::ostringstream out;
        auto quiet = pipes::pipeline{add{}, value};
        auto noisy = pipes::pipeline{pipes::debug{out}, add{}, value};

        WHEN("Both are called with 2 and 3")
        {
            const int quiet_result = quiet(2, 3);
            const int noisy_result = noisy(2, 3);

            THEN("Debug writes the arguments and passes them on unchanged")
            {
                REQUIRE(noisy_result == quiet_result);
                REQUIRE(out.str() == "2 3 \n");
            }
        }
    }
}

SCENARIO(
    "Debug writes the arguments and the answer",
    "[pipes][elementary][debug_both]")
{
    GIVEN("A pipeline with debug_both in front")
    {
        std::ostringstream out;
        auto f = pipes::pipeline{pipes::debug_both{out}, increment{}, value};

        WHEN("It is called with 4")
        {
            const int result = f(4);

            THEN(
                "It writes the arguments on the way in and the answer on the "
                "way out")
            {
                REQUIRE(result == 5);
                REQUIRE(out.str() == "-> 4\n<- 5\n");
            }
        }
    }
}

SCENARIO("Trace measures the rest of the chain", "[pipes][elementary][trace]")
{
    GIVEN("Two traces, at the start and in the middle of a pipeline")
    {
        recording_histogram whole;
        recording_histogram tail;
        auto f = pipes::pipeline{
            pipes::trace<recording_histogram &, fake_clock>{whole},
            advance_clock{3},
            pipes::trace<recording_histogram &, fake_clock>{tail},
            advance_clock{4},
            value,
        };

        WHEN("The pipeline runs")
        {
            const int result = f(1);

            THEN("Each trace records the time from where it is to the sink")
            {
                REQUIRE(result == 1);
                REQUIRE(
                    whole.samples ==
                    std::vector<fake_clock::duration>{
                        std::chrono::nanoseconds{7}});
                REQUIRE(
                    tail.samples ==
                    std::vector<fake_clock::duration>{
                        std::chrono::nanoseconds{4}});
            }
        }
    }
}

SCENARIO("Trace default clock", "[pipes][elementary][trace]")
{
    GIVEN("A trace into a histogram of steady clock durations")
    {
        struct steady_histogram
        {
            int records = 0;
            void record(std::chrono::steady_clock::duration d)
            {
                records += d.count() >= 0;
            }
        } histogram;

        auto f = pipes::pipeline{pipes::trace{histogram}, value};

        WHEN("The pipeline runs")
        {
            const int result = f(1);

            THEN("The trace records one steady clock duration")
            {
                REQUIRE(result == 1);
                REQUIRE(histogram.records == 1);
            }
        }
    }
}

SCENARIO("Debug writes to a FILE *", "[pipes][elementary][debug]")
{
    GIVEN("A pipeline with debug in front, writing to a temporary file")
    {
        std::FILE *file = std::tmpfile();
        REQUIRE(file != nullptr);
        auto f = pipes::pipeline{pipes::debug{file}, add{}, value};

        WHEN("It is called with 2 and 3")
        {
            const int result = f(2, 3);

            THEN("The file holds the arguments")
            {
                std::rewind(file);
                char line[16] = {};
                REQUIRE(std::fgets(line, sizeof line, file) != nullptr);
                REQUIRE(result == 5);
                REQUIRE(std::string{line} == "2 3 \n");
            }
        }
        std::fclose(file);
    }
}

SCENARIO(
    "Debug, debug_both and trace return a reference the continuation returns",
    "[pipes][elementary][debug][debug_both][trace]")
{
    GIVEN("Pipelines whose sink returns a reference to one int")
    {
        int target = 0;
        auto sink = [&target](int) -> int & { return target; };
        std::ostringstream out;
        recording_histogram histogram;
        auto f = pipes::pipeline{pipes::debug{out}, sink};
        auto g = pipes::pipeline{pipes::debug_both{out}, sink};
        auto h = pipes::pipeline{
            pipes::trace<recording_histogram &, fake_clock>{histogram}, sink};

        WHEN("Each is called")
        {
            int &from_f = f(1);
            int &from_g = g(1);
            int &from_h = h(1);

            THEN("Each returns that int, not a copy")
            {
                STATIC_REQUIRE(std::is_same_v<decltype(f(1)), int &>);
                STATIC_REQUIRE(std::is_same_v<decltype(g(1)), int &>);
                STATIC_REQUIRE(std::is_same_v<decltype(h(1)), int &>);
                REQUIRE(&from_f == &target);
                REQUIRE(&from_g == &target);
                REQUIRE(&from_h == &target);
            }
        }
    }
}

SCENARIO(
    "Debug, debug_both and trace drop out of overload resolution when they "
    "cannot be called",
    "[pipes][elementary][debug][debug_both][trace]")
{
    using debug = pipes::debug<std::ostringstream &>;
    using debug_both = pipes::debug_both<std::ostringstream &>;
    using trace = pipes::trace<recording_histogram &, fake_clock>;
    using value_t = decltype(value);

    STATIC_REQUIRE(std::is_invocable_v<debug, value_t, int>);
    STATIC_REQUIRE(std::is_invocable_v<debug_both, value_t, int>);
    STATIC_REQUIRE(std::is_invocable_v<trace, value_t, int>);
    STATIC_REQUIRE(
        std::is_invocable_v<pipes::debug<std::FILE *>, value_t, int>);

    // The continuation does not accept the arguments.
    STATIC_REQUIRE(!std::is_invocable_v<debug, value_t, int *>);
    STATIC_REQUIRE(!std::is_invocable_v<debug_both, value_t, int *>);
    STATIC_REQUIRE(!std::is_invocable_v<trace, value_t, int *>);

    // An argument, or the answer, is not formattable: debug and debug_both
    // print a placeholder for it.
    STATIC_REQUIRE(std::is_invocable_v<debug, decltype(take_opaque), opaque>);
    STATIC_REQUIRE(
        std::is_invocable_v<debug_both, decltype(take_opaque), opaque>);
    STATIC_REQUIRE(std::is_invocable_v<debug_both, decltype(make_opaque), int>);
    STATIC_REQUIRE(std::is_invocable_v<trace, decltype(take_opaque), opaque>);
}

SCENARIO(
    "Debug and debug_both write <?> for what they cannot format",
    "[pipes][elementary][debug][debug_both]")
{
    GIVEN("A debug in front of a sink that takes an unformattable value")
    {
        std::ostringstream out;
        auto f = pipes::pipeline{pipes::debug{out}, take_opaque};

        WHEN("It is called with that value")
        {
            const int result = f(opaque{});

            THEN("It writes <?> and passes the value on")
            {
                REQUIRE(result == 0);
                REQUIRE(out.str() == "<?> \n");
            }
        }
    }

    GIVEN("A debug_both in front of a sink that returns an unformattable value")
    {
        std::ostringstream out;
        auto f = pipes::pipeline{pipes::debug_both{out}, make_opaque};

        WHEN("It is called with 1")
        {
            f(1);

            THEN("It writes the argument, and <?> for the answer")
            {
                REQUIRE(out.str() == "-> 1\n<- <?>\n");
            }
        }
    }
}

SCENARIO(
    "Debug, debug_both and trace in front of a sink that returns void",
    "[pipes][elementary][debug][debug_both][trace]")
{
    GIVEN("Pipelines that end in a sink that stores its argument")
    {
        int seen = 0;
        auto store = [&seen](int x) { seen = x; };
        std::ostringstream plain;
        std::ostringstream both;
        recording_histogram histogram;
        auto f = pipes::pipeline{pipes::debug{plain}, increment{}, store};
        auto g = pipes::pipeline{pipes::debug_both{both}, increment{}, store};
        auto h = pipes::pipeline{
            pipes::trace<recording_histogram &, fake_clock>{histogram},
            advance_clock{2},
            increment{},
            store,
        };

        STATIC_REQUIRE(std::is_void_v<decltype(f(4))>);
        STATIC_REQUIRE(std::is_void_v<decltype(g(4))>);
        STATIC_REQUIRE(std::is_void_v<decltype(h(4))>);

        WHEN("Debug's pipeline is called with 4")
        {
            f(4);

            THEN("It writes the argument and the sink sees 5")
            {
                REQUIRE(plain.str() == "4 \n");
                REQUIRE(seen == 5);
            }
        }

        WHEN("Debug_both's pipeline is called with 4")
        {
            g(4);

            THEN("It writes the argument and void, and the sink sees 5")
            {
                REQUIRE(both.str() == "-> 4\n<- void\n");
                REQUIRE(seen == 5);
            }
        }

        WHEN("Trace's pipeline is called with 4")
        {
            h(4);

            THEN("It records the time to the sink, and the sink sees 5")
            {
                REQUIRE(
                    histogram.samples ==
                    std::vector<fake_clock::duration>{
                        std::chrono::nanoseconds{2}});
                REQUIRE(seen == 5);
            }
        }
    }
}
