// TYP-01, TYP-02, TYP-05, CT-02: checked conversions, BLE timing, units and
// MAC address parsing.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include <ceg/ble_timing.hpp>
#include <ceg/checked.hpp>
#include <ceg/mac_address.hpp>
#include <ceg/units.hpp>

namespace
{
using namespace std::chrono_literals;

TEST(checked_narrow, accepts_values_in_range_only)
{
    EXPECT_EQ(ceg::checked_narrow<std::uint8_t>(255), 255);
    EXPECT_FALSE(ceg::checked_narrow<std::uint8_t>(256).has_value());
    EXPECT_FALSE(ceg::checked_narrow<std::uint8_t>(-1).has_value());
    EXPECT_EQ(ceg::checked_narrow<std::int8_t>(-128), -128);
    EXPECT_FALSE(ceg::checked_narrow<std::int32_t>(0x8000'0000U).has_value());
    static_assert(ceg::checked_narrow<std::uint16_t>(65535U).has_value());
}

TEST(checked_round, rounds_then_checks_range)
{
    using ceg::rounding;
    EXPECT_EQ(
        ceg::checked_round<std::int32_t>(2.5, rounding::nearest_away_from_zero),
        3);
    EXPECT_EQ(ceg::checked_round<std::int32_t>(
                  -2.5, rounding::nearest_away_from_zero),
              -3);
    EXPECT_EQ(ceg::checked_round<std::int32_t>(2.9, rounding::toward_zero), 2);
    EXPECT_EQ(ceg::checked_round<std::uint8_t>(
                  255.4, rounding::nearest_away_from_zero),
              255);
    EXPECT_FALSE(ceg::checked_round<std::uint8_t>(
        255.5, rounding::nearest_away_from_zero));
    EXPECT_FALSE(ceg::checked_round<std::uint8_t>(
        -0.6, rounding::nearest_away_from_zero));
    EXPECT_EQ(ceg::checked_round<std::uint8_t>(
                  -0.4, rounding::nearest_away_from_zero),
              0);
}

TEST(checked_round, rejects_non_finite_and_boundary_values)
{
    using ceg::rounding;
    constexpr auto inf = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(ceg::checked_round<std::int32_t>(inf, rounding::toward_zero));
    EXPECT_FALSE(
        ceg::checked_round<std::int32_t>(std::nan(""), rounding::toward_zero));
    // 2^31 isn't representable in int32; -2^31 is.
    EXPECT_FALSE(
        ceg::checked_round<std::int32_t>(2147483648.0, rounding::toward_zero));
    EXPECT_EQ(
        ceg::checked_round<std::int32_t>(-2147483648.0, rounding::toward_zero),
        std::numeric_limits<std::int32_t>::min());
    // float can't represent 2^31 - 1; the largest float below 2^31 converts.
    EXPECT_FALSE(
        ceg::checked_round<std::int32_t>(2147483648.0F, rounding::toward_zero));
    EXPECT_EQ(
        ceg::checked_round<std::int32_t>(2147483520.0F, rounding::toward_zero),
        2147483520);
    EXPECT_EQ(ceg::checked_round<std::int64_t>(-9223372036854775808.0,
                                               rounding::toward_zero),
              std::numeric_limits<std::int64_t>::min());
    EXPECT_FALSE(ceg::checked_round<std::uint64_t>(18446744073709551616.0,
                                                   rounding::toward_zero));
}

TEST(ble_timing, connection_interval_in_1250_us_units)
{
    using ceg::ble::conn_interval;
    using ceg::ble::timing_error;
    EXPECT_EQ(conn_interval::from(7500us)->units(), 6);
    EXPECT_EQ(conn_interval::from(4s)->units(), 3200);
    EXPECT_EQ(conn_interval::from(30ms)->units(), 24);
    EXPECT_EQ(conn_interval::from(7499us).error(),
              timing_error::not_a_multiple_of_unit);
    EXPECT_EQ(conn_interval::from(6250us).error(), timing_error::out_of_range);
    EXPECT_EQ(conn_interval::from(4001250us).error(),
              timing_error::out_of_range);
    EXPECT_EQ(conn_interval::from(-1250us).error(), timing_error::out_of_range);
    static_assert(conn_interval::from(30ms).has_value());
}

TEST(ble_timing, supervision_timeout_in_10_ms_units)
{
    using ceg::ble::supervision_timeout;
    using ceg::ble::timing_error;
    EXPECT_EQ(supervision_timeout::from(100ms)->units(), 10);
    EXPECT_EQ(supervision_timeout::from(32s)->units(), 3200);
    EXPECT_EQ(supervision_timeout::from(90ms).error(),
              timing_error::out_of_range);
    EXPECT_EQ(supervision_timeout::from(105ms).error(),
              timing_error::not_a_multiple_of_unit);
}

TEST(ble_timing, connection_parameters_require_min_not_above_max)
{
    using namespace ceg::ble;
    const auto lo = *conn_interval::from(15ms);
    const auto hi = *conn_interval::from(30ms);
    const auto timeout = *supervision_timeout::from(4s);
    EXPECT_TRUE(make_conn_params(lo, hi, timeout).has_value());
    EXPECT_TRUE(make_conn_params(lo, lo, timeout).has_value());
    EXPECT_EQ(make_conn_params(hi, lo, timeout).error(),
              timing_error::min_greater_than_max);
}

TEST(units, ohms_law)
{
    using namespace ceg::units;
    constexpr auto current = 3300_mV / milliohms(1'000'000);
    static_assert(current.get() == 3300);
    EXPECT_EQ((millivolts(5) / milliohms(2)).get(), 2'500'000);
}

TEST(units, division_by_zero_resistance_is_a_fail_stop)
{
    using namespace ceg::units;
    EXPECT_DEATH(static_cast<void>(millivolts(1) / milliohms(0)),
                 "fatal_error");
}

TEST(units, unrepresentable_current_is_a_fail_stop)
{
    using namespace ceg::units;
    EXPECT_DEATH(static_cast<void>(millivolts(3300) / milliohms(1)),
                 "fatal_error");
}

TEST(mac_address, parses_exactly_six_hex_octets)
{
    const auto mac = ceg::parse_mac("00:1a:2B:3c:4D:5e");
    ASSERT_TRUE(mac.has_value());
    EXPECT_EQ(mac->bytes, (std::array<std::uint8_t, 6>{0x00, 0x1A, 0x2B, 0x3C,
                                                       0x4D, 0x5E}));
    static_assert(ceg::mac("FF:FF:FF:FF:FF:FF").bytes[5] == 0xFF);
}

TEST(mac_address, rejects_malformed_input)
{
    for(const char *bad :
        {"", "00:1a:2b:3c:4d", "00:1a:2b:3c:4d:5e:", "00-1a-2b-3c-4d-5e",
         "0G:1a:2b:3c:4d:5e", "00:1a:2b:3c:4d:5G", "+0:1a:2b:3c:4d:5e",
         "-0:1a:2b:3c:4d:5e", " 0:1a:2b:3c:4d:5e", "00:1a:2b:3c:4d:5e0",
         "001:a:2b:3c:4d:5e"})
    {
        EXPECT_FALSE(ceg::parse_mac(bad).has_value()) << bad;
    }
}

} // namespace
