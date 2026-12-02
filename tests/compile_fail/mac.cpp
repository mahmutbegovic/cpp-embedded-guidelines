// CT-02: a MAC address literal is validated at compile time.
#include <ceg/mac_address.hpp>

[[maybe_unused]] constexpr auto c_ok = ceg::mac("00:1a:2B:3c:4D:5e");

#if CEG_CASE == 1 // not a hex digit
[[maybe_unused]] constexpr auto c_bad = ceg::mac("00:1a:2B:3c:4D:5G");
#elif CEG_CASE == 2 // too short
[[maybe_unused]] constexpr auto c_bad = ceg::mac("00:1a:2B:3c:4D");
#elif CEG_CASE == 3 // wrong separator
[[maybe_unused]] constexpr auto c_bad = ceg::mac("00-1a-2B-3c-4D-5e");
#endif
