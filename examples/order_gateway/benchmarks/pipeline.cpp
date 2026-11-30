// The order path as a PIPELINE of the library's pipes:
// examples/order_gateway/src/piped, run against the benchmark's opaque
// collaborators.
//
// Two benchmarks build this file. By default the library's call operators carry
// ALWAYS_INLINE, and the file is pipeline_library_inlining: the composition is
// transparent to the inliner, with no annotation in the stages. Built with
// -DPIPES_ALWAYS_INLINE=0, it is pipeline: the library without annotations,
// leaving every inlining decision to the compiler.
#include "examples/order_gateway/benchmarks/opaque_collaborators.hpp"
#include "examples/order_gateway/src/domain/collaborators.hpp"
#include "examples/order_gateway/src/domain/data.hpp"
#include "examples/order_gateway/src/piped/order_path.hpp"

namespace FORMULATION_NAMESPACE {

bool handle(gateway::byte_view bytes)
{
    using order_path = gateway::piped::basic_order_path<collaborators>;
    return gateway::connect<order_path>(dummies).handle(bytes);
}

}  // namespace FORMULATION_NAMESPACE
