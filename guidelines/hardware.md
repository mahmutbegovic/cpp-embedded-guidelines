# Hardware access

Registers and their fields are types, so an invalid access doesn't compile.
Application code depends on driver interfaces, not on registers or vendor code.

The examples come from `examples/include/ceg/reg.hpp` and a made-up timer
peripheral in `examples/firmware/main.cpp`. Host tests check the exact values
written, through a fake backend; that establishes the arithmetic, not that a
layout matches the hardware. Only the reference manual and a test on the
target do that.

### HW-01 Model each register as a type: address, width, access, and the write semantics of its bits

A register's description has two parts. What the bus allows on the whole
register (read-only, write-only, read/write), and what writing each bit does.
Ordinary bits store what is written. Write-1-to-clear (W1C) and
write-0-to-clear (W0C) bits are flags: writing the "clear" value clears them,
writing the other value has no effect. Reserved bits must be written with a
documented value. Some registers change state when read (a FIFO data
register, a flag that clears on read).

Transcribe all of it from the reference manual into a layout type, using
these tags. From `reg.hpp`:

<!-- snippet: examples/include/ceg/reg.hpp#access -->
```cpp
// What the bus allows on the whole register.
struct read_only
{
};
struct write_only
{
};
struct read_write
{
};

// What writing a field does (from the reference manual).
struct rw_field // ordinary read/write
{
};
struct w1c_field // write 1 clears, write 0 has no effect
{
};
struct w0c_field // write 0 clears, write 1 has no effect
{
};
```

The concepts that check a layout:

<!-- snippet: examples/include/ceg/reg.hpp#layout -->
```cpp
// Register layout, transcribed from the reference manual:
//   c_rw_mask        bits a read-modify-write writes back unchanged
//   c_w1c_mask       write-1-to-clear bits (written as 0 unless clearing)
//   c_w0c_mask       write-0-to-clear bits (written as 1 unless clearing)
//   c_reserved_value value every write puts into the remaining bits
//   c_read_has_side_effects  reading changes state; no read-modify-write
template <typename L>
concept RegisterLayout = requires {
    typename L::value_type;
    typename L::access;
    { L::c_address } -> std::convertible_to<std::uintptr_t>;
    { L::c_rw_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_w1c_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_w0c_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_reserved_value } -> std::convertible_to<typename L::value_type>;
    { L::c_read_has_side_effects } -> std::convertible_to<bool>;
} && std::unsigned_integral<typename L::value_type>;

template <typename L>
concept Readable =
    RegisterLayout<L> && !std::same_as<typename L::access, write_only>;
template <typename L>
concept Writable =
    RegisterLayout<L> && !std::same_as<typename L::access, read_only>;
template <typename L>
concept ReadModifyWritable =
    Readable<L> && Writable<L> && !L::c_read_has_side_effects;

// A field belongs to one register layout and has one kind of write semantics,
// and its mask lies inside the matching part of the layout.
template <typename F, typename L, typename Kind>
concept FieldOf =
    std::same_as<typename F::layout, L> &&
    std::same_as<typename F::kind, Kind> && std::is_enum_v<typename F::value> &&
    std::same_as<std::underlying_type_t<typename F::value>,
                 typename L::value_type> &&
    ((std::same_as<Kind, rw_field> && (F::c_mask & ~L::c_rw_mask) == 0) ||
     (std::same_as<Kind, w1c_field> && (F::c_mask & ~L::c_w1c_mask) == 0) ||
     (std::same_as<Kind, w0c_field> && (F::c_mask & ~L::c_w0c_mask) == 0));
```

The timer's registers, from `examples/firmware/main.cpp`:

<!-- snippet: examples/firmware/main.cpp#timer_registers -->
```cpp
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
```

A register with mixed semantics (ordinary fields and flags in the same word)
is described by its masks; the operations below compute each write from
them. Don't put a bit that hardware also changes (a busy or status bit that is
writable) in `c_rw_mask`: a read-modify-write would write back a stale value.
Treat it as a flag if writing the idle value has no effect, or give it its
own operation.

Only one function dereferences a peripheral address, and it's a template
parameter of the register, so host tests substitute a fake:

<!-- snippet: examples/include/ceg/reg.hpp#backend -->
```cpp
// The only code that dereferences a peripheral address. Host tests use a fake
// backend with the same interface instead.
struct mmio
{
    template <typename T>
    [[nodiscard]] static T load(std::uintptr_t address) noexcept
    {
        return *reinterpret_cast<const volatile T *>(address);
    }
    template <typename T>
    static void store(std::uintptr_t address, T value) noexcept
    {
        *reinterpret_cast<volatile T *>(address) = value;
    }
};
```

`volatile` is used here and only here
([CON-02](concurrency.md#con-02-share-data-through-a-lock-free-stdatomic-or-inside-a-critical-section-volatile-is-for-memory-mapped-io-only)).

### HW-02 Model each register field as a type: position, mask, enumerated values

From `reg.hpp`:

<!-- snippet: examples/include/ceg/reg.hpp#field -->
```cpp
template <typename Layout, typename Kind, unsigned Position, unsigned Width>
struct field
{
    using layout = Layout;
    using kind = Kind;
    using value_type = typename Layout::value_type;

    static_assert(Width > 0 && Position + Width <=
                                   std::numeric_limits<value_type>::digits,
                  "field doesn't fit the register");

    static constexpr value_type c_position = Position;
    static constexpr value_type c_mask = static_cast<value_type>(
        ((value_type{1} << (Width - 1) << 1) - 1) << Position);
    static constexpr value_type c_max =
        static_cast<value_type>(c_mask >> Position);
};

// A field whose value is a number checked at compile time.
template <typename Field, typename Field::value_type Value>
struct constant : Field
{
    static_assert(Value <= Field::c_max, "value doesn't fit the field");
    enum class value : typename Field::value_type
    {
        val = Value
    };
};
```

A field knows its layout and its kind, so it can't be written to a different
register or with the wrong operation
([HW-03](#hw-03-write-ordinary-fields-through-a-constrained-setfield-and-only-where-read-modify-write-is-safe)).
A field that doesn't fit the register, or a numeric value that doesn't fit the
field (`constant<timer_prescaler, 70000>`), is a compile error.

### HW-03 Write ordinary fields through a constrained `set<Field>()`, and only where read-modify-write is safe

From `reg.hpp`:

<!-- snippet: examples/include/ceg/reg.hpp#reg -->
```cpp
template <RegisterLayout Layout, typename Backend = mmio> class reg
{
  public:
    using value_type = typename Layout::value_type;

    reg() = delete;

    [[nodiscard]] static value_type read() noexcept
        requires Readable<Layout>
    {
        return Backend::template load<value_type>(Layout::c_address);
    }

    // Read-modify-write of an ordinary field. Clear-on-write flags are
    // written with their neutral value, so this never clears a flag.
    template <typename Field>
        requires FieldOf<Field, Layout, rw_field> && ReadModifyWritable<Layout>
    static void set(typename Field::value val) noexcept
    {
        const value_type kept = read() & Layout::c_rw_mask & ~Field::c_mask;
        store(kept | c_neutral | encode<Field>(val));
    }

    // Write of a write-only register: no read. Every other field is written
    // as zero, so the value must describe the whole register.
    template <typename Field>
        requires FieldOf<Field, Layout, rw_field> && Writable<Layout> &&
                 (!Readable<Layout>)
    static void write(typename Field::value val) noexcept
    {
        store(c_neutral | encode<Field>(val));
    }

    // Clears one write-1-to-clear or write-0-to-clear flag. Other flags are
    // written with their neutral value; ordinary fields are preserved, which
    // needs a read if the register has any.
    template <typename Field>
        requires(FieldOf<Field, Layout, w1c_field> ||
                 FieldOf<Field, Layout, w0c_field>) &&
                Writable<Layout> &&
                (Layout::c_rw_mask == 0 || ReadModifyWritable<Layout>)
    static void clear() noexcept
    {
        value_type kept = 0;
        if constexpr(Layout::c_rw_mask != 0)
        {
            kept = read() & Layout::c_rw_mask;
        }
        if constexpr(std::same_as<typename Field::kind, w1c_field>)
        {
            store(kept | c_neutral | Field::c_mask);
        }
        else
        {
            store(kept | (c_neutral & ~Field::c_mask));
        }
    }

  private:
    static_assert((Layout::c_rw_mask & Layout::c_w1c_mask) == 0 &&
                      (Layout::c_rw_mask & Layout::c_w0c_mask) == 0 &&
                      (Layout::c_w1c_mask & Layout::c_w0c_mask) == 0,
                  "register layout masks must not overlap");

    // Writes that leave every flag alone: write-1-to-clear bits 0,
    // write-0-to-clear bits 1, remaining bits their documented value.
    static constexpr value_type c_neutral = static_cast<value_type>(
        Layout::c_w0c_mask |
        (Layout::c_reserved_value &
         ~(Layout::c_rw_mask | Layout::c_w1c_mask | Layout::c_w0c_mask)));

    template <typename Field>
    static constexpr value_type encode(typename Field::value val) noexcept
    {
        return static_cast<value_type>(
            (static_cast<value_type>(val) << Field::c_position) &
            Field::c_mask);
    }

    // Operands are value_type; integer promotion can widen narrower types to
    // int, so narrow back once here.
    template <std::integral V> static void store(V value) noexcept
    {
        Backend::template store<value_type>(Layout::c_address,
                                            static_cast<value_type>(value));
    }
};
```

The requirements are part of each operation's signature, so a call that
breaks them has no matching overload:

| Call | Result |
| --- | --- |
| `set<F>()` on a read-only register | doesn't compile |
| `read()` on a write-only register | doesn't compile |
| `set<F>()` with a field of another register | doesn't compile |
| `set<F>()` on a W1C or W0C field | doesn't compile; use `clear<F>()` |
| `set<F>()` on a register whose reads have side effects | doesn't compile |
| `write<F>()` on a readable register | doesn't compile; use `set<F>()` |

`tests/compile_fail/reg.cpp` checks each of these, and
`tests/host/reg_test.cpp` checks the value each operation writes.

`set()` writes back the ordinary bits it read, writes every flag with the
value that leaves it alone, and writes reserved bits with their documented
value. A write-only register can't be read, so `write()` sets every other
field to zero; it fits registers whose value is one field (a data register),
or use a constant that describes the whole register.

A read-modify-write is not atomic. If an interrupt handler or another core
can write the same register between the read and the write, its change is
lost: do the access in a critical section
([CON-03](concurrency.md#con-03-implement-critical-sections-as-raii-guards-that-save-and-restore-the-interrupt-state)),
or use the hardware's set/clear or bit-band aliases where it has them.

### HW-04 Clear write-1-to-clear and write-0-to-clear flags with a dedicated operation, never with `set()`

```cpp
timer_status::clear<timer_update_flag>(); // W0C: writes 0 to bit 0, 1 to bit 1
```

A read-modify-write of a flag register clears flags by accident. For W1C
flags, writing back a flag that was read as 1 clears it. For W0C flags,
writing back a flag that was read as 0 clears a flag that hardware raised
between the read and the write. `clear<Field>()` writes the clearing value to
its own flag and the neutral value to every other flag (0 for W1C, 1 for
W0C), so other flags are never touched.

If the register also has ordinary fields, `clear()` has to read to preserve
them, so it is available only if reads have no side effects. Writing the
inverted mask is correct only for a register whose every other bit is a W0C
flag or accepts 1; the layout makes that explicit instead of assuming it.
Flags that clear on read, or by writing a separate clear register, need their
own operation, described the same way.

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
    using ctrl = hw::reg<ctrl_layout<Traits::c_base + 0x00>>;
    using status = hw::reg<status_layout<Traits::c_base + 0x10>>;

    template <std::uint32_t Period> static void start();
};

using timer0 = timer<timer0_traits>;
```

Configuration that depends only on template parameters (`start<Period>()`) is
computed and range-checked at compile time.

### HW-06 Make application code depend on driver interfaces, not implementations

From `examples/include/ceg/uart.hpp`:

<!-- snippet: examples/include/ceg/uart.hpp#uart -->
```cpp
enum class uart_error
{
    busy,
    timeout,
    hardware
};

class uart
{
  public:
    [[nodiscard]] virtual std::expected<void, uart_error>
    write(std::span<const std::byte> data) noexcept = 0;

  protected:
    uart() = default;
    ~uart() = default;
    uart(const uart &) = default;
    uart &operator=(const uart &) = default;
    uart(uart &&) = default;
    uart &operator=(uart &&) = default;
};
```

Declare the interface in its own header and the vendor implementation in
another. Only the code that wires the system together (usually `main`) names
the concrete type. The same rule holds with static polymorphism
([TPL-04](templates.md#tpl-04-use-static-polymorphism-when-the-type-is-fixed-at-build-time)):
the application is a template over the driver, constrained by a concept.
