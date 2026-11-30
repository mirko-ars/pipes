#pragma once

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief Passes its arguments to the continuation unchanged.
 *
 * `identity{}(k, args...)` is `k(args...)`: the neutral element of composition.
 */
struct identity
{
    ALWAYS_INLINE
    constexpr auto operator()(auto &&k, auto &&...args) const
        RETURNS(FWD(k)(FWD(args)...))
};

}  // namespace pipes
