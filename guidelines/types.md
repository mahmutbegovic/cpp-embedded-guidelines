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
    explicit constexpr scan_interval(milliseconds t)
        : val_(static_cast<std::uint16_t>(t.get() / 0.625f))
    {
    }
    [[nodiscard]] constexpr std::uint16_t get() const
    {
        return val_;
    }

  private:
    std::uint16_t val_;
};
```

With one type per role, swapped arguments don't compile, and the unit
conversion lives in one place. Accessors return by value.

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

Convert to and from integers only with `static_cast`. When raw values are
range-checked, add a sentinel enumerator (`last`) to check against
([ERR-04](errors.md#err-04-assert-preconditions-fail-stop-log-the-location-halt)).

### TYP-05 No implicit narrowing: make it a `static_cast` and pin size assumptions with `static_assert`

```cpp
const auto ticks = static_cast<std::uint16_t>(t.get() / 1.25f);

static_assert(sizeof(int) == 4);
static_assert(std::is_same_v<decltype(a + b), std::int32_t>);
```

The usual arithmetic conversions differ between targets (`int` size,
`long` vs `long long`, bit-fields). Make every narrowing visible and state the
assumptions the code depends on.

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
