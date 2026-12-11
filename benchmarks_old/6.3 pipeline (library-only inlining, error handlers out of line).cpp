// ============================================================================
//  The order path as a PIPELINE, with the composition made transparent
//  to the inliner by three annotations in the LIBRARY, and the error path kept
//  out of it: the three error overloads of the sink are noinline. flatten does
//  not inline a noinline function, so an error that ends the computation leaves
//  the expected path through one call. The repair in round_to_tick stays in
//  line, as part of the expected path. Compile: -std=c++23 -O2   (needs
//  deducing this: GCC 14+ / Clang 18+)
// ============================================================================
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

// ---- §6.1.2  the data --------------------------------------------------
using byte_view = std::span<const std::byte>;
using price_ticks = std::int64_t;
using quantity = std::int64_t;
using order_id = std::uint64_t;

enum class side
{
    buy,
    sell
};

struct instrument
{
    std::uint32_t id;
    price_ticks tick_size;
    quantity lot_size;
    quantity position_limit;
};

inline constexpr std::size_t header_size = 8;
inline constexpr std::size_t body_size = 25;
inline constexpr std::uint16_t protocol_version = 3;

// ---- wire-format details (§6.1.2: "not shown" in the book) --------------
inline std::uint16_t read_version(byte_view bytes)
{
    std::uint16_t v{};
    std::memcpy(&v, bytes.data(), sizeof v);
    return v;
}
inline std::string_view read_symbol(byte_view body)
{
    return {reinterpret_cast<const char *>(body.data()), 8};
}
inline side read_side(byte_view body)
{
    return static_cast<side>(std::to_integer<unsigned>(body[8]));
}
inline price_ticks read_price(byte_view body)
{
    price_ticks p{};
    std::memcpy(&p, body.data() + 9, sizeof p);
    return p;
}
inline quantity read_quantity(byte_view body)
{
    quantity q{};
    std::memcpy(&q, body.data() + 17, sizeof q);
    return q;
}

struct wire_buffer
{
    std::array<std::byte, 64> bytes;
    std::size_t size;
};

// ---- collaborators: declared here, defined as dummies at the end -------
wire_buffer
build_wire_order(order_id, const instrument &, side, price_ticks, quantity);

price_ticks nearest_tick(price_ticks, price_ticks);

// find() and end() as on a map from symbol to instrument
struct symbol_table
{
    using entry = std::pair<std::string_view, instrument>;
    const entry *find(std::string_view) const;
    const entry *end() const;
};

struct position_book
{
    quantity exposure_after(const instrument &, side, quantity) const;
};
struct id_generator
{
    order_id next();
};
// The session and the log are where a result is handled. Each does RESULT_WORK
// rounds of constant work in line, standing in for what a real one does with a
// result, and then calls out of line. Compile with -DRESULT_WORK=N to switch it
// on; the default, 0, adds nothing. A round is a dependent multiply-add, a few
// cycles.
#ifndef RESULT_WORK
#define RESULT_WORK 0
#endif

inline void result_work()
{
    std::uint64_t x = 0;
    for (int i = 0; i < RESULT_WORK; ++i) {
        x = x * 31 + static_cast<std::uint64_t>(i);
        asm volatile("" : "+r"(x));
    }
}

struct session
{
    bool write(const wire_buffer &buffer)
    {
        result_work();
        return send(buffer);
    }
    bool send(const wire_buffer &);
};

// ---- chapter 3: language helpers ---------------------------------------
#define FWD(x) static_cast<decltype(x) &&>(x)

// The composition machinery carries this; user stages never do. Without it
// Clang stops inlining part-way down the chain (see the note in the reply);
// GCC already flattens the chain unaided, and the attribute does not disturb
// it.
#if defined(__GNUC__)
#define ALWAYS_INLINE [[gnu::always_inline, gnu::flatten]]
#else
#define ALWAYS_INLINE
#endif

#define RETURNS(expr)                        \
    noexcept(noexcept(expr))->decltype(expr) \
    {                                        \
        return expr;                         \
    }

// ---- §4.3.4.1  bind_first ----------------------------------------------
template<typename Function, typename FirstArg>
struct bind_first
{
    Function f;
    FirstArg x;

    ALWAYS_INLINE auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).f(FWD(self).x, FWD(args)...));
};

template<typename Function, typename FirstArg>
bind_first(Function &&, FirstArg &&) -> bind_first<Function, FirstArg>;

// ---- §4.3.4.2  compose_two ---------------------------------------------
template<typename PipeP, typename PipeQ>
struct compose_two
{
    PipeP p;
    PipeQ q;

    ALWAYS_INLINE auto operator()(this auto &&self, auto &&cont, auto &&...args)
        RETURNS(FWD(self).p(bind_first{FWD(self).q, FWD(cont)}, FWD(args)...));
};

// ---- §4.3.4.3  compose -------------------------------------------------
template<typename Pipe0, typename... Pipes>
struct compose : public compose_two<Pipe0, compose<Pipes...>>
{};

template<typename Pipe0, typename Pipe1>
struct compose<Pipe0, Pipe1> : public compose_two<Pipe0, Pipe1>
{};

template<typename Pipe>
struct compose<Pipe> : public Pipe
{};

template<typename... Pipes>
compose(Pipes &&...) -> compose<Pipes...>;

// ---- §4.4  pipeline ----------------------------------------------------
template<typename Pipe, typename Function>
struct bind_continuation
{
    Pipe p;
    Function f;

    ALWAYS_INLINE auto operator()(this auto &&self, auto &&...args)
        RETURNS(FWD(self).p(FWD(self).f, FWD(args)...));
};

template<
    template<typename...> typename Container,
    typename TTuple,
    typename Indices>
struct drop_last_type_impl;

template<
    template<typename...> typename Container,
    typename TTuple,
    std::size_t... I>
struct drop_last_type_impl<Container, TTuple, std::index_sequence<I...>>
{
    using type = Container<std::tuple_element_t<I, TTuple>...>;
};

template<template<typename...> typename Container, typename... Ts>
struct drop_last_type
{
    static constexpr std::size_t n = sizeof...(Ts);
    static constexpr std::size_t head_size = n > 0 ? n - 1 : 0;

    using type = typename drop_last_type_impl<
        Container,
        std::tuple<Ts...>,
        std::make_index_sequence<head_size>>::type;
};

template<typename... T>
struct last_type
{
    using type = typename decltype((std::type_identity<T>{}, ...))::type;
};

template<typename...>
struct pipeline;

template<typename Function>
struct pipeline<Function> : public Function
{};

template<typename Pipe, typename Function>
struct pipeline<Pipe, Function> : public bind_continuation<Pipe, Function>
{};

template<typename Function>
pipeline(Function &&) -> pipeline<Function>;

template<typename Pipe, typename Function>
pipeline(Pipe &&, Function &&) -> pipeline<Pipe, Function>;

template<typename A, typename B, typename... Rest>
pipeline(A &&, B &&, Rest &&...) -> pipeline<
    typename drop_last_type<compose, A, B, Rest...>::type,
    typename last_type<A, B, Rest...>::type>;

// ---- §6.3.1  errors ----------------------------------------------------
struct error_tag
{};

struct bad_version : error_tag
{};
struct truncated : error_tag
{};
struct malformed : error_tag
{};
struct unknown_symbol : error_tag
{};
struct off_tick : error_tag
{};
struct bad_lot_size : error_tag
{};
struct risk_breach : error_tag
{};

template<typename T>
concept rejection = std::derived_from<std::remove_cvref_t<T>, error_tag>;

// off_tick is repaired by stage 5 and never reaches the log
struct reject_log
{
    void rejected(const auto &...failure) const
    {
        result_work();
        record(failure...);
    }
    void unknown(std::string_view symbol) const
    {
        result_work();
        record(unknown_symbol{}, symbol);
    }
    void breach(quantity exposure, quantity limit) const
    {
        result_work();
        record(risk_breach{}, exposure, limit);
    }

    void record(bad_version, std::uint16_t) const;
    void record(truncated, std::size_t) const;
    void record(malformed, std::size_t) const;
    void record(bad_lot_size, const instrument &, quantity) const;
    void record(unknown_symbol, std::string_view) const;
    void record(risk_breach, quantity, quantity) const;
};

// ---- §6.3.1  the forwarding overload -----------------------------------
struct forwards_rejections
{
    auto operator()(auto &&k, rejection auto &&tag, auto &&...payload) const
        RETURNS(FWD(k)(FWD(tag), FWD(payload)...));
};

// ---- §6.3.2  the nine stages, each inheriting the forwarding overload ---
struct decode_header : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(auto &&k, byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            return FWD(k)(truncated{}, bytes.size());
        }

        const auto version = read_version(bytes);
        if (version != protocol_version) {
            return FWD(k)(bad_version{}, version);
        }

        return FWD(k)(bytes.subspan(header_size));
    }
};

struct decode_body : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(auto &&k, byte_view body) const
    {
        if (body.size() != body_size) {
            return FWD(k)(malformed{}, body.size());
        }
        return FWD(k)(
            read_symbol(body),
            read_side(body),
            read_price(body),
            read_quantity(body));
    }
};

struct resolve_instrument : forwards_rejections
{
    using forwards_rejections::operator();

    const symbol_table &symbols;

    auto operator()(
        auto &&k,
        std::string_view symbol,
        side direction,
        price_ticks price,
        quantity size) const
    {
        const auto entry = symbols.find(symbol);
        if (entry == symbols.end()) {
            return FWD(k)(unknown_symbol{}, symbol);
        }
        return FWD(k)(entry->second, direction, price, size);
    }
};

struct validate_price : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        if (price % inst.tick_size != 0) {
            return FWD(k)(off_tick{}, inst, direction, price, size);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

struct validate_quantity : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        if (size % inst.lot_size != 0) {
            return FWD(k)(bad_lot_size{}, inst, size);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

struct check_risk : forwards_rejections
{
    using forwards_rejections::operator();

    const position_book &positions;

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        const quantity exposure =
            positions.exposure_after(inst, direction, size);
        if (exposure > inst.position_limit) {
            return FWD(k)(risk_breach{}, exposure, inst.position_limit);
        }
        return FWD(k)(inst, direction, price, size);
    }
};

// stage 5: repairs an off_tick, forwards every other error
struct round_to_tick : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(inst, direction, price, size);
    }

    auto operator()(
        auto &&k,
        off_tick,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(
            inst, direction, nearest_tick(price, inst.tick_size), size);
    }
};

struct assign_id : forwards_rejections
{
    using forwards_rejections::operator();

    id_generator &ids;

    auto operator()(
        auto &&k,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(ids.next(), inst, direction, price, size);
    }
};

struct encode : forwards_rejections
{
    using forwards_rejections::operator();

    auto operator()(
        auto &&k,
        order_id id,
        const instrument &inst,
        side direction,
        price_ticks price,
        quantity size) const
    {
        return FWD(k)(build_wire_order(id, inst, direction, price, size));
    }
};

// ---- §6.3.3  the final step --------------------------------------------
struct submit
{
    session &out;
    reject_log &log;

    bool operator()(const wire_buffer &buffer) const
    {
        return out.write(buffer);
    }

    [[gnu::noinline]] bool
    operator()(unknown_symbol, std::string_view symbol) const
    {
        log.unknown(symbol);
        return false;
    }

    [[gnu::noinline]] bool
    operator()(risk_breach, quantity exposure, quantity limit) const
    {
        log.breach(exposure, limit);
        return false;
    }

    [[gnu::noinline]] bool
    operator()(rejection auto &&tag, auto &&...payload) const
    {
        log.rejected(FWD(tag), FWD(payload)...);
        return false;
    }
};

// ---- §6.3.4  the complete order path -----------------------------------
// The namespace keeps the book's name `log` apart from ::log of <cmath>.
namespace gateway {

extern symbol_table symbols;
extern position_book positions;
extern id_generator ids;
extern session out;
extern reject_log log;

bool on_message(byte_view bytes)
{
    // The book writes resolve_instrument{symbols}, which is ill-formed: a stage
    // with members is an aggregate whose first element is its empty base, so
    // the base needs its own {}. Likewise check_risk and assign_id.
    auto handle = pipeline{
        decode_header{},
        decode_body{},
        resolve_instrument{{}, symbols},
        validate_price{},
        round_to_tick{},
        validate_quantity{},
        check_risk{{}, positions},
        assign_id{{}, ids},
        encode{},
        submit{out, log},
    };

    return handle(bytes);  // returns bool
}

}  // namespace gateway

// ============================================================================
//  Dummy collaborators, so that the program links and runs. They do no more
//  than lets every path of the chain be taken: an order is rejected for the
//  symbol UNLISTED, a price off a tick of 5, a quantity off a lot of 10, or a
//  quantity above the position limit of 1'000'000.
//  Each one stays a real call in the chain: DUMMY keeps it from being inlined,
//  and the empty asm statements keep the compiler from deducing what it
//  returns, or that it has no effect.
// ============================================================================
#if defined(__clang__)
#define DUMMY [[gnu::noinline]]
#else
#define DUMMY [[gnu::noipa]]
#endif

template<typename T>
T opaque(T value)
{
    asm volatile("" : "+r"(value));
    return value;
}

// every symbol but UNLISTED resolves to this one instrument
const symbol_table::entry any_symbol{"ANY", instrument{1, 5, 10, 1'000'000}};

DUMMY const symbol_table::entry *
symbol_table::find(std::string_view symbol) const
{
    return opaque(symbol == "UNLISTED" ? &any_symbol + 1 : &any_symbol);
}

DUMMY const symbol_table::entry *symbol_table::end() const
{
    return opaque(&any_symbol + 1);
}

DUMMY quantity
position_book::exposure_after(const instrument &, side, quantity size) const
{
    return opaque(size);
}

DUMMY order_id id_generator::next()
{
    return opaque(order_id{1});
}

DUMMY bool session::send(const wire_buffer &)
{
    return opaque(true);
}

DUMMY wire_buffer
build_wire_order(order_id, const instrument &, side, price_ticks, quantity)
{
    wire_buffer buffer{};
    asm volatile("" : : "r"(&buffer) : "memory");
    return buffer;
}

DUMMY price_ticks nearest_tick(price_ticks price, price_ticks)
{
    return opaque(price);
}

DUMMY void reject_log::record(bad_version, std::uint16_t) const
{
    asm volatile("");
}
DUMMY void reject_log::record(truncated, std::size_t) const
{
    asm volatile("");
}
DUMMY void reject_log::record(malformed, std::size_t) const
{
    asm volatile("");
}
DUMMY void reject_log::record(bad_lot_size, const instrument &, quantity) const
{
    asm volatile("");
}
DUMMY void reject_log::record(unknown_symbol, std::string_view) const
{
    asm volatile("");
}
DUMMY void reject_log::record(risk_breach, quantity, quantity) const
{
    asm volatile("");
}

namespace gateway {

symbol_table symbols;
position_book positions;
id_generator ids;
session out;
reject_log log;

}  // namespace gateway

// an order that passes every stage: the protocol version, then zeros
int main()
{
    std::array<std::byte, header_size + body_size> message{};
    std::memcpy(message.data(), &protocol_version, sizeof protocol_version);
    return gateway::on_message(message) ? 0 : 1;
}
