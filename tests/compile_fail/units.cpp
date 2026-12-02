// TYP-01, TYP-02, TYP-03: strong types reject misuse at compile time.
#include <ceg/units.hpp>

using namespace ceg::units;

[[maybe_unused]] constexpr millivolts c_ok = 3300_mV;

#if CEG_CASE == 1 // implicit construction from a raw number
[[maybe_unused]] constexpr millivolts c_bad = 3300;
#elif CEG_CASE == 2 // one unit where another is expected
[[maybe_unused]] constexpr milliohms c_bad = millivolts(3300);
#elif CEG_CASE == 3 // a cross-unit operation that isn't defined
[[maybe_unused]] constexpr auto c_bad = millivolts(1) / millivolts(1);
#elif CEG_CASE == 4 // literal out of range
[[maybe_unused]] constexpr millivolts c_bad = 3'000'000'000_mV;
#endif
