#ifndef CEG_CHECKED_HPP
#define CEG_CHECKED_HPP

#include <cmath>
#include <concepts>
#include <limits>
#include <optional>
#include <utility>

namespace ceg
{

// [checked_narrow]
// Converts between integer types only if the value is representable.
template <std::integral To, std::integral From>
[[nodiscard]] constexpr std::optional<To> checked_narrow(From value) noexcept
{
    if(!std::in_range<To>(value))
    {
        return std::nullopt;
    }
    return static_cast<To>(value);
}
// [checked_narrow]

// [checked_round]
enum class rounding
{
    nearest_away_from_zero,
    toward_zero
};

// Converts a floating-point value to an integer type only if it is finite
// and, after the stated rounding, representable.
template <std::integral To, std::floating_point From>
[[nodiscard]] std::optional<To> checked_round(From value,
                                              rounding mode) noexcept
{
    if(!std::isfinite(value))
    {
        return std::nullopt;
    }
    const From rounded =
        mode == rounding::toward_zero ? std::trunc(value) : std::round(value);

    // 2^digits is exactly representable in From, so these comparisons are
    // exact even where max() itself is not.
    constexpr int c_digits = std::numeric_limits<To>::digits;
    const From upper = std::ldexp(From{1}, c_digits);
    const From lower = std::is_signed_v<To> ? -upper : From{0};
    if(rounded < lower || rounded >= upper)
    {
        return std::nullopt;
    }
    return static_cast<To>(rounded);
}
// [checked_round]

} // namespace ceg

#endif // CEG_CHECKED_HPP
