// A tour of the core: a pipe, composition, pipelines, and compositions with
// alternative paths. Each example prints its result after the call it shows.
#include <expected>
#include <print>
#include <utility>
#include <variant>

#include <pipes/core.hpp>

namespace pipe_examples {

auto add_back = [](auto &&k, int x) { return FWD(k)(x) + x; };

struct add
{
    auto operator()(auto &&k, int x, int y)
    {
        return FWD(k)(x + y);
    }
};

auto print = [](int x) {
    std::print("{}", x);
    return true;
};

void run()
{
    std::println("\nPipe");

    add a{};
    std::print("  {:<36}", "a(print, 2, 3)");
    const bool a_answer = a(print, 2, 3);
    std::println(" -> {}", a_answer);

    std::print("  {:<36}", "add_back(print, 2)");
    const int add_back_answer = add_back(print, 2);
    std::println(" -> {}", add_back_answer);
}

}  // namespace pipe_examples

namespace composition_examples {

// increment and square, written as pipes so that they can be composed.
struct increment_pipe
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x + 1);
    }
};

struct square_pipe
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x * x);
    }
};

void run()
{
    std::println("\nComposition");

    auto binary_function = [](int a, int b) { return a + b; };
    auto unary_function = pipes::bind_first{
        binary_function,
        3,
    };
    std::print("  {:<36}", "unary_function(2)");
    std::println("{}", unary_function(2));

    auto increment_then_square = pipes::compose{
        increment_pipe{},
        square_pipe{},
    };
    std::print("  {:<36}", "increment_then_square(print, 5)");
    increment_then_square(pipe_examples::print, 5);
    std::println("");
}

}  // namespace composition_examples

namespace pipeline_examples {

struct add_one
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x + 1);
    }
};

struct square
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x * x);
    }
};

struct return_result
{
    int operator()(int x) const
    {
        return x;
    }
};

void run()
{
    std::println("\nPipeline");

    auto add_and_print = pipes::bind_continuation{
        pipe_examples::add{},
        pipe_examples::print,
    };
    std::print("  {:<36}", "add_and_print(2, 3)");
    add_and_print(2, 3);
    std::println("");

    auto f = pipes::pipeline{
        add_one{},
        square{},
        return_result{},
    };
    std::print("  {:<36}", "std::print(\"{}\", f(5))");
    std::println("{}", f(5));
}

}  // namespace pipeline_examples

namespace alternative_paths_examples {

// Without pipes: one return type must hold both kinds of result.
namespace with_variant {

std::variant<int, std::pair<int, int>> halve(int x)
{
    if (x % 2 == 0) {
        return x / 2;
    }
    return std::pair{x / 2, x % 2};
}

std::variant<int, std::pair<int, int>>
scale(const std::variant<int, std::pair<int, int>> &r)
{
    if (auto half = std::get_if<int>(&r)) {
        return 2 * *half;
    }
    auto [half, remainder] = std::get<std::pair<int, int>>(r);
    return std::pair{2 * half, 2 * remainder};
}

void print_result(const std::variant<int, std::pair<int, int>> &r)
{
    if (auto half = std::get_if<int>(&r)) {
        std::print("{}", *half);
        return;
    }
    auto [half, remainder] = std::get<std::pair<int, int>>(r);
    std::print("{} r {}", half, remainder);
}

}  // namespace with_variant

struct halve
{
    auto operator()(auto &&k, int x) const
    {
        if (x % 2 == 0) {
            return FWD(k)(x / 2);
        }
        return FWD(k)(x / 2, x % 2);
    }
};

struct print_result
{
    bool operator()(int half) const
    {
        std::print("{}", half);
        return true;
    }

    bool operator()(int half, int remainder) const
    {
        std::print("{} r {}", half, remainder);
        return true;
    }
};

struct scale
{
    auto operator()(auto &&k, int half) const
    {
        return FWD(k)(2 * half);
    }

    auto operator()(auto &&k, int half, int remainder) const
    {
        return FWD(k)(2 * half, 2 * remainder);
    }
};

struct negate
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(-x);
    }

    auto operator()(auto &&k, int half, int remainder) const
    {
        return FWD(k)(-half, -remainder);
    }
};

struct restore
{
    auto operator()(auto &&k, int half) const
    {
        return FWD(k)(2 * half);
    }

    auto operator()(auto &&k, int half, int remainder) const
    {
        return FWD(k)(2 * half + remainder);
    }
};

struct not_a_digit
{
    char c;
};

struct parse_digit
{
    auto operator()(auto &&k, char c) const
    {
        if (c >= '0' && c <= '9') {
            return FWD(k)(c - '0');
        }
        return FWD(k)(not_a_digit{c});
    }
};

struct square
{
    auto operator()(auto &&k, int x) const
    {
        return FWD(k)(x * x);
    }

    auto operator()(auto &&k, not_a_digit error) const
    {
        return FWD(k)(error);
    }
};

struct print_value_or_error
{
    bool operator()(int value) const
    {
        std::print("{}", value);
        return true;
    }

    bool operator()(not_a_digit error) const
    {
        std::print("not a digit: {}", error.c);
        return false;
    }
};

// The same computation in the monadic style, for comparison.
namespace monadic {

std::expected<int, not_a_digit> parse_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    return std::unexpected{not_a_digit{c}};
}

std::expected<int, not_a_digit> square(int x)
{
    return x * x;
}

}  // namespace monadic

void run()
{
    std::println("\nCompositions with Alternative Paths");

    std::print("  {:<36}", "with_variant: scale(halve(7))");
    with_variant::print_result(with_variant::scale(with_variant::halve(7)));
    std::println("");

    auto halved = pipes::pipeline{
        halve{},
        print_result{},
    };
    std::print("  {:<36}", "halved(6)");
    halved(6);
    std::println("");

    std::print("  {:<36}", "halved(7)");
    halved(7);
    std::println("");

    auto scaled = pipes::pipeline{
        halve{},
        scale{},
        print_result{},
    };
    std::print("  {:<36}", "scaled(6)");
    scaled(6);
    std::println("");

    std::print("  {:<36}", "scaled(7)");
    scaled(7);
    std::println("");

    auto negated = pipes::pipeline{
        halve{},
        negate{},
        print_result{},
    };
    std::print("  {:<36}", "negated(7)");
    negated(7);
    std::println("");

    auto round_trip = pipes::pipeline{
        halve{},
        restore{},
        pipe_examples::print,
    };
    std::print("  {:<36}", "round_trip(6)");
    round_trip(6);
    std::println("");

    std::print("  {:<36}", "round_trip(7)");
    round_trip(7);
    std::println("");

    auto parse_then_square = pipes::pipeline{
        parse_digit{},
        square{},
        print_value_or_error{},
    };
    std::print("  {:<36}", "parse_then_square('7')");
    parse_then_square('7');
    std::println("");

    std::print("  {:<36}", "parse_then_square('x')");
    parse_then_square('x');
    std::println("");

    auto result = monadic::parse_digit('7').and_then(monadic::square);
    std::print("  {:<36}", "parse_digit('7').and_then(square)");
    std::println("{}", *result);
}

}  // namespace alternative_paths_examples

int main()
{
    pipe_examples::run();
    composition_examples::run();
    pipeline_examples::run();
    alternative_paths_examples::run();
}
