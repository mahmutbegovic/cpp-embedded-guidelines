# Types

Encode units, roles and ranges in types so the compiler rejects misuse.

### TYP-01 Wrap quantities in strong types with `explicit` constructors

**Don't**

```cpp
bool create_connection(std::uint16_t scan_interval, std::uint16_t scan_window,
                       std::uint16_t conn_interval_min,
                       std::uint16_t conn_interval_max);
```

**Do**: one type per role, constructed only through a check of the unit and
the range. From `examples/include/ceg/ble_timing.hpp`:

<!-- snippet: examples/include/ceg/ble_timing.hpp#ble_time -->
```cpp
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
```

Swapped arguments don't compile, a raw count can't be passed off as an
interval, and the unit conversion and range live in one place. A value that
isn't a whole number of units, or is outside the range the specification
allows, is an error the caller handles
([ERR-02](errors.md#err-02-return-stdexpectedt-e-for-failures-the-caller-acts-on-with-e-a-scoped-enum-class)).
Relations between parameters are checked where they are combined:

<!-- snippet: examples/include/ceg/ble_timing.hpp#conn_params -->
```cpp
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
```

The specification adds further constraints (the supervision timeout must be
long enough for the maximum interval and the peripheral latency); check those
too where the parameters are combined.

### TYP-02 Use a tagged unit template, and define only cross-unit operations that are physically valid

From `examples/include/ceg/units.hpp`:

<!-- snippet: examples/include/ceg/units.hpp#unit -->
```cpp
template <typename T, typename Tag> class unit
{
  public:
    explicit constexpr unit(T val) noexcept : val_(val)
    {
    }
    [[nodiscard]] constexpr T get() const noexcept
    {
        return val_;
    }

  private:
    T val_;
};

using millivolts = unit<std::int32_t, struct millivolts_tag>;
using milliohms = unit<std::int32_t, struct milliohms_tag>;
using microamps = unit<std::int32_t, struct microamps_tag>;

// Ohm's law in these units: mV / mOhm = A = 1'000'000 uA. The product fits
// in 64 bits for any 32-bit operands; the quotient may not fit in 32 bits.
// Zero resistance and an unrepresentable current are caller bugs (ERR-04).
constexpr microamps operator/(millivolts v, milliohms r) noexcept
{
    expects(r.get() != 0);
    const auto ua = static_cast<std::int64_t>(v.get()) * 1'000'000 / r.get();
    expects(std::in_range<std::int32_t>(ua));
    return microamps(static_cast<std::int32_t>(ua));
}
```

The tag makes each alias a distinct type at no runtime cost. `millivolts +
microamps` doesn't compile because no such operator exists. An operation
states its own preconditions: here, a zero resistance and a current that
doesn't fit are bugs in the caller
([ERR-04](errors.md#err-04-assert-preconditions-fail-stop-log-the-location-halt)).
Use integer units sized for the range, and check the result's range where
the arithmetic can exceed it.

### TYP-03 Write unit constants as user-defined literals with range checks

From `units.hpp`:

<!-- snippet: examples/include/ceg/units.hpp#unit_literal -->
```cpp
// Not constexpr: reaching it during constant evaluation is a compile error.
[[noreturn]] void literal_out_of_range();

consteval millivolts operator""_mV(unsigned long long v)
{
    if(v > static_cast<unsigned long long>(
               std::numeric_limits<std::int32_t>::max()))
    {
        literal_out_of_range();
    }
    return millivolts(static_cast<std::int32_t>(v));
}
```

```cpp
constexpr auto supply = 3300_mV;           // OK
constexpr auto too_big = 3'000'000'000_mV; // compile error
```

`consteval` makes the check run at compile time, and calling a non-`constexpr`
function turns a failed check into a compile error, even with exceptions
disabled. `tests/compile_fail/units.cpp` checks this with GCC and Clang.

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

Convert to and from integers only with `static_cast`, and only after checking
that the integer is one of the enumerators. A raw value from outside the
program (a register, a message) is input, not a precondition: return an
error or an empty optional for an unknown value
([ERR-03](errors.md#err-03-return-stdoptionalt-when-absence-is-the-only-information)).
For an enumeration whose values are contiguous from a known first value, a
range check against a sentinel works. For sparse values, check membership
explicitly. Illustrative:

```cpp
enum class state : std::uint8_t
{
    idle,
    advertising,
    connected,
    count // sentinel: not a state
};

std::optional<state> to_state(std::uint8_t raw)
{
    if(raw >= static_cast<std::uint8_t>(state::count))
    {
        return std::nullopt;
    }
    return static_cast<state>(raw);
}

enum class opcode : std::uint8_t
{
    read = 0x03,
    write = 0x02,
    erase = 0x20
};

std::optional<opcode> to_opcode(std::uint8_t raw)
{
    switch(static_cast<opcode>(raw))
    {
    case opcode::read:
    case opcode::write:
    case opcode::erase:
        return static_cast<opcode>(raw);
    }
    return std::nullopt;
}
```

`static_cast` to an enumeration with a fixed underlying type is defined for
every value of that type, so the switch can test it; without a fixed type,
convert only checked values. `-Wswitch-enum` (BLD-03) then reports an
enumerator added later and not handled.

### TYP-05 Range-check a narrowing conversion before it; a `static_cast` shows the narrowing but doesn't check it

`static_cast` makes a conversion visible. It doesn't make it correct: a value
that doesn't fit is silently changed, and a floating-point value outside the
target's range, or NaN, is undefined behavior. Convert only when the value is
proven to fit (by its type, or by a check just before) or check it as part of
the conversion. From `examples/include/ceg/checked.hpp`:

<!-- snippet: examples/include/ceg/checked.hpp#checked_narrow -->
```cpp
// Converts between integer types only if the value is representable.
template <std::integral To, std::integral From>
[[nodiscard]] constexpr std::optional<To> checked_narrow(From value) noexcept
{
    if(!std::in_range<To>(value))
    {
        return std::nullopt;
    }
    return static_cast<To>(value);
}
```

<!-- snippet: examples/include/ceg/checked.hpp#checked_round -->
```cpp
enum class rounding
{
    nearest_away_from_zero,
    toward_zero
};

// Converts a floating-point value to an integer type only if it is finite
// and, after the stated rounding, representable.
template <std::integral To, std::floating_point From>
[[nodiscard]] std::optional<To> checked_round(From value,
                                              rounding mode) noexcept
{
    if(!std::isfinite(value))
    {
        return std::nullopt;
    }
    const From rounded =
        mode == rounding::toward_zero ? std::trunc(value) : std::round(value);

    // 2^digits is exactly representable in From, so these comparisons are
    // exact even where max() itself is not.
    constexpr int c_digits = std::numeric_limits<To>::digits;
    const From upper = std::ldexp(From{1}, c_digits);
    const From lower = std::is_signed_v<To> ? -upper : From{0};
    if(rounded < lower || rounded >= upper)
    {
        return std::nullopt;
    }
    return static_cast<To>(rounded);
}
```

A floating-point conversion states its rounding, rejects NaN and infinity,
and checks the rounded value against bounds that are exact in the source type
(`max()` of a 32-bit integer is not representable in `float`). The tests in
`tests/host/conversion_test.cpp` cover the boundaries.

What the check returns depends on where the value comes from. For input
(a message, a sensor, a user setting), return an error the caller handles, in
every build type; a debug-only assertion is not a check. For a value the
program computed and a bug would be the only cause, a precondition check
([ERR-04](errors.md#err-04-assert-preconditions-fail-stop-log-the-location-halt))
is enough.

State the size assumptions the code depends on:

```cpp
static_assert(sizeof(int) == 4);
static_assert(std::is_same_v<decltype(a + b), std::int32_t>);
```

The usual arithmetic conversions differ between targets (`int` size,
`long` vs `long long`, bit-fields). `-Wconversion` and `-Wsign-conversion`
(BLD-03) report implicit narrowing.

### TYP-06 No type punning through `reinterpret_cast`; use `std::memcpy` or `std::bit_cast`

**Don't**

```cpp
const auto *header = reinterpret_cast<const packet_header *>(rx_buffer);
```

Accessing an object through a pointer of an unrelated type is undefined
behavior, and the buffer may not be aligned for the target type.

Copying an object representation and decoding a protocol are different jobs.
`std::memcpy` and `std::bit_cast` copy bytes into an object of a trivially
copyable type. That is correct only if the bytes came from an object of the
same type on the same target (or the format is defined to match it), there
are at least `sizeof(T)` of them, and every bit pattern is a valid value of
`T` (not so for `bool` or an enumeration). Padding, endianness and alignment
are the target's.

```cpp
const auto bits = std::bit_cast<std::uint32_t>(value); // same-size types
```

**Do** decode a wire format field by field, with its byte order, after
checking the length. From `examples/include/ceg/wire.hpp`:

<!-- snippet: examples/include/ceg/wire.hpp#wire -->
```cpp
// A header received over a link: 16-bit id, then 16-bit payload length, both
// little-endian. The wire format is defined byte by byte, independent of the
// target's struct layout, padding and endianness.
struct packet_header
{
    std::uint16_t id = 0;
    std::uint16_t length = 0;
};

enum class decode_error
{
    too_short,
    length_too_large
};

inline constexpr std::size_t c_header_size = 4;
inline constexpr unsigned c_bits_per_byte = 8;
inline constexpr std::uint16_t c_max_payload = 256;

[[nodiscard]] constexpr std::uint16_t
load_le16(std::span<const std::byte, 2> bytes) noexcept
{
    return static_cast<std::uint16_t>(std::to_integer<std::uint16_t>(bytes[0]) |
                                      std::to_integer<std::uint16_t>(bytes[1])
                                          << c_bits_per_byte);
}

[[nodiscard]] constexpr std::expected<packet_header, decode_error>
decode_header(std::span<const std::byte> in) noexcept
{
    if(in.size() < c_header_size)
    {
        return std::unexpected(decode_error::too_short);
    }
    const packet_header header{.id = load_le16(in.subspan<0, 2>()),
                               .length = load_le16(in.subspan<2, 2>())};
    if(header.length > c_max_payload)
    {
        return std::unexpected(decode_error::length_too_large);
    }
    return header;
}
```

Encoding is the mirror image. Range-check decoded values before using them
([TYP-04](#typ-04-use-enum-class-specify-the-underlying-type-only-when-size-or-representation-matters),
[TYP-05](#typ-05-range-check-a-narrowing-conversion-before-it-a-static_cast-shows-the-narrowing-but-doesnt-check-it)).

Use `reinterpret_cast` only to turn an integer address into a pointer to
memory-mapped I/O ([HW-01](hardware.md#hw-01-model-each-register-as-a-type-address-width-access-and-the-write-semantics-of-its-bits)),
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
