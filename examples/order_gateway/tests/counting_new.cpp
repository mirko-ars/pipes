// Replaces the global operator new and delete with ones that count.
#include <cstddef>
#include <cstdlib>
#include <new>

#include "examples/order_gateway/tests/allocations.hpp"

namespace {

std::size_t count = 0;

}  // namespace

std::size_t gateway::allocations()
{
    return count;
}

void *operator new(std::size_t size)
{
    ++count;
    if (void *p = std::malloc(size == 0 ? 1 : size)) {
        return p;
    }
    throw std::bad_alloc{};
}

void operator delete(void *p) noexcept
{
    std::free(p);
}

void operator delete(void *p, std::size_t) noexcept
{
    std::free(p);
}
