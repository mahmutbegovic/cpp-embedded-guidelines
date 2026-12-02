# Error handling

Recoverable errors travel in the return type. Programming errors stop the
program. Nothing throws.

| Situation | Mechanism |
| --- | --- |
| Failure the caller acts on, with a reason | `std::expected<T, E>` ([ERR-02](#err-02-return-stdexpectedt-e-for-failures-the-caller-acts-on-with-e-a-scoped-enum-class)) |
| Value may be absent, no reason needed | `std::optional<T>` ([ERR-03](#err-03-return-stdoptionalt-when-absence-is-the-only-information)) |
| Violated precondition (a bug) | assert and halt ([ERR-04](#err-04-assert-preconditions-fail-stop-log-the-location-halt)) |

### ERR-01 Do not throw

Exceptions are disabled ([BLD-02](build.md#bld-02-disable-exceptions-rtti-and-thread-safe-statics)).
What a standard library function does where it would throw depends on the
toolchain and how its library was built, not only on your compiler flags: some
builds call `abort()` directly, others throw an exception that nothing
catches, which calls `std::terminate()`. Treat any throwing path in the
library as a fail-stop
([ERR-08](#err-08-treat-at-as-a-fail-stop-bounds-check-not-a-recoverable-error)).

The Core Guidelines prefer exceptions (NR.3) and give rules for code that
can't use them: manage resources with RAII (E.25), fail fast on errors that
can't be handled locally (E.26), and use error codes systematically (E.27).
This file applies those three rules: `std::expected` and `std::optional` are
the systematic error codes, and assertions are the fail-fast path.

### ERR-02 Return `std::expected<T, E>` for failures the caller acts on, with `E` a scoped `enum class`

```cpp
class adc
{
  public:
    enum class error
    {
        timeout,
        overrun
    };

    virtual std::expected<units::voltage, error> get_reading() = 0;
};

if(auto reading = adc.get_reading(); reading)
{
    use(*reading);
}
else if(reading.error() == adc::error::timeout)
{
    retry();
}
else // adc::error::overrun
{
    return std::unexpected(reading.error()); // the caller decides
}
```

Scope the error enum to the class that produces it, and handle every
enumerator at the call site.

### ERR-03 Return `std::optional<T>` when absence is the only information

```cpp
std::optional<sample> latest_sample();
```

If the caller needs to know why there is no value, use `std::expected`
instead.

### ERR-04 Assert preconditions: fail-stop, log the location, halt

A violated precondition is a bug, and continuing runs on corrupted
assumptions. Log where it happened and stop.

```cpp
[[noreturn]] void assert_failed(std::source_location loc);

constexpr void
expects(bool condition,
        std::source_location loc = std::source_location::current())
{
    if(!condition)
    {
        assert_failed(loc);
    }
}

// option is contiguous from 0, with option::last as its sentinel (TYP-04).
// raw comes from code that already validated it: a bad value here is a bug.
option to_option(std::uint8_t raw)
{
    expects(raw < static_cast<std::uint8_t>(option::last));
    return static_cast<option>(raw);
}
```

Only a bug in the program can violate a precondition. Input from outside the
program (a register, a message) is validated and rejected with an error
instead ([TYP-05](types.md#typ-05-no-implicit-narrowing-check-the-range-before-a-static_cast-and-pin-size-assumptions-with-static_assert)).

`std::source_location` stores the file and function names in flash. Where that
is too expensive, log the program counter or the return address instead. In a
constant expression, a failed `expects` is a compile error.

This is the Core Guidelines' `Expects()` (I.6) without the GSL dependency.

### ERR-05 Install a terminate handler that logs and halts

```cpp
std::set_terminate(
    []
    {
        log("terminate");
        halt();
    });
```

Library paths that would throw end in `std::terminate()` or in a direct call
to `abort()`, depending on the toolchain (ERR-01). A terminate handler
intercepts only the first: `abort()` doesn't call it. Route `abort()` to the
same handling through whatever the toolchain provides (a replacement or a
linker-level redirect; how is toolchain-specific), and check the map file for
which one your library calls. Where the system has a defined safe state, the
handler enters it before logging, so a failing log can't prevent it.

### ERR-06 Mark results that must be checked `[[nodiscard]]`, and check them

```cpp
[[nodiscard]] bool is_open() const;
[[nodiscard]] std::expected<std::size_t, error>
read(std::span<std::byte> buffer);
```

Ignoring the result of such a function is a warning. Make the discard explicit
where it is intended: `static_cast<void>(f());`.

### ERR-07 Never discard status codes from underlying C APIs

**Don't**

```cpp
void init()
{
    vendor_adc_init(&handle_); // status ignored
}
```

**Do**

```cpp
std::expected<void, error> init()
{
    if(vendor_adc_init(&handle_) != VENDOR_OK)
    {
        return std::unexpected(error::init_failed);
    }
    return {};
}
```

Translate the status into the wrapper's own error type at the boundary
([c-interop.md](c-interop.md)).

### ERR-08 Treat `.at()` as a fail-stop bounds check, not a recoverable error

With exceptions disabled, an out-of-range `.at()` ends the program, through
`abort()` or `std::terminate()` depending on the toolchain and its library
(ERR-01, ERR-05). Use it
where an out-of-range index is a bug. Where it is an expected input, check the
index explicitly and return an error.
