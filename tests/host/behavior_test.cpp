// PAT-05, ERR-04, LIF-*: fakes, preconditions and lifetimes.
#include <array>
#include <cstddef>
#include <span>

#include <gtest/gtest.h>

#include "fake_accelerometer.hpp"
#include <ceg/accelerometer.hpp>
#include <ceg/expects.hpp>
#include <ceg/lifetime.hpp>

namespace
{
using data = ceg::accelerometer::data;

TEST(tap_detector, detects_a_jump_on_any_axis)
{
    constexpr std::array samples{data{0, 0, 1}, data{0, 0, 1}, data{0.6F, 0, 1},
                                 data{0.6F, 0, 1}};
    ceg::testing::fake_accelerometer accel(samples);
    ceg::tap_detector detector(accel);
    EXPECT_FALSE(detector.run()); // first sample sets the baseline
    EXPECT_FALSE(detector.run());
    EXPECT_TRUE(detector.run());
    EXPECT_FALSE(detector.run());
    EXPECT_FALSE(detector.run()); // the fake repeats its last sample
}

TEST(tap_detector, change_at_threshold_is_not_a_tap)
{
    constexpr std::array samples{data{0, 0, 0}, data{0, 0.5F, 0}};
    ceg::testing::fake_accelerometer accel(samples);
    ceg::tap_detector detector(accel);
    EXPECT_FALSE(detector.run());
    EXPECT_FALSE(detector.run());
}

TEST(fake_accelerometer, rejects_an_empty_script)
{
    EXPECT_DEATH(ceg::testing::fake_accelerometer(std::span<const data>{}),
                 "fatal_error");
}

TEST(expects, failure_reports_the_caller_location)
{
    EXPECT_DEATH(ceg::expects(false),
                 "fatal_error: .*behavior_test\\.cpp:[0-9]+");
}

struct fake_channel
{
    bool running = false;
    std::size_t started_with = 0;
    void start(std::span<const std::byte> buffer)
    {
        running = true;
        started_with = buffer.size();
    }
    [[nodiscard]] bool busy() const
    {
        return running;
    }
};

TEST(dma_tx, refuses_to_restart_while_busy)
{
    fake_channel channel;
    ceg::dma_tx tx(channel);
    std::array<std::byte, 8> buffer{};
    EXPECT_EQ(tx.start({}).error(), ceg::dma_error::empty);
    EXPECT_TRUE(tx.start(buffer).has_value());
    EXPECT_EQ(channel.started_with, 8U);
    EXPECT_EQ(tx.start(buffer).error(), ceg::dma_error::busy);
}

struct recorder final : ceg::listener
{
    int last = 0;
    int count = 0;
    void notify(int value) noexcept override
    {
        last = value;
        ++count;
    }
};

TEST(subscription, unregisters_when_it_goes_out_of_scope)
{
    ceg::publisher<2> pub;
    recorder a;
    {
        const ceg::publisher<2>::subscription sub(pub, a);
        ASSERT_TRUE(sub.active());
        pub.publish(7);
    }
    pub.publish(8);
    EXPECT_EQ(a.count, 1);
    EXPECT_EQ(a.last, 7);
}

TEST(subscription, reports_a_full_registry)
{
    ceg::publisher<1> pub;
    recorder a;
    recorder b;
    const ceg::publisher<1>::subscription first(pub, a);
    const ceg::publisher<1>::subscription second(pub, b);
    EXPECT_TRUE(first.active());
    EXPECT_FALSE(second.active());
    pub.publish(1);
    EXPECT_EQ(b.count, 0);
}

} // namespace
