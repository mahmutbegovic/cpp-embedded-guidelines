# Templates

Generic code is written as templates, constrained, and measured for size.

### TPL-01 Write generic code as templates, not macros or `void*`

**Don't**

```c
struct ring_buffer
{
    void *data;
    size_t elem_size;
    size_t capacity;
};
```

**Do**

```cpp
template <typename T, std::size_t N> class ring_buffer
{
  public:
    void push(T value);
    [[nodiscard]] std::optional<T> pop();

  private:
    std::array<T, N> data_{};
    std::size_t write_idx_ = 0;
    std::size_t read_idx_ = 0;
    std::size_t count_ = 0;
};
```

The element type and capacity are checked by the compiler, and there is no
element-size arithmetic or cast at each access.

### TPL-02 Constrain templates with named concepts rather than `enable_if`

```cpp
template <typename T>
concept Arithmetic = std::is_arithmetic_v<T>;

template <Arithmetic T> T add(T a, T b)
{
    return a + b;
}
```

A failed constraint names the violated concept at the call site, instead of a
substitution failure deep in the instantiation. Use a standard concept
(`std::integral`, `std::same_as`, `std::derived_from`) where one fits, and
define your own only for requirements the standard ones don't cover (Core
Guidelines T.11).

### TPL-03 Use `if constexpr` for branches that depend on a type

```cpp
template <typename T> void log_value(T value)
{
    if constexpr(std::is_integral_v<T>)
    {
        log("%ld", static_cast<long>(value));
    }
    else if constexpr(std::is_floating_point_v<T>)
    {
        log("%.2f", static_cast<double>(value));
    }
}
```

Only the taken branch is instantiated, with no overload sets or runtime checks.

### TPL-04 Use static polymorphism when the type is fixed at build time

From `examples/include/ceg/modem.hpp`:

<!-- snippet: examples/include/ceg/modem.hpp#modem -->
```cpp
template <typename T>
concept Uart = requires(T &u, std::span<const std::byte> data) {
    { u.write(data) } -> std::same_as<std::expected<void, uart_error>>;
};

// Works with any type satisfying Uart, including the virtual interface.
template <Uart UartImpl> class modem
{
  public:
    explicit modem(UartImpl &uart) noexcept : uart_(&uart)
    {
    }

    [[nodiscard]] std::expected<void, uart_error> init() noexcept
    {
        // string_view excludes the terminating null: 4 bytes are sent.
        constexpr std::string_view c_at = "AT\r\n";
        return uart_->write(std::as_bytes(std::span(c_at)));
    }

  private:
    UartImpl *uart_; // never null: set from a reference
};
```

The call is resolved at compile time and can be inlined, and there is no
vtable. The concept states the whole interface, including the error type, so
a driver that returns nothing doesn't satisfy it, and the status reaches the
caller ([ERR-07](errors.md#err-07-never-discard-status-codes-from-underlying-c-apis)).
`std::span(std::string_view)` excludes the terminating null, so `init()` sends
four bytes; `tests/host/interop_test.cpp` checks them. When the implementation must be chosen at run time, or a test fake
must be injected without recompiling the user, use a virtual interface
([CLS-01](classes.md#cls-01-use-virtual-interfaces-for-runtime-substitution-and-test-fakes-keep-them-small-with-a-protected-non-virtual-destructor)).

### TPL-05 Use fold expressions for compile-time fan-out

```cpp
template <typename... Subscribers> struct publisher
{
    static void notify(float value)
    {
        (Subscribers::update(value), ...);
    }
};

using temperature_publisher = publisher<display, data_sender, logger>;
```

The subscriber list is a type, so the calls are direct and there is no
registry to size or fill.

### TPL-06 Measure the code-size cost of template instantiations

Each distinct set of template arguments produces its own code. Check the map
file ([BLD-06](build.md#bld-06-produce-a-map-file-and-a-size-report-on-every-build))
when a template is instantiated for many types. Move code that doesn't depend
on the template parameters into a non-template base or a free function, so it
exists once.
