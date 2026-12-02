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
That changes the code you compile, not the prebuilt standard library: what a
library function does where it would throw depends on how the library was
built. With the Arm GNU toolchain's `libstdc++_nano`, the throw helpers call
`abort()`; with a library built with exceptions, they throw, and with
exceptions disabled in your code, nothing catches, so `std::terminate()` runs.
Treat any throwing path in the library as a fail-stop
([ERR-05](#err-05-route-stdterminate-and-abort-to-one-fail-stop-handler-that-enters-the-safe-state),
[ERR-08](#err-08-treat-at-as-a-fail-stop-bounds-check-not-a-recoverable-error)).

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

    [[nodiscard]] virtual std::expected<units::millivolts, error>
    get_reading() = 0;
};

std::expected<void, adc::error> sample_once(adc &converter)
{
    const auto reading = converter.get_reading();
    if(reading)
    {
        use(*reading);
        return {};
    }
    switch(reading.error())
    {
    case adc::error::timeout:
        return retry_later();
    case adc::error::overrun:
        discard_pending_samples();
        return std::unexpected(reading.error()); // the caller decides
    }
    return std::unexpected(reading.error());
}
```

Scope the error enum to the class that produces it. At the call site, handle
every enumerator or pass the error on; a `switch` without `default` lets
`-Wswitch-enum` report an enumerator added later.

### ERR-03 Return `std::optional<T>` when absence is the only information

```cpp
std::optional<sample> latest_sample();
```

If the caller needs to know why there is no value, use `std::expected`
instead.

### ERR-04 Assert preconditions: fail-stop, log the location, halt

A violated precondition is a bug, and continuing runs on corrupted
assumptions. Stop. From `examples/include/ceg/expects.hpp`:

<!-- snippet: examples/include/ceg/expects.hpp#expects -->
```cpp
// Checks a programmer precondition. A violation is a bug: stop. Don't use
// this for input from outside the program; validate that and return an error.
constexpr void
expects(bool condition,
        std::source_location loc = std::source_location::current()) noexcept
{
    if(!condition)
    {
        fatal_error(loc);
    }
}
```

```cpp
void set_duty_cycle(std::uint8_t percent)
{
    expects(percent <= 100); // callers pass a computed, bounded value
    // ...
}
```

A precondition is something only a bug in the program can break. Input from
outside the program (a message, a register, a file) is not a precondition:
validate it and return an error
([TYP-04](types.md#typ-04-use-enum-class-specify-the-underlying-type-only-when-size-or-representation-matters),
[TYP-05](types.md#typ-05-range-check-a-narrowing-conversion-before-it-a-static_cast-shows-the-narrowing-but-doesnt-check-it)).
Keep the checks in release builds; a check compiled out in release only finds
bugs in the build you don't ship.

`fatal_error` is the application's. It first puts the system in its defined
safe state (outputs off, actuators stopped), then records the location where
that can't interfere, then halts or resets. Recording comes second because it
can fail: a log write that blocks or faults must not keep the outputs on. From
`examples/firmware/main.cpp`, with the timer standing in for an output:

```cpp
[[noreturn]] void ceg::fatal_error(std::source_location) noexcept
{
    static_cast<void>(irq::save_and_disable());
    timer_ctrl::set<timer_enable>(timer_enable::value::disable); // safe state
    while(true)
    {
    }
}
```

`std::source_location` stores the file and function names in flash. Where that
is too expensive, log the program counter or the return address instead. In a
constant expression, a failed `expects` is a compile error.

This is the Core Guidelines' `Expects()` (I.6) without the GSL dependency.

### ERR-05 Route `std::terminate` and `abort()` to one fail-stop handler that enters the safe state

`std::terminate()` calls the terminate handler; `abort()` does not, and
library code can call `abort()` directly (ERR-01). Install both routes to the
same handler as ERR-04. From `examples/firmware/main.cpp`:

<!-- snippet: examples/firmware/main.cpp#wrap_abort -->
```cpp
// ERR-05: abort() called directly by library code (a failed .at() with
// libstdc++_nano) reaches the same fail-stop path. Linked with
// LINKER:--wrap=abort; newlib's own abort() raises SIGABRT, and its signal
// code allocates.
extern "C" [[noreturn, gnu::used]] void __wrap_abort()
{
    ceg::fatal_error(std::source_location::current());
}

// std::terminate() calls the terminate handler, not abort() directly.
[[noreturn]] void on_terminate() noexcept
{
    ceg::fatal_error(std::source_location::current());
}
```

```cpp
int main()
{
    std::set_terminate(on_terminate);
    // ...
}
```

`std::set_terminate` is standard. Redirecting `abort()` is toolchain-specific:
the firmware fixture links with GNU ld's `--wrap=abort`, because newlib's
`abort()` raises `SIGABRT` and newlib's signal code allocates, which the heap
guard rejects
([MEM-03](memory.md#mem-03-make-heap-use-a-link-error)).
`examples/firmware/CMakeLists.txt` checks both: an `.at()` out of range links
with `--wrap=abort`, and without it fails on the guard.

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

Where `.at()` would throw `std::out_of_range`, it ends the program instead,
through `abort()` or `std::terminate()` depending on the library (ERR-01).
With the Arm GNU toolchain's `libstdc++_nano`, it calls `abort()`; the
firmware fixture checks this in the linked image (`__cxa_throw` is absent).
Use it where an out-of-range index is a bug, and route the failure to the
fail-stop handler
([ERR-05](#err-05-route-stdterminate-and-abort-to-one-fail-stop-handler-that-enters-the-safe-state)).
Where the index comes from input, check it explicitly and return an error.
