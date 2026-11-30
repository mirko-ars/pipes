// The collaborators of the order path: the symbol table, the position book,
// the order ids, the session and the reject log. They keep what they are given
// in place, without allocating, so that a test can show that the order path
// itself allocates nothing.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/domain/output_format.hpp"

namespace gateway {

using symbol_table = std::map<std::string, instrument, std::less<>>;

struct position_book
{
    std::map<std::uint32_t, quantity> positions;

    quantity
    exposure_after(const instrument &inst, side direction, quantity size) const
    {
        const auto entry = positions.find(inst.id);
        const quantity current = entry == positions.end() ? 0 : entry->second;
        const quantity after =
            direction == side::buy ? current + size : current - size;
        return after < 0 ? -after : after;
    }
};

struct id_generator
{
    order_id last = 0;

    order_id next()
    {
        return ++last;
    }
};

struct session
{
    wire_buffer last{};
    int writes = 0;

    bool write(const wire_buffer &buffer)
    {
        last = buffer;
        ++writes;
        return true;
    }
};

// The name of a failure's type without its namespaces: "truncated" for both
// gateway::truncated and gateway::piped::truncated. The formulations have
// failure types of their own, and this name is what they have in common. It
// is read from the compiler's name for this function, which names T, and
// points into it, so it allocates nothing. It suits types that are not
// templates.
template<typename T>
constexpr std::string_view describe(const T &)
{
    // clang: "... describe(const T &) [T = gateway::truncated]"
    // GCC:   "... describe(const T &) [with T = gateway::truncated; ...]"
    constexpr std::string_view signature = __PRETTY_FUNCTION__;
    constexpr auto first = signature.find("T = ") + 4;
    constexpr auto last = signature.find_first_of(";]", first);
    constexpr auto qualified = signature.substr(first, last - first);
    constexpr auto colons = qualified.rfind("::");
    return colons == std::string_view::npos ? qualified
                                            : qualified.substr(colons + 2);
}

// Records why the last order was rejected, by the name of its failure type.
struct reject_log
{
    std::string_view last;
    int rejections = 0;

    // A failure object (imperative and monadic), or a rejection tag followed
    // by its payload (pipes).
    void rejected(const auto &r, const auto &...)
    {
        record(describe(r));
    }
    void unknown(std::string_view)
    {
        record("unknown_symbol");
    }
    void breach(quantity, quantity)
    {
        record("risk_breach");
    }

    void record(std::string_view reason)
    {
        last = reason;
        ++rejections;
    }
};

// Everything one formulation runs against: two instruments and one open
// position.
struct collaborators
{
    symbol_table symbols;
    position_book positions;
    id_generator ids;
    session out;
    reject_log log;
};

inline collaborators make_collaborators()
{
    collaborators c;
    c.symbols.emplace("ACME", instrument{1, 25, 100, 10'000});
    c.symbols.emplace("GLOBEX", instrument{2, 5, 10, 500});
    c.positions.positions[2] = 450;
    return c;
}

// Every formulation is an aggregate of references to the collaborators: these,
// or the benchmark's, which have the same members.
template<typename OrderPath, typename Collaborators>
OrderPath connect(Collaborators &c)
{
    return OrderPath{c.symbols, c.positions, c.ids, c.out, c.log};
}

}  // namespace gateway
