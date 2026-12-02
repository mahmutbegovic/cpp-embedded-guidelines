# Compile-time computation

Compute and validate at compile time whatever doesn't depend on runtime input.
The results land in flash, and invalid inputs fail the build.

### CT-01 Use `constexpr` constants, not `#define`

**Don't**

```cpp
#define BAUDRATE_DEFAULT 115200
```

**Do**

```cpp
static constexpr std::uint32_t c_baudrate_default = 115200;
```

A `constexpr` constant has a type and a scope, and appears in the debugger.

### CT-02 Validate constant inputs at compile time with a `constexpr` constructor and `static_assert`

```cpp
struct mac_address
{
    std::array<std::uint8_t, 6> bytes{};
    bool is_valid = false;

    explicit constexpr mac_address(std::string_view str)
    {
        if(str.size() != 17)
        {
            return;
        }
        for(std::size_t i = 0; i < bytes.size(); ++i)
        {
            if(i > 0 && str[i * 3 - 1] != ':')
            {
                return;
            }
            const char *first = str.data() + i * 3;
            const char *last = first + 2;
            const auto result = std::from_chars(first, last, bytes[i], 16);
            if(result.ec != std::errc() || result.ptr != last)
            {
                return; // also rejects a partial octet such as "0G"
            }
        }
        is_valid = true;
    }
};

constexpr mac_address c_addr("00:11:22:33:44:55");
static_assert(c_addr.is_valid);
```

A malformed address is a build error: wrong length, a separator other than
`:` (`00-11-22-33-44-55`), or an octet that isn't two hex digits
(`0G:11:22:33:44:55`, where `from_chars` stops after the `0`).

### CT-03 Generate lookup tables at compile time

```cpp
template <std::size_t N>
constexpr std::array<std::uint16_t, N> make_sine_table()
{
    std::array<std::uint16_t, N> table{};
    for(std::size_t i = 0; i < N; ++i)
    {
        table[i] = sine_sample(i, N); // constexpr computation
    }
    return table;
}

constexpr auto c_sine = make_sine_table<256>();
```

The table is computed by the compiler and placed in flash; the runtime code
only indexes or searches it. Keep a host-side program that generates the same
table to CSV, so the values can be plotted and checked.

### CT-04 Check template parameter values with `static_assert` and a message

```cpp
template <typename T, std::size_t N> struct signal : std::array<T, N>
{
    static_assert(std::is_floating_point_v<T>,
                  "signal requires a floating-point element type");
    static_assert(N > 1, "signal needs at least two points");
};
```

Concepts constrain which types a template accepts
([TPL-02](templates.md#tpl-02-constrain-templates-with-named-concepts-rather-than-enable_if));
`static_assert` checks values and relations a concept handles less directly,
such as a size or a bit pattern that must fit a mask.

### CT-05 Don't rely on compiler extensions in constant expressions

GCC evaluates some `<cmath>` functions (`std::log`, `std::pow`) in constant
expressions as an extension; the standard makes them `constexpr` only from
C++26. Code that relies on this doesn't compile with Clang. Use a `constexpr`
implementation of the function, or generate the table offline.
