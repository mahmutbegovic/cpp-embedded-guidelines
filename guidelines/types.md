# Types

Encode units, roles and ranges in types so the compiler rejects misuse.

### TYP-01 Wrap quantities in strong types with `explicit` constructors

**Don't**

```cpp
bool create_connection(std::uint16_t scan_interval, std::uint16_t scan_window,
                       std::uint16_t conn_interval_min,
                       std::uint16_t conn_interval_max);
```

**Do**

```cpp
class scan_interval
{
  public:
    // 0.625 ms units, 0x0004 to 0x4000 (2.5 ms to 10.24 s); rounds down.
    static constexpr std::optional<scan_interval> from(milliseconds t)
    {
        const std::uint32_t units = std::uint32_t{t.get()} * 8U / 5U;
        if(units < 0x0004U || units > 0x4000U)
        {
            return std::nullopt;
        }
        return scan_interval(static_cast<std::uint16_t>(units));
    }
    [[nodiscard]] constexpr std::uint16_t get() const
    {
        return val_;
    }

  private:
    explicit constexpr scan_interval(std::uint16_t units) : val_(units)
    {
    }

    std::uint16_t val_;
};
```

With one type per role, swapped arguments don't compile, and the unit
conversion and its valid range live in one place. Without exceptions a
constructor can't report a bad value, so a factory checks the range before
narrowing and returns an empty optional for a value the protocol doesn't
allow ([TYP-05](#typ-05-no-implicit-narrowing-check-the-range-before-a-static_cast-and-pin-size-assumptions-with-static_assert)).
Accessors return by value.

### TYP-02 Use a tagged unit template, and define only cross-unit operations that are physically valid

```cpp
template <typename T, typename Tag> class unit
{
  public:
    explicit constexpr unit(T val) : val_(val)
    {
    }
    [[nodiscard]] constexpr T get() const
    {
        return val_;
    }

  private:
    T val_;
};

using voltage = unit<float, struct voltage_tag>;
using resistance = unit<float, struct resistance_tag>;
using current = unit<float, struct current_tag>;

constexpr current operator/(voltage v, resistance r)
{
    return current(v.get() / r.get());
}
```

The tag makes each alias a distinct type at no runtime cost. `voltage + current`
doesn't compile because no such operator exists.

### TYP-03 Write unit constants as user-defined literals with range checks

```cpp
void literal_out_of_range(); // not constexpr: calling it at compile time is an
                             // error

consteval milliseconds operator""_ms(unsigned long long v)
{
    if(v > std::numeric_limits<std::uint16_t>::max())
    {
        literal_out_of_range();
    }
    return milliseconds(static_cast<std::uint16_t>(v));
}

constexpr auto timeout = 4000_ms;   // OK
constexpr auto too_long = 70000_ms; // compile error
```

`consteval` makes the check run at compile time, and calling a non-`constexpr`
function turns a failed check into a compile error, even with exceptions
disabled.

### TYP-04 Use `enum class`; specify the underlying type only when size or representation matters

```cpp
enum class state
{
    idle,
    advertising,
    connected
};

enum class pin : std::uint16_t
{
    p0 = 0x0001U,
    p1 = 0x0002U,
    // ...
};
```

Scoped enumerations don't convert to integers implicitly. The default
underlying type, `int`, suits states, events and error codes. Specify a type
when the values map to registers or a protocol, when the enum is stored in
bulk or sent over a link, or when it is forward-declared (Core Guidelines
Enum.7).

Convert to and from integers only with `static_cast`, after checking that the
integer is a valid enumerator. For an enumeration whose values are
contiguous from a known first value, a sentinel enumerator (`last`) gives the
upper bound to check against
([ERR-04](errors.md#err-04-assert-preconditions-fail-stop-log-the-location-halt)).
For sparse values (`p0 = 0x0001U, p1 = 0x0002U`), check membership
explicitly, for example with a `switch` over the enumerators.

### TYP-05 No implicit narrowing: check the range before a `static_cast`, and pin size assumptions with `static_assert`

```cpp
std::optional<std::uint16_t> to_ticks(float ms) // 1.25 ms ticks
{
    const float ticks = std::round(ms / 1.25F);
    if(!std::isfinite(ticks) || ticks < 0.0F || ticks > 65535.0F)
    {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(ticks);
}

if(!std::in_range<std::uint16_t>(length))
{
    return std::unexpected(error::too_long);
}
const auto size = static_cast<std::uint16_t>(length);

static_assert(sizeof(int) == 4);
static_assert(std::is_same_v<decltype(a + b), std::int32_t>);
```

A `static_cast` makes a narrowing visible; it doesn't make it correct. An
integer that doesn't fit is silently changed, and converting a floating-point
value that is NaN, infinite or out of range after rounding is undefined
behavior. Check the range first, unless it is already established (by the
source type, or by a check earlier on the same path). For a floating-point
value, state the rounding and check that the rounded value is finite and
representable. Input from outside the program needs a check in every build,
not a debug-only assertion.

The usual arithmetic conversions differ between targets (`int` size,
`long` vs `long long`, bit-fields). State the assumptions the code depends
on.

### TYP-06 No type punning through `reinterpret_cast`; use `std::memcpy` or `std::bit_cast`

**Don't**

```cpp
const auto *header = reinterpret_cast<const packet_header *>(rx_buffer);
```

**Do**

```cpp
packet_header header;
std::memcpy(&header, rx_buffer, sizeof(header));

const auto bits = std::bit_cast<std::uint32_t>(value); // same-size types
```

Accessing an object through a pointer of an unrelated type is undefined
behavior, and the buffer may not be aligned for the target type. The compiler
optimizes small `memcpy` calls into plain loads.

`memcpy` and `bit_cast` copy an object representation; they don't decode a
format. They are correct only if the type is trivially copyable, the source
holds at least `sizeof(T)` bytes, and those bytes are a valid value of `T`
(not every bit pattern is a valid `bool` or enumerator). The result has the
target's padding, endianness and layout, so for data received over a link,
check the length and decode each field explicitly, with shifts in the
format's byte order.

Use `reinterpret_cast` only to turn an integer address into a pointer to
memory-mapped I/O ([HW-01](hardware.md#hw-01-model-each-register-as-a-type-address-access-policy-width)),
and to pass pointers across C API boundaries
([c-interop.md](c-interop.md)). The Core Guidelines type profile bans
`reinterpret_cast` (Type.1); these two uses are the documented exception, and
keeping them inside register types and C wrappers confines them to code that
talks to hardware or C.

### TYP-07 Use fixed-width integers, and `std::size_t` for sizes and indices

Use `std::uint8_t`, `std::uint32_t` and so on from `<cstdint>` where the width
matters, `std::uintptr_t` for addresses, and `std::size_t` for sizes, counts
and indices.

### TYP-08 Initialize every member, either at its declaration or in the constructor's member initializer list

```cpp
class uart
{
    UART_HandleTypeDef handle_{}; // vendor C struct, zero-initialized
    std::uint32_t baudrate_ = 115200;
    bool is_open_ = false;
    hal::clock *clock_; // set in the constructor's initializer list
};
```

Never leave a member of trivial type uninitialized; that includes vendor C
structs. Members that depend on constructor arguments are initialized in the
member initializer list.
