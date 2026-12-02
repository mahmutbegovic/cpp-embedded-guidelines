#ifndef CEG_UNITS_HPP
#define CEG_UNITS_HPP

#include <cstdint>
#include <limits>
#include <utility>

#include <ceg/expects.hpp>

namespace ceg::units
{

// [unit]
template <typename T, typename Tag> class unit
{
  public:
    explicit constexpr unit(T val) noexcept : val_(val)
    {
    }
    [[nodiscard]] constexpr T get() const noexcept
    {
        return val_;
    }

  private:
    T val_;
};

using millivolts = unit<std::int32_t, struct millivolts_tag>;
using milliohms = unit<std::int32_t, struct milliohms_tag>;
using microamps = unit<std::int32_t, struct microamps_tag>;

// Ohm's law in these units: mV / mOhm = A = 1'000'000 uA. The product fits
// in 64 bits for any 32-bit operands; the quotient may not fit in 32 bits.
// Zero resistance and an unrepresentable current are caller bugs (ERR-04).
constexpr microamps operator/(millivolts v, milliohms r) noexcept
{
    expects(r.get() != 0);
    const auto ua = static_cast<std::int64_t>(v.get()) * 1'000'000 / r.get();
    expects(std::in_range<std::int32_t>(ua));
    return microamps(static_cast<std::int32_t>(ua));
}
// [unit]

// [unit_literal]
// Not constexpr: reaching it during constant evaluation is a compile error.
[[noreturn]] void literal_out_of_range();

consteval millivolts operator""_mV(unsigned long long v)
{
    if(v > static_cast<unsigned long long>(
               std::numeric_limits<std::int32_t>::max()))
    {
        literal_out_of_range();
    }
    return millivolts(static_cast<std::int32_t>(v));
}
// [unit_literal]

} // namespace ceg::units

#endif // CEG_UNITS_HPP
