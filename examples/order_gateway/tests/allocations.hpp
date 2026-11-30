// Counts every allocation of a program that links counting_new.cpp, so that a
// test can show that handling an order allocates nothing, the first condition
// of zero overhead.
#pragma once

#include <cstddef>

#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"

namespace gateway {

// The number of allocations so far.
std::size_t allocations();

// The number of allocations while OrderPath, connected to fresh collaborators,
// handles bytes. Catch2 may allocate when it enters a section, so call this
// within one section.
template<typename OrderPath, auto Handle = &OrderPath::handle>
std::size_t allocations_while_handling(byte_view bytes)
{
    auto c = make_collaborators();
    const auto path = connect<OrderPath>(c);

    const std::size_t before = allocations();
    (path.*Handle)(bytes);
    return allocations() - before;
}

}  // namespace gateway
