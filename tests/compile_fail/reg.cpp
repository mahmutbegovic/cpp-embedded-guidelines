// HW-01..HW-04: register misuse is a compile error.
#include <cstdint>

#include <ceg/reg.hpp>

namespace hw = ceg::hw;

template <typename Access, std::uintptr_t Address, std::uint32_t Rw,
          std::uint32_t W1c, bool SideEffects = false>
struct layout
{
    using value_type = std::uint32_t;
    using access = Access;
    static constexpr std::uintptr_t c_address = Address;
    static constexpr value_type c_rw_mask = Rw;
    static constexpr value_type c_w1c_mask = W1c;
    static constexpr value_type c_w0c_mask = 0;
    static constexpr value_type c_reserved_value = 0;
    static constexpr bool c_read_has_side_effects = SideEffects;
};

using ctrl_layout = layout<hw::read_write, 0x1000, 0xFF, 0x100>;
using id_layout = layout<hw::read_only, 0x1004, 0xFF, 0>;
using tx_layout = layout<hw::write_only, 0x1008, 0xFF, 0>;
using fifo_layout = layout<hw::read_write, 0x100C, 0xFF, 0, true>;

template <typename L, typename Kind, unsigned Pos, unsigned Width>
struct field : hw::field<L, Kind, Pos, Width>
{
    enum class value : std::uint32_t
    {
        zero = 0
    };
};

using ctrl = hw::reg<ctrl_layout>;
using id = hw::reg<id_layout>;
using tx = hw::reg<tx_layout>;
using fifo = hw::reg<fifo_layout>;

using ctrl_mode = field<ctrl_layout, hw::rw_field, 0, 4>;
using ctrl_flag = field<ctrl_layout, hw::w1c_field, 8, 1>;
using id_rev = field<id_layout, hw::rw_field, 0, 4>;
using tx_data = field<tx_layout, hw::rw_field, 0, 8>;
using fifo_level = field<fifo_layout, hw::rw_field, 0, 4>;

// The control case: every operation is well-formed. (Not called; this is a
// compile-only check.)
[[maybe_unused]] void control()
{
    ctrl::set<ctrl_mode>(ctrl_mode::value::zero);
    ctrl::clear<ctrl_flag>();
    tx::write<tx_data>(tx_data::value::zero);
    [[maybe_unused]] const auto rev = id::read();
    using mode_9 = hw::constant<ctrl_mode, 9>;
    ctrl::set<mode_9>(mode_9::value::val);
}

[[maybe_unused]] void misuse()
{
#if CEG_CASE == 1 // write to a read-only register
    id::set<id_rev>(id_rev::value::zero);
#elif CEG_CASE == 2  // read a write-only register
    [[maybe_unused]] const auto v = tx::read();
#elif CEG_CASE == 3  // a field of another register
    ctrl::set<id_rev>(id_rev::value::zero);
#elif CEG_CASE == 4  // a constant that doesn't fit the field
    using mode_16 = hw::constant<ctrl_mode, 16>;
    ctrl::set<mode_16>(mode_16::value::val);
#elif CEG_CASE == 5  // read-modify-write of a write-1-to-clear flag
    ctrl::set<ctrl_flag>(ctrl_flag::value::zero);
#elif CEG_CASE == 6  // clear() on an ordinary field
    ctrl::clear<ctrl_mode>();
#elif CEG_CASE == 7  // read-modify-write where a read has side effects
    fifo::set<fifo_level>(fifo_level::value::zero);
#elif CEG_CASE == 8  // a field wider than the register
    using too_wide = field<ctrl_layout, hw::rw_field, 30, 4>;
    [[maybe_unused]] constexpr auto mask = too_wide::c_mask;
#elif CEG_CASE == 9  // overlapping masks in a layout
    using bad = hw::reg<layout<hw::read_write, 0x2000, 0x1FF, 0x100>>;
    [[maybe_unused]] const auto v = bad::read();
#elif CEG_CASE == 10 // write() on a readable register (use set())
    ctrl::write<ctrl_mode>(ctrl_mode::value::zero);
#endif
}
