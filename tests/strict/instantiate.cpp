// Instantiates the example headers under the first-party firmware flags
// (strict warnings, no exceptions, no RTTI), so that a warning in a template
// fails the build. It is also the translation unit through which clang-tidy
// checks the headers (STY-03). Nothing here runs.
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include <ceg/accelerometer.hpp>
#include <ceg/ble_timing.hpp>
#include <ceg/checked.hpp>
#include <ceg/lifetime.hpp>
#include <ceg/mac_address.hpp>
#include <ceg/mailbox.hpp>
#include <ceg/modem.hpp>
#include <ceg/reg.hpp>
#include <ceg/sequencer.hpp>
#include <ceg/uart.hpp>
#include <ceg/units.hpp>
#include <ceg/wire.hpp>

namespace ceg::strict
{
namespace
{
struct null_irq
{
    using state_type = std::uint32_t;
    static state_type save_and_disable() noexcept
    {
        return 0;
    }
    static void restore(state_type /*state*/) noexcept
    {
    }
};

struct null_bus
{
    template <typename T> static T load(std::uintptr_t /*address*/) noexcept
    {
        return T{};
    }
    template <typename T>
    static void store(std::uintptr_t /*address*/, T /*value*/) noexcept
    {
    }
};

constexpr unsigned c_level_position = 4;
constexpr unsigned c_level_width = 4;
constexpr unsigned c_flag1c_position = 8;
constexpr unsigned c_flag0c_position = 9;

struct layout16
{
    using value_type = std::uint16_t;
    using access = hw::read_write;
    static constexpr std::uintptr_t c_address = 0x1000;
    static constexpr value_type c_rw_mask = 0x00FF;
    static constexpr value_type c_w1c_mask = 0x0100;
    static constexpr value_type c_w0c_mask = 0x0200;
    static constexpr value_type c_reserved_value = 0x4000;
    static constexpr bool c_read_has_side_effects = false;
};
using reg16 = hw::reg<layout16, null_bus>;
struct level
    : hw::field<layout16, hw::rw_field, c_level_position, c_level_width>
{
    enum class value : std::uint16_t
    {
        low = 0,
        high = 15
    };
};
struct flag1c : hw::field<layout16, hw::w1c_field, c_flag1c_position, 1>
{
    enum class value : std::uint16_t
    {
    };
};
struct flag0c : hw::field<layout16, hw::w0c_field, c_flag0c_position, 1>
{
    enum class value : std::uint16_t
    {
    };
};

class channel
{
  public:
    void start(std::span<const std::byte> buffer) noexcept
    {
        started_ = !buffer.empty();
    }
    [[nodiscard]] bool busy() const noexcept
    {
        return started_;
    }

  private:
    bool started_ = false;
};

void noop() noexcept
{
}

constexpr float c_half_float = 0.5F;
constexpr double c_half_double = 0.5;
constexpr std::int32_t c_load_milliohms = 1000;

// Returns a value derived from every result, so nothing is discarded.
[[maybe_unused]] int exercise(uart &port, accelerometer &accel,
                              std::span<const std::byte> in) noexcept
{
    using std::chrono::milliseconds;
    using std::chrono::seconds;
    using units::milliohms;
    using units::millivolts;

    int checks = 0;
    const auto count = [&checks](bool ok) noexcept { checks += ok ? 1 : 0; };

    mailbox<std::uint32_t, null_irq> box;
    box.post(1);
    count(box.take().has_value());
    atomic_word_mailbox word;
    word.post(1);
    count(word.take().has_value());

    sequencer<4, null_irq> seq;
    count(seq.add({.run = noop, .priority = 1}));
    count(seq.run_one());

    reg16::set<level>(level::value::high);
    reg16::clear<flag1c>();
    reg16::clear<flag0c>();
    count(reg16::read() != 0);

    count(checked_narrow<std::uint8_t>(in.size()).has_value());
    count(checked_round<std::int16_t>(c_half_float, rounding::toward_zero)
              .has_value());
    count(checked_round<std::uint32_t>(c_half_double,
                                       rounding::nearest_away_from_zero)
              .has_value());

    constexpr auto c_interval = ble::conn_interval::from(milliseconds{30});
    constexpr auto c_timeout = ble::supervision_timeout::from(seconds{4});
    static_assert(c_interval && c_timeout);
    count(ble::make_conn_params(*c_interval, *c_interval, *c_timeout)
              .has_value());

    count(
        (millivolts(in.empty() ? 0 : 1) / milliohms(c_load_milliohms)).get() ==
        0);
    count(parse_mac("00:11:22:33:44:55").has_value());
    count(decode_header(in).has_value());

    modem<uart> mdm(port);
    count(mdm.init().has_value());

    tap_detector detector(accel);
    count(detector.run());

    channel ch;
    dma_tx tx(ch);
    count(tx.start(in).has_value());

    publisher<2> pub;
    pub.publish(checks);
    return checks;
}

} // namespace
} // namespace ceg::strict
