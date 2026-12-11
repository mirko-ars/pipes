// ============================================================================
//  The order path as the IMPERATIVE BASELINE  --  chapter 6, section 6.1
//  Compile: -std=c++23 -O2   (links and runs; the collaborators are dummies)
// ============================================================================
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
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

// ---- §6.1.3  the imperative baseline -----------------------------------
// The namespace keeps the book's name `log` apart from ::log of <cmath>.
namespace gateway {

extern symbol_table symbols;
extern position_book positions;
extern id_generator ids;
extern session out;
extern reject_log log;

bool handle(byte_view bytes)
{
    if (bytes.size() < header_size) {
        log.rejected(truncated{bytes.size()});
        return false;
    }
    const auto version = read_version(bytes);
    if (version != protocol_version) {
        log.rejected(bad_version{version});
        return false;
    }
    const auto body = bytes.subspan(header_size);

    if (body.size() != body_size) {
        log.rejected(malformed{body.size()});
        return false;
    }
    const auto symbol = read_symbol(body);
    const auto direction = read_side(body);
    auto price = read_price(body);
    const auto size = read_quantity(body);

    const auto entry = symbols.find(symbol);
    if (entry == symbols.end()) {
        log.rejected(unknown_symbol{symbol});
        return false;
    }
    const instrument &inst = entry->second;

    if (price % inst.tick_size != 0) {
        price = nearest_tick(price, inst.tick_size);
    }

    if (size % inst.lot_size != 0) {
        log.rejected(bad_lot_size{inst, size});
        return false;
    }

    const quantity exposure = positions.exposure_after(inst, direction, size);
    if (exposure > inst.position_limit) {
        log.rejected(risk_breach{exposure, inst.position_limit});
        return false;
    }

    const order_id id = ids.next();
    return out.write(build_wire_order(id, inst, direction, price, size));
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
