# Testing

Most firmware logic can be tested on a development machine, quickly and under
sanitizers. What depends on the hardware (timing, interrupts, peripherals,
caches) can only be established on the target. Plan for both, and don't read
a passing host suite as evidence about the second.

The repository's own tests follow these rules: `tests/` for the host and
`examples/firmware/` for the cross toolchain, run by the presets in
`CMakePresets.json` (see the [README](../README.md#verification)).

### TST-01 Test firmware logic on the host, through fakes of its hardware interfaces

Code written against interfaces
([HW-06](hardware.md#hw-06-make-application-code-depend-on-driver-interfaces-not-implementations),
[PAT-05](patterns.md#pat-05-keep-algorithms-hardware-independent-and-test-them-on-the-host-with-fakes))
builds unchanged for a host test runner. Substitute at the lowest level that
keeps the code under test unchanged: an interface fake for application logic,
a fake register backend for register arithmetic
(`tests/host/reg_test.cpp`), a fake C function for a C wrapper
(`tests/support/fake_vendor_uart.cpp`), a fake interrupt policy for critical
sections (`tests/support/fake_irq.hpp`).

The test code is host tooling, not firmware: it may allocate, throw and use
the test framework's facilities. The code under test keeps its production
assumptions. Build it with the same language standard, and check separately
that it compiles with the firmware flags (the strict-profile target in
`tests/CMakeLists.txt` does that). Watch for differences that change
behavior: the size of `int` and pointers, `char` signedness, alignment and
endianness.

### TST-02 Test the boundaries and every error path, not only the expected case

For each function, test the limits of its input (empty, one, full, one past
full; the smallest and largest representable values), each error it can
return, and what a fake does at its own edges. From
`tests/host/conversion_test.cpp`:

```cpp
TEST(checked_round, rejects_non_finite_and_boundary_values)
{
    using ceg::rounding;
    constexpr auto inf = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(ceg::checked_round<std::int32_t>(inf, rounding::toward_zero));
    // 2^31 isn't representable in int32; -2^31 is.
    EXPECT_FALSE(
        ceg::checked_round<std::int32_t>(2147483648.0, rounding::toward_zero));
    // ...
}
```

Preconditions are part of the contract: test that a violated one stops the
program, with a death test against a host `fatal_error` that aborts
(`EXPECT_DEATH`).

### TST-03 Test that misuse fails to compile or link, and check why it fails

A rule enforced by the type system or the linker needs a test that the
violation is rejected. A test that only expects failure passes for any
error, so check the diagnostic, and keep a control case that must succeed:

- compile-fail tests: `tests/compile_fail/*.cpp` compile once as written
  and once per `CEG_CASE`; `cmake/compile_check.cmake` requires each case to
  fail with a matching message;
- link-fail tests: `cmake/link_check.cmake` builds a target whose sources
  compiled in the normal build, and requires the link to fail with exactly
  the expected undefined references;
- image checks: `cmake/image_check.cmake` checks symbols and sections of a
  linked image (no allocator, a vector table present).

A missing tool, a skipped test or an unrelated compile error must not count
as an expected failure.

### TST-04 Run the host tests under AddressSanitizer and UndefinedBehaviorSanitizer

```sh
cmake --workflow --preset host-sanitize
```

The sanitizers report out-of-bounds accesses, use after free or return,
signed overflow, invalid shifts and other undefined behavior that a test
executed. Build with `-fno-sanitize-recover=all` so the first report fails
the test. They find only what the tests exercise, only on the host's
representation of types, and not data races between an interrupt handler and
the main loop. A clean run is evidence, not proof.

### TST-05 Use an emulator for tests that need the target's instruction set but not its peripherals

Some behavior depends on the target's code generation rather than on
hardware: startup code, the C library, stack use, the image as linked.
Running the firmware image under an emulator (QEMU, Renode) tests it without
hardware. Emulated peripherals are models: they don't show real timing, and
may not match the silicon in details the reference manual leaves open.

### TST-06 Validate timing, interrupts and peripherals on the target

On the target, test what only the target can show: interrupt latency and
nesting, critical sections against real interrupts, register layouts against
the silicon, DMA and cache behavior, worst-case stack depth
([CON-07](concurrency.md#con-07-bound-the-worst-case-stack-depth-from-the-shipped-build-no-recursion-in-interrupt-context)),
and timing under load. Test the build you ship
([BLD-05](build.md#bld-05-enable-lto-in-release-builds-measure-the-saving-and-test-the-lto-image-as-shipped)).
Record which checks ran on hardware and which didn't; a test plan that
lists only host results doesn't cover these.
