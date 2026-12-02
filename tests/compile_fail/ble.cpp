// TYP-01, CT-02: BLE timing types.
#include <chrono>

#include <ceg/ble_timing.hpp>

using namespace std::chrono_literals;
using namespace ceg::ble;

[[maybe_unused]] constexpr auto c_ok = conn_interval::from(30ms);
static_assert(c_ok.has_value());

#if CEG_CASE == 1 // a raw unit count can't be passed off as an interval
[[maybe_unused]] constexpr conn_interval c_bad{24};
#elif CEG_CASE == 2 // an interval isn't a supervision timeout
[[maybe_unused]] constexpr supervision_timeout c_bad =
    *conn_interval::from(30ms);
#elif CEG_CASE == 3 // a constant that isn't valid fails at compile time
static_assert(conn_interval::from(31ms).has_value());
#endif
