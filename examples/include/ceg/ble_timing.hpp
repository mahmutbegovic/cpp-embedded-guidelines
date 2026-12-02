#ifndef CEG_BLE_TIMING_HPP
#define CEG_BLE_TIMING_HPP

#include <chrono>
#include <cstdint>
#include <expected>

namespace ceg::ble
{

enum class timing_error
{
    not_a_multiple_of_unit,
    out_of_range,
    min_greater_than_max
};

// [ble_time]
// A BLE timing parameter: a count of fixed-size units within a range set by
// the Bluetooth Core Specification. Construction checks both; the tag makes
// each parameter a distinct type.
template <std::int64_t UnitMicroseconds, std::uint16_t MinUnits,
          std::uint16_t MaxUnits, typename Tag>
class ble_time
{
  public:
    [[nodiscard]] static constexpr std::expected<ble_time, timing_error>
    from(std::chrono::microseconds t) noexcept
    {
        if(t.count() % UnitMicroseconds != 0)
        {
            return std::unexpected(timing_error::not_a_multiple_of_unit);
        }
        const auto units = t.count() / UnitMicroseconds;
        if(units < MinUnits || units > MaxUnits)
        {
            return std::unexpected(timing_error::out_of_range);
        }
        return ble_time(static_cast<std::uint16_t>(units));
    }

    [[nodiscard]] constexpr std::uint16_t units() const noexcept
    {
        return units_;
    }

    friend constexpr auto operator<=>(ble_time, ble_time) = default;

  private:
    explicit constexpr ble_time(std::uint16_t units) noexcept : units_(units)
    {
    }

    std::uint16_t units_;
};

// Ranges from the Bluetooth Core Specification (HCI LE Create Connection).
inline constexpr std::int64_t c_conn_interval_unit_us = 1250;
inline constexpr std::uint16_t c_conn_interval_min = 0x0006; // 7.5 ms
inline constexpr std::uint16_t c_conn_interval_max = 0x0C80; // 4 s
inline constexpr std::int64_t c_supervision_timeout_unit_us = 10'000;
inline constexpr std::uint16_t c_supervision_timeout_min = 0x000A; // 100 ms
inline constexpr std::uint16_t c_supervision_timeout_max = 0x0C80; // 32 s

using conn_interval = ble_time<c_conn_interval_unit_us, c_conn_interval_min,
                               c_conn_interval_max, struct conn_interval_tag>;
using supervision_timeout =
    ble_time<c_supervision_timeout_unit_us, c_supervision_timeout_min,
             c_supervision_timeout_max, struct supervision_timeout_tag>;
// [ble_time]

// [conn_params]
struct conn_params
{
    conn_interval interval_min;
    conn_interval interval_max;
    supervision_timeout timeout;
};

[[nodiscard]] constexpr std::expected<conn_params, timing_error>
make_conn_params(conn_interval min, conn_interval max,
                 supervision_timeout timeout) noexcept
{
    if(min > max)
    {
        return std::unexpected(timing_error::min_greater_than_max);
    }
    return conn_params{
        .interval_min = min, .interval_max = max, .timeout = timeout};
}
// [conn_params]

} // namespace ceg::ble

#endif // CEG_BLE_TIMING_HPP
