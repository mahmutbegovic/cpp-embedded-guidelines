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

### CT-02 Validate constant inputs at compile time with a `constexpr` parser and a `consteval` or `static_assert` check

From `examples/include/ceg/mac_address.hpp`:

<!-- snippet: examples/include/ceg/mac_address.hpp#mac_address -->
```cpp
struct mac_address
{
    static constexpr std::size_t c_octets = 6;
    std::array<std::uint8_t, c_octets> bytes{};

    friend constexpr bool operator==(const mac_address &,
                                     const mac_address &) = default;
};

// Parses "XX:XX:XX:XX:XX:XX" with hexadecimal digits in either case.
[[nodiscard]] constexpr std::optional<mac_address>
parse_mac(std::string_view str) noexcept
{
    constexpr std::size_t c_length = 17;
    if(str.size() != c_length)
    {
        return std::nullopt;
    }

    mac_address mac;
    for(std::size_t i = 0; i < mac.bytes.size(); ++i)
    {
        const std::size_t pos = i * 3;
        if(i > 0 && str[pos - 1] != ':')
        {
            return std::nullopt;
        }
        const char *first = str.data() + pos;
        const char *last = first + 2;
        const auto [ptr, ec] = std::from_chars(first, last, mac.bytes[i], 16);
        if(ec != std::errc{} || ptr != last)
        {
            return std::nullopt; // also rejects partial octets such as "0G"
        }
    }
    return mac;
}

// Not constexpr: reaching it during constant evaluation is a compile error.
[[noreturn]] void invalid_mac_address();

// For addresses known at compile time: an invalid one fails the build.
consteval mac_address mac(std::string_view str)
{
    const auto parsed = parse_mac(str);
    if(!parsed)
    {
        invalid_mac_address();
    }
    return *parsed;
}
```

```cpp
constexpr auto c_addr = ceg::mac("00:1a:2B:3c:4D:5e"); // OK
constexpr auto c_bad = ceg::mac("00:1a:2B:3c:4D:5G");  // compile error
```

Write the parser once, as a `constexpr` function that returns an empty
optional or an error for bad input, so the same code checks input at run time.
For constants, a `consteval` wrapper that calls a non-`constexpr` function on
failure turns invalid input into a build error. `static_assert(parse(...))`
does the same where a wrapper isn't wanted.

Check everything the format defines: here the length, every separator, two
hex digits per octet, and that `std::from_chars` succeeded and consumed both
digits (`"0G"` parses as 0 and stops at `G`). `tests/host/conversion_test.cpp`
covers malformed input at run time, and `tests/compile_fail/mac.cpp` checks
that an invalid constant fails to compile. `constexpr` `std::from_chars` for
integers needs `__cpp_lib_constexpr_charconv`
([BLD-01](build.md#bld-01-pin-the-language-standard-and-fail-the-build-if-the-compiler-or-library-cant-provide-it)).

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
