// Compliant firmware fixture: uses the example code under the firmware
// profile (C++23, no heap, no exceptions, no RTTI), links with the heap
// guard, and must link in Debug and in MinSizeRel with LTO.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>

#include <etl/error_handler.h>
#include <etl/vector.h>

#include "vendor_stub.h"
#include <ceg/ble_timing.hpp>
#include <ceg/checked.hpp>
#include <ceg/cortex_m.hpp>
#include <ceg/expects.hpp>
#include <ceg/lifetime.hpp>
#include <ceg/mac_address.hpp>
#include <ceg/mailbox.hpp>
#include <ceg/modem.hpp>
#include <ceg/reg.hpp>
#include <ceg/sequencer.hpp>
#include <ceg/uart.hpp>
#include <ceg/units.hpp>
#include <ceg/wire.hpp>

namespace
{
using namespace std::chrono_literals;
using irq = ceg::cortex_m_irq;

// [timer_registers]
// A made-up timer peripheral. CTRL: enable (bit 0) and prescaler (bits 8-23)
// are read/write, other bits reserved, written as 0. STATUS: update (bit 0)
// and overflow (bit 1) flags, write 0 to clear.
struct timer_ctrl_layout
{
    using value_type = std::uint32_t;
    using access = ceg::hw::read_write;
    static constexpr std::uintptr_t c_address = 0x4000'0000;
    static constexpr value_type c_rw_mask = 0x00FF'FF01;
    static constexpr value_type c_w1c_mask = 0;
    static constexpr value_type c_w0c_mask = 0;
    static constexpr value_type c_reserved_value = 0;
    static constexpr bool c_read_has_side_effects = false;
};
struct timer_status_layout
{
    using value_type = std::uint32_t;
    using access = ceg::hw::read_write;
    static constexpr std::uintptr_t c_address = 0x4000'0010;
    static constexpr value_type c_rw_mask = 0;
    static constexpr value_type c_w1c_mask = 0;
    static constexpr value_type c_w0c_mask = 0x0000'0003;
    static constexpr value_type c_reserved_value = 0;
    static constexpr bool c_read_has_side_effects = false;
};
using timer_ctrl = ceg::hw::reg<timer_ctrl_layout>;
using timer_status = ceg::hw::reg<timer_status_layout>;

struct timer_enable : ceg::hw::field<timer_ctrl_layout, ceg::hw::rw_field, 0, 1>
{
    enum class value : std::uint32_t
    {
        disable = 0,
        enable = 1
    };
};
struct timer_prescaler
    : ceg::hw::field<timer_ctrl_layout, ceg::hw::rw_field, 8, 16>
{
};
struct timer_update_flag
    : ceg::hw::field<timer_status_layout, ceg::hw::w0c_field, 0, 1>
{
    enum class value : std::uint32_t
    {
        clear = 0,
        set = 1
    };
};
// [timer_registers]

// State shared with the interrupt handler: static storage, internal
// linkage, constant-initialized (see guidelines/concurrency.md).
constinit ceg::mailbox<std::uint32_t, irq> g_ticks;
constinit ceg::sequencer<8, irq> g_sequencer;
constinit std::uint32_t g_tick_count = 0;

// A static ETL container: its destructor is registered at startup, which is
// why this image links config/no_static_destructors.cpp.
etl::vector<std::uint8_t, 16> g_rx_bytes;

class loopback_uart final : public ceg::uart
{
  public:
    [[nodiscard]] std::expected<void, ceg::uart_error>
    write(std::span<const std::byte> data) noexcept override
    {
        bytes_written_ += data.size();
        return {};
    }

  private:
    std::size_t bytes_written_ = 0;
};

void process_tick()
{
    if(const auto ticks = g_ticks.take())
    {
        g_rx_bytes.clear();
    }
}

// Stand-in for the application's diagnostics channel.
constinit std::uint32_t g_dropped_tasks = 0;
void report_dropped_tasks(std::uint32_t count) noexcept
{
    g_dropped_tasks += count;
}

void on_etl_error(const etl::exception &) noexcept
{
    ceg::fatal_error(std::source_location::current());
}
} // namespace

// ERR-04, ERR-05: enter the safe state first, then halt.
[[noreturn]] void ceg::fatal_error(std::source_location) noexcept
{
    static_cast<void>(irq::save_and_disable());
    timer_ctrl::set<timer_enable>(timer_enable::value::disable); // safe state
    while(true)
    {
    }
}

// [wrap_abort]
// ERR-05: abort() called directly by library code (a failed .at() with
// libstdc++_nano) reaches the same fail-stop path. Linked with
// LINKER:--wrap=abort; newlib's own abort() raises SIGABRT, and its signal
// code allocates.
extern "C" [[noreturn, gnu::used]] void __wrap_abort()
{
    ceg::fatal_error(std::source_location::current());
}

// std::terminate() calls the terminate handler, not abort() directly.
[[noreturn]] void on_terminate() noexcept
{
    ceg::fatal_error(std::source_location::current());
}
// [wrap_abort]

// [timer_isr]
extern "C" void TIMER0_IRQHandler()
{
    timer_status::clear<timer_update_flag>();
    g_ticks.post(++g_tick_count); // coalesces; g_ticks.overwritten() counts
    // A full sequencer refuses the task and counts it in dropped(); the main
    // loop reports the count. The handler has nothing else to do about it.
    static_cast<void>(g_sequencer.add({.run = process_tick, .priority = 10}));
}
// [timer_isr]

int main()
{
    std::set_terminate(on_terminate);
    etl::error_handler::set_callback<on_etl_error>();

    constexpr auto c_mac = ceg::mac("00:1a:2B:3c:4D:5e");
    static_assert(c_mac.bytes[1] == 0x1A);

    constexpr auto c_interval = ceg::ble::conn_interval::from(30ms);
    static_assert(c_interval.has_value());

    constexpr std::array c_header_bytes{std::byte{0x01}, std::byte{0x00},
                                        std::byte{0x10}, std::byte{0x00}};
    const auto header = ceg::decode_header(c_header_bytes);
    ceg::expects(header.has_value() && header->length == 16);

    const auto prescaler =
        ceg::checked_narrow<std::uint16_t>(g_tick_count + 999);
    ceg::expects(prescaler.has_value());

    timer_ctrl::set<ceg::hw::constant<timer_prescaler, 999>>(
        ceg::hw::constant<timer_prescaler, 999>::value::val);
    timer_ctrl::set<timer_enable>(timer_enable::value::enable);

    loopback_uart loopback;
    ceg::modem<ceg::uart> loopback_modem(loopback);
    ceg::expects(loopback_modem.init().has_value());

    ceg::vendor_uart uart(*board_uart());
    ceg::modem<ceg::vendor_uart> modem(uart);
    if(!modem.init())
    {
        // ERR-07: the status is checked; a real application would retry.
    }

    // [main_loop]
    std::uint32_t reported_drops = 0;
    while(true)
    {
        while(g_sequencer.run_one())
        {
        }
        if(const auto dropped = g_sequencer.dropped();
           dropped != reported_drops)
        {
            report_dropped_tasks(dropped - reported_drops);
            reported_drops = dropped;
        }
    }
    // [main_loop]
}
