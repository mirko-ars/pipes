// Rejections: how a pipe reports a failure through its continuation.
#pragma once

#include <concepts>
#include <type_traits>

#include <pipes/core/language.hpp>

namespace pipes {

/**
 * @brief The base of every rejection tag.
 *
 * A pipe rejects by calling its continuation with a tag derived from error_tag,
 * followed by the values that describe the failure, in place of its ordinary
 * output. Define one empty tag per kind of failure; a later stage or the sink
 * tells them apart by overloading on the tag.
 *
 * @code
 * struct out_of_range : pipes::error_tag
 * {};
 *
 * return FWD(k)(out_of_range{}, value, limit);
 * @endcode
 */
struct error_tag
{};

/**
 * @brief Holds when @p T, without reference and cv-qualifiers, derives from
 *        error_tag.
 *
 * A stage or a sink uses it to accept any rejection:
 *
 * @code
 * bool operator()(pipes::rejection auto &&tag, auto &&...payload) const
 * @endcode
 */
template<typename T>
concept rejection = std::derived_from<std::remove_cvref_t<T>, error_tag>;

/**
 * @brief Passes a rejection on unchanged.
 *
 * `forwards_rejections{}(k, tag, payload...)` is `k(tag, payload...)`. A stage
 * inherits it and brings in its overload with a using-declaration, so that the
 * rejections of earlier stages pass through the stage to the sink. A stage that
 * derives from it and has members is an aggregate whose first element is the
 * empty base: initialize it with `{}` for the base, as in
 * `check_range{{}, bounds}`.
 *
 * @code
 * struct check_range : pipes::forwards_rejections
 * {
 *     using pipes::forwards_rejections::operator();
 *
 *     auto operator()(auto &&k, long value) const { ... }
 * };
 * @endcode
 */
struct forwards_rejections
{
    ALWAYS_INLINE
    constexpr auto
    operator()(auto &&k, rejection auto &&tag, auto &&...payload) const
        RETURNS(FWD(k)(FWD(tag), FWD(payload)...))
};

}  // namespace pipes
