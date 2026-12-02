// HW-01..HW-04: register access against a fake backend that records every
// load and store.
#include <cstdint>
#include <map>
#include <vector>

#include <gtest/gtest.h>

#include <ceg/reg.hpp>

namespace
{
namespace hw = ceg::hw;

struct fake_bus
{
    struct access
    {
        std::uintptr_t address;
        std::uint32_t value;
        bool operator==(const access &) const = default;
    };
    static inline std::map<std::uintptr_t, std::uint32_t> memory;
    static inline std::vector<access> loads;
    static inline std::vector<access> stores;

    template <typename T> static T load(std::uintptr_t address) noexcept
    {
        const auto value = static_cast<T>(memory[address]);
        loads.push_back({address, value});
        return value;
    }
    template <typename T>
    static void store(std::uintptr_t address, T value) noexcept
    {
        stores.push_back({address, value});
        memory[address] = value;
    }
    static void reset()
    {
        memory.clear();
        loads.clear();
        stores.clear();
    }
};

// Control register: enable (bit 0) and mode (bits 4..5) are read/write; bit 8
// is a write-1-to-clear flag; bit 9 a write-0-to-clear flag; bits 12..15 are
// reserved and must be written as 0b0101.
struct ctrl_layout
{
    using value_type = std::uint32_t;
    using access = hw::read_write;
    static constexpr std::uintptr_t c_address = 0x1000;
    static constexpr value_type c_rw_mask = 0x0000'0031;
    static constexpr value_type c_w1c_mask = 0x0000'0100;
    static constexpr value_type c_w0c_mask = 0x0000'0200;
    static constexpr value_type c_reserved_value = 0x0000'5000;
    static constexpr bool c_read_has_side_effects = false;
};
using ctrl = hw::reg<ctrl_layout, fake_bus>;

struct enable : hw::field<ctrl_layout, hw::rw_field, 0, 1>
{
    enum class value : std::uint32_t
    {
        off = 0,
        on = 1
    };
};
struct mode : hw::field<ctrl_layout, hw::rw_field, 4, 2>
{
    enum class value : std::uint32_t
    {
        a = 0,
        b = 1,
        c = 2,
        d = 3
    };
};
struct overrun : hw::field<ctrl_layout, hw::w1c_field, 8, 1>
{
    enum class value : std::uint32_t
    {
    };
};
struct ready : hw::field<ctrl_layout, hw::w0c_field, 9, 1>
{
    enum class value : std::uint32_t
    {
    };
};

// Write-only data register.
struct tx_layout
{
    using value_type = std::uint32_t;
    using access = hw::write_only;
    static constexpr std::uintptr_t c_address = 0x2000;
    static constexpr value_type c_rw_mask = 0x0000'00FF;
    static constexpr value_type c_w1c_mask = 0;
    static constexpr value_type c_w0c_mask = 0;
    static constexpr value_type c_reserved_value = 0;
    static constexpr bool c_read_has_side_effects = false;
};
using tx = hw::reg<tx_layout, fake_bus>;
struct tx_data : hw::field<tx_layout, hw::rw_field, 0, 8>
{
    enum class value : std::uint32_t
    {
    };
};

// Status register of flags only.
struct status_layout
{
    using value_type = std::uint16_t;
    using access = hw::read_write;
    static constexpr std::uintptr_t c_address = 0x3000;
    static constexpr value_type c_rw_mask = 0;
    static constexpr value_type c_w1c_mask = 0x0003;
    static constexpr value_type c_w0c_mask = 0;
    static constexpr value_type c_reserved_value = 0;
    static constexpr bool c_read_has_side_effects = true;
};
using status = hw::reg<status_layout, fake_bus>;
struct rx_done : hw::field<status_layout, hw::w1c_field, 1, 1>
{
    enum class value : std::uint16_t
    {
    };
};

class reg : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        fake_bus::reset();
    }
};

TEST_F(reg, field_masks)
{
    static_assert(enable::c_mask == 0x01);
    static_assert(mode::c_mask == 0x30);
    static_assert(mode::c_max == 3);
    static_assert(hw::field<ctrl_layout, hw::rw_field, 0, 32>::c_mask ==
                  0xFFFF'FFFFU);
}

TEST_F(reg, set_keeps_other_rw_bits_and_writes_flags_neutral)
{
    // Read back: enable on, both flags pending, reserved bits as reset.
    fake_bus::memory[0x1000] = 0x0000'5301;
    ctrl::set<mode>(mode::value::c);
    ASSERT_EQ(fake_bus::stores.size(), 1U);
    // enable kept (0x1), mode = 2 (0x20), w1c written 0 (no clear), w0c
    // written 1 (no clear), reserved written 0b0101.
    EXPECT_EQ(fake_bus::stores[0].value, 0x0000'5221U);
}

TEST_F(reg, set_clears_the_old_field_value)
{
    fake_bus::memory[0x1000] = 0x0000'0031; // mode = 3, enable on
    ctrl::set<mode>(mode::value::a);
    EXPECT_EQ(fake_bus::stores.back().value, 0x0000'5201U);
}

TEST_F(reg, clear_w1c_writes_only_its_bit_as_one)
{
    fake_bus::memory[0x1000] = 0x0000'0301; // both flags pending
    ctrl::clear<overrun>();
    EXPECT_EQ(fake_bus::stores.back().value,
              0x0000'5301U); // ready kept (w0c=1)
}

TEST_F(reg, clear_w0c_writes_only_its_bit_as_zero)
{
    fake_bus::memory[0x1000] = 0x0000'0301;
    ctrl::clear<ready>();
    EXPECT_EQ(fake_bus::stores.back().value,
              0x0000'5001U); // overrun kept (w1c=0)
}

TEST_F(reg, clear_on_flags_only_register_does_not_read)
{
    status::clear<rx_done>();
    EXPECT_TRUE(fake_bus::loads.empty());
    ASSERT_EQ(fake_bus::stores.size(), 1U);
    EXPECT_EQ(fake_bus::stores[0].value, 0x0002U);
}

TEST_F(reg, write_only_register_is_written_without_a_read)
{
    tx::write<tx_data>(static_cast<tx_data::value>(0x41));
    EXPECT_TRUE(fake_bus::loads.empty());
    ASSERT_EQ(fake_bus::stores.size(), 1U);
    EXPECT_EQ(fake_bus::stores[0], (fake_bus::access{0x2000, 0x41}));
}

TEST_F(reg, constant_encodes_a_checked_value)
{
    using mode_d = hw::constant<mode, 3>;
    fake_bus::memory[0x1000] = 0;
    ctrl::set<mode_d>(mode_d::value::val);
    EXPECT_EQ(fake_bus::stores.back().value, 0x0000'5230U);
}

} // namespace
