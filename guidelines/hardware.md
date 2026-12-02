# Hardware access

Registers and their fields are types, so an invalid access doesn't compile.
Application code depends on driver interfaces, not on registers or vendor code.

The examples use a made-up timer peripheral at `0x4000'0000`.

### HW-01 Model each register as a type: address, access policy, width

```cpp
struct read_access
{
};
struct write_access
{
};
struct read_write_access : read_access, write_access
{
};

template <std::uintptr_t Address, typename Access = read_write_access,
          typename T = std::uint32_t>
class reg
{
  public:
    using value_type = T;

    static T read()
        requires std::derived_from<Access, read_access>
    {
        return *reinterpret_cast<volatile T *>(Address);
    }

    // set<Field>() and clear<Field>(): HW-03, HW-04

  private:
    static void write(T val)
        requires std::derived_from<Access, write_access>
    {
        *reinterpret_cast<volatile T *>(Address) = val;
    }
};

using timer_ctrl = reg<0x4000'0000>;
using timer_status = reg<0x4000'0010>;
using timer_count = reg<0x4000'0024, read_access>;
```

Reading a write-only register or writing a read-only one is a compile error.
`volatile` is used here and only here
([CON-02](concurrency.md#con-02-share-data-through-a-lock-free-stdatomic-or-inside-a-critical-section-volatile-is-for-memory-mapped-io-only)).

### HW-02 Model each register field as a type: position, mask, enumerated values

```cpp
struct timer_enable
{
    using reg = timer_ctrl;
    static constexpr std::uint32_t c_position = 0;
    static constexpr std::uint32_t c_mask = 0x1U << c_position;

    enum class value : std::uint32_t
    {
        disable = 0,
        enable = 1
    };
};

template <std::uint32_t Prescaler> struct timer_prescaler
{
    using reg = timer_ctrl;
    static constexpr std::uint32_t c_position = 8;
    static constexpr std::uint32_t c_mask = 0xFFFFU << c_position;
    static_assert(Prescaler <= 0xFFFFU, "prescaler is 16 bits");

    enum class value : std::uint32_t
    {
        val = Prescaler
    };
};
```

A field knows its register, so it can't be written to a different one
([HW-03](#hw-03-write-fields-only-through-a-constrained-setfield)), and a
multi-bit value that doesn't fit is a compile error.

### HW-03 Write fields only through a constrained `set<Field>()`

```cpp
template <typename Field, typename Reg>
concept FieldOf = std::same_as<typename Field::reg, Reg> &&
                  std::is_enum_v<typename Field::value> &&
                  std::same_as<std::underlying_type_t<typename Field::value>,
                               typename Reg::value_type>;

// inside reg, for registers whose bits are all ordinary read/write:
template <typename Field>
    requires FieldOf<Field, reg>
static void set(typename Field::value val)
{
    auto reg_value = read();
    reg_value &= ~Field::c_mask;
    reg_value |= (static_cast<T>(val) << Field::c_position) & Field::c_mask;
    write(reg_value);
}

timer_ctrl::set<timer_enable>(timer_enable::value::enable);
```

Keep the raw `write()` private. All writes then go through a field that
belongs to the register, with a value of the field's type.

A read-modify-write writes back every other bit as it was read. That is
correct only where every bit of the register is ordinary read/write. If the
register also holds clear-on-write flags (HW-04), reserved bits that must be
written with a specific value, bits that hardware changes, or bits whose
read has side effects, compute the write value from the reference manual
instead: flags with their no-effect value, reserved bits as documented.
A read-modify-write is also not atomic: if an interrupt handler can write the
same register, do it in a critical section
([CON-03](concurrency.md#con-03-implement-critical-sections-as-raii-guards-that-save-and-restore-the-interrupt-state)).

### HW-04 Clear write-0/write-1-to-clear flags by writing the mask, never read-modify-write

```cpp
// inside reg, for a status register whose bits are all write-0-to-clear:
template <typename Field>
    requires FieldOf<Field, reg>
static void clear()
{
    write(static_cast<T>(~Field::c_mask));
}

timer_status::clear<timer_update_flag>();
```

Write-0-to-clear (W0C) flags clear when written with 0; writing 1 has no
effect. A read-modify-write through `set()` writes back 0 for every flag that
was clear when the register was read, so a flag raised between the read and
the write is lost. Writing the inverted mask clears only the intended flag.

Write-1-to-clear (W1C) flags are the reverse: write the mask itself, with 0
in every other flag. A read-modify-write writes back 1 for every flag that
was set, and clears them all.

Both forms assume every other bit in the register is a flag of the same
kind. Where a register mixes flags with ordinary fields or reserved bits,
build the value from the reference manual: the clearing value for the target
flag, the no-effect value for the other flags, reserved bits as documented,
and ordinary fields as they must be (which may need a read, and only where
reading has no side effects).

### HW-05 Put per-instance facts in a traits type, and write the driver once as a template over it

```cpp
struct timer0_traits
{
    static constexpr std::uintptr_t c_base = 0x4000'0000;
    static constexpr int c_irq = 15;
    static constexpr std::uint32_t c_reload_mask = 0xFFFF'FFFFU;
};

template <typename Traits> struct timer
{
    using ctrl = reg<Traits::c_base + 0x00>;
    using status = reg<Traits::c_base + 0x10>;
    using reload = reg<Traits::c_base + 0x2C>;

    template <std::uint32_t Period> static void start();
};

using timer0 = timer<timer0_traits>;
```

Configuration that depends only on template parameters (`start<Period>()`) is
computed and range-checked at compile time.

### HW-06 Make application code depend on driver interfaces, not implementations

```cpp
namespace hal
{
enum class uart_error
{
    busy,
    too_long,
    hardware
};

class uart
{
  public:
    virtual std::expected<void, uart_error>
    write(std::span<const char> data) = 0;

  protected:
    ~uart() = default;
};
} // namespace hal

class modem
{
  public:
    explicit modem(hal::uart &uart) : uart_(&uart)
    {
    }

  private:
    hal::uart *uart_; // never null: set from a reference
};
```

Declare the interface in its own header and the vendor implementation in
another. Only the code that wires the system together (usually `main`) names
the concrete type. The same rule holds with static polymorphism
([TPL-04](templates.md#tpl-04-use-static-polymorphism-when-the-type-is-fixed-at-build-time)):
the application is a template over the driver, constrained by a concept.
