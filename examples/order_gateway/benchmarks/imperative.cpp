// The order path as the IMPERATIVE BASELINE:
// examples/order_gateway/src/imperative, run against the benchmark's opaque
// collaborators.
#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/imperative/order_path.hpp"

namespace FORMULATION_NAMESPACE {

bool handle(gateway::byte_view bytes)
{
    using order_path = gateway::imperative::basic_order_path<collaborators>;
    return gateway::connect<order_path>(dummies).handle(bytes);
}

}  // namespace FORMULATION_NAMESPACE
