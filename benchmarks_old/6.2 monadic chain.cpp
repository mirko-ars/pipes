// ============================================================================
//  The order path as a MONADIC CHAIN  --  chapter 6, sections 6.1 and 6.2
//  Compile: -std=c++23 -O2   (links and runs; the collaborators are dummies)
// ============================================================================
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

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

// ---- §6.1.2  the seven failure types -----------------------------------
struct truncated
{
    std::size_t size;
};
struct bad_version
{
    std::uint16_t version;
};
struct malformed
{
    std::size_t offset;
};
struct unknown_symbol
{
    std::string_view symbol;
};
struct off_tick
{
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};
struct bad_lot_size
{
    const instrument &inst;
    quantity size;
};
struct risk_breach
{
    quantity exposure;
    quantity limit;
};

struct reject_log
{
    void rejected(const auto &failure) const
    {
        result_work();
        record(failure);
    }

    void record(truncated) const;
    void record(bad_version) const;
    void record(malformed) const;
    void record(unknown_symbol) const;
    void record(off_tick) const;
    void record(bad_lot_size) const;
    void record(risk_breach) const;
};

// ---- chapter 3: language helpers ---------------------------------------
#define FWD(x) static_cast<decltype(x) &&>(x)

// ---- §6.2.1  one error type for the whole chain ------------------------
using reject = std::variant<
    truncated,
    bad_version,
    malformed,
    unknown_symbol,
    off_tick,
    bad_lot_size,
    risk_breach>;

// ---- §6.2.2  the packages a one-value return forces into existence -----
struct raw_order
{
    std::string_view symbol;
    side direction;
    price_ticks price;
    quantity size;
};

struct resolved_order
{
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};

struct accepted_order
{
    order_id id;
    const instrument &inst;
    side direction;
    price_ticks price;
    quantity size;
};

// ---- §6.2.3  the nine stages -------------------------------------------
struct decode_header
{
    std::expected<byte_view, reject> operator()(byte_view bytes) const
    {
        if (bytes.size() < header_size) {
            return std::unexpected{truncated{bytes.size()}};
        }

        const auto version = read_version(bytes);
        if (version != protocol_version) {
            return std::unexpected{bad_version{version}};
        }

        return bytes.subspan(header_size);
    }
};

struct decode_body
{
    std::expected<raw_order, reject> operator()(byte_view body) const
    {
        if (body.size() != body_size) {
            return std::unexpected{malformed{body.size()}};
        }
        return raw_order{
            read_symbol(body),
            read_side(body),
            read_price(body),
            read_quantity(body)};
    }
};

struct resolve_instrument
{
    const symbol_table &symbols;

    std::expected<resolved_order, reject> operator()(raw_order order) const
    {
        const auto entry = symbols.find(order.symbol);
        if (entry == symbols.end()) {
            return std::unexpected{unknown_symbol{order.symbol}};
        }
        return resolved_order{
            entry->second, order.direction, order.price, order.size};
    }
};

struct validate_price
{
    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        if (order.price % order.inst.tick_size != 0) {
            return std::unexpected{
                off_tick{order.inst, order.direction, order.price, order.size}};
        }
        return order;
    }
};

struct validate_quantity
{
    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        if (order.size % order.inst.lot_size != 0) {
            return std::unexpected{bad_lot_size{order.inst, order.size}};
        }
        return order;
    }
};

struct check_risk
{
    const position_book &positions;

    std::expected<resolved_order, reject> operator()(resolved_order order) const
    {
        const quantity exposure =
            positions.exposure_after(order.inst, order.direction, order.size);
        if (exposure > order.inst.position_limit) {
            return std::unexpected{
                risk_breach{exposure, order.inst.position_limit}};
        }
        return order;
    }
};

// stage 5, joined with or_else: it receives the whole error type
struct round_to_tick
{
    std::expected<resolved_order, reject> operator()(reject r) const
    {
        if (const auto *tick = std::get_if<off_tick>(&r)) {
            return resolved_order{
                tick->inst,
                tick->direction,
                nearest_tick(tick->price, tick->inst.tick_size),
                tick->size};
        }
        return std::unexpected{std::move(r)};
    }
};

struct assign_id
{
    id_generator &ids;

    accepted_order operator()(resolved_order order) const
    {
        return accepted_order{
            ids.next(), order.inst, order.direction, order.price, order.size};
    }
};

struct encode
{
    wire_buffer operator()(accepted_order order) const
    {
        return build_wire_order(
            order.id, order.inst, order.direction, order.price, order.size);
    }
};

// ---- §6.2.4  the chain -------------------------------------------------
// The namespace keeps the book's name `log` apart from ::log of <cmath>.
namespace gateway {

extern symbol_table symbols;
extern position_book positions;
extern id_generator ids;
extern session out;
extern reject_log log;

bool handle(byte_view bytes)
{
    const auto result = decode_header{}(bytes)
                            .and_then(decode_body{})
                            .and_then(resolve_instrument{symbols})
                            .and_then(validate_price{})
                            .or_else(round_to_tick{})
                            .and_then(validate_quantity{})
                            .and_then(check_risk{positions})
                            .transform(assign_id{ids})
                            .transform(encode{});

    if (!result) {
        std::visit([&](auto &&r) { log.rejected(FWD(r)); }, result.error());
        return false;
    }
    return out.write(*result);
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

DUMMY void reject_log::record(truncated) const
{
    asm volatile("");
}
DUMMY void reject_log::record(bad_version) const
{
    asm volatile("");
}
DUMMY void reject_log::record(malformed) const
{
    asm volatile("");
}
DUMMY void reject_log::record(unknown_symbol) const
{
    asm volatile("");
}
DUMMY void reject_log::record(off_tick) const
{
    asm volatile("");
}
DUMMY void reject_log::record(bad_lot_size) const
{
    asm volatile("");
}
DUMMY void reject_log::record(risk_breach) const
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
    return gateway::handle(message) ? 0 : 1;
}
