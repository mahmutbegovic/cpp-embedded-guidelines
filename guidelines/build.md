# Build

Compiler and linker settings for resource-constrained targets. The flags are
for GCC and Clang with a GNU-compatible linker.
[`config/flags.cmake`](../config/flags.cmake) applies the target-independent
ones to CMake targets (CMake 3.25 or later):

```cmake
include(config/flags.cmake)                 # after project()
embedded_cpp_require_library_features()     # BLD-01

add_library(app STATIC ...)                 # every first-party library
embedded_cpp_target_options(app)
add_library(vendor_hal STATIC ...)          # vendor code: base warnings only
embedded_cpp_target_options(vendor_hal VENDOR)

add_executable(firmware ...)
embedded_cpp_target_options(firmware)
embedded_cpp_firmware_options(firmware)     # gc-sections, map, size, LTO
embedded_cpp_no_heap(firmware)              # MEM-03
```

The options are not propagated to dependents, so apply
`embedded_cpp_target_options()` to each first-party executable, static
library and object library; other target kinds are rejected. Link options,
the map file and the size report apply to executables only. The target's own
flags (`-mcpu`, `--specs=nano.specs`, the linker script) stay in the
toolchain file or the project. `examples/firmware/CMakeLists.txt` and
`tests/CMakeLists.txt` use the helper.

### BLD-01 Pin the language standard and fail the build if the compiler or library can't provide it

Set `CMAKE_CXX_STANDARD 23`, `CMAKE_CXX_STANDARD_REQUIRED ON` and
`CMAKE_CXX_EXTENSIONS OFF`.

```cmake
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
```

Without `CMAKE_CXX_STANDARD_REQUIRED`, CMake treats the standard as a request
and silently falls back to an older one when the compiler lacks support. With
extensions off, the build uses `-std=c++23` instead of `-std=gnu++23`.

That doesn't reject all extensions: GCC 13 accepts variable-length arrays and
zero-size arrays with `-std=c++23` without a diagnostic. `-Wpedantic` reports
them, so the first-party warning profile
([BLD-03](#bld-03-build-first-party-code-with-a-strict-warning-profile-and-vendor-code-with--wall--wextra))
includes it. Extensions the code needs on purpose (inline assembly,
`[[gnu::section]]`) don't trigger it. See also
[CT-05](compile-time.md#ct-05-dont-rely-on-compiler-extensions-in-constant-expressions).

A compiler version doesn't guarantee the library features: Clang uses the
system's libstdc++ by default, and `std::expected` arrived in libstdc++ 12
(and Clang could use it only from Clang 19). Check the feature-test macros the
code relies on, with the flags the targets use.
`embedded_cpp_require_library_features()` fails configuration unless
`__cpp_lib_expected` and `__cpp_lib_constexpr_charconv` (constexpr
`std::from_chars` for integers) are defined; pass other macros as arguments.

### BLD-02 Disable exceptions, RTTI and thread-safe statics

Compile with `-fno-exceptions -fno-rtti -fno-threadsafe-statics`.

Exceptions bring unwind tables and the unwinder; RTTI brings `typeinfo` data
for every polymorphic class; thread-safe statics bring guard variables and
locking calls around every function-local static. Errors are reported in the
return type instead ([errors.md](errors.md)).

These flags change the code you compile, not prebuilt libraries
([ERR-01](errors.md#err-01-do-not-throw)). Disabling thread-safe statics is a
project-wide decision: no function-local static with dynamic initialization
may then be reached concurrently, from an interrupt handler or from another
thread ([CON-06](concurrency.md#con-06-no-dynamically-initialized-function-local-statics-in-code-reachable-from-interrupt-context)).
Code that has to allow that, such as a library shared with an RTOS
application, needs the guards, and the RTOS must provide the locking they
call.

### BLD-03 Build first-party code with a strict warning profile, and vendor code with `-Wall -Wextra`

| Flag | Reports |
| --- | --- |
| `-Wall -Wextra` | the common defects (all code) |
| `-Wpedantic` | extensions that `-std=c++23` still accepts |
| `-Wconversion -Wsign-conversion` | implicit narrowing and sign changes ([TYP-05](types.md#typ-05-range-check-a-narrowing-conversion-before-it-a-static_cast-shows-the-narrowing-but-doesnt-check-it)) |
| `-Wshadow` | a name hiding another |
| `-Wdouble-promotion` | `float` silently computed as `double` |
| `-Wswitch-enum` (C++) | an unhandled enumerator, even with `default` |
| `-Werror=return-type` | a missing return |
| `-Werror=unused-result` | a discarded `[[nodiscard]]` result ([ERR-06](errors.md#err-06-mark-results-that-must-be-checked-nodiscard-and-check-them)) |

`embedded_cpp_target_options()` applies the whole profile to first-party
targets and only `-Wall -Wextra` to targets marked `VENDOR`; generator
expressions keep C++-only flags off C sources. Make warnings errors in CI
(`CMAKE_COMPILE_WARNING_AS_ERROR`, as the presets do). Third-party headers
are included as system headers (`SYSTEM` in `FetchContent_Declare`), so their
warnings don't fail first-party builds. Fix warnings rather than suppressing
them; where a suppression is justified, scope it to one line or one
third-party target and say why.

`tests/compile_fail/warnings.cpp` checks that the profile, as errors, rejects
an example of each warning with GCC 13 and Clang 19, and the strict-profile
target compiles all example code with it.

### BLD-04 Put each function and object in its own section and garbage-collect unused sections at link time

Compile with `-ffunction-sections -fdata-sections`; link with
`-Wl,--gc-sections`.

The linker then drops every function and object that nothing references,
including unused parts of vendor libraries that were built the same way.
Prebuilt libraries without separate sections are dropped only per object
file.

With LTO, code is generated at link time. With GCC 13.2 for `arm-none-eabi`,
the section flags from the compile step carried over: the firmware fixture
linked to the same image with and without repeating them at the link step.
Repeating them there is harmless, and `embedded_cpp_firmware_options()` does
it; check another toolchain's map file rather than assuming either way. The
heap guard relies on garbage collection
([MEM-03](memory.md#mem-03-make-heap-use-a-link-error)).

### BLD-05 Enable LTO in release builds; measure the saving and test the LTO image as shipped

Link-time optimization inlines and removes code across translation units.
Typical savings are several percent of `.text`, and more for small images. Turn
it on through CMake rather than a raw `-flto`, so static libraries are archived
with the LTO-aware tools, and fail configuration if it isn't available rather
than shipping a build that silently differs from the one you tested:

```cmake
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(NOT ipo_supported)
    message(FATAL_ERROR "LTO not available: ${ipo_error}")
endif()
set_property(TARGET firmware PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
set_property(TARGET firmware PROPERTY INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
```

An object reached only from assembly, a linker script or by address needs
two things. `[[gnu::used]]` stops the compiler from discarding it, but not the
linker's `--gc-sections`: put it in a section the linker script keeps with
`KEEP()`. From `examples/firmware/startup.cpp`:

<!-- snippet: examples/firmware/startup.cpp#vector_table -->
```cpp
// [[gnu::used]] keeps the compiler from discarding the table; KEEP() in the
// linker script keeps --gc-sections from discarding it (BLD-05).
[[gnu::used,
  gnu::section(".isr_vector")]] constinit const vector_entry g_vectors[17] = {
    reinterpret_cast<vector_entry>(&_estack), // initial stack pointer
    Reset_Handler,
    Default_Handler, // NMI
    Default_Handler, // HardFault
    Default_Handler, // MemManage
    Default_Handler, // BusFault
    Default_Handler, // UsageFault
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    Default_Handler, // SVCall
    Default_Handler, // DebugMonitor
    nullptr,
    Default_Handler,   // PendSV
    Default_Handler,   // SysTick
    TIMER0_IRQHandler, // IRQ 0
};
```

```text
.isr_vector : { KEEP(*(.isr_vector)) } > FLASH
```

The firmware fixture checks that `.isr_vector` is in the image, and that an
object marked only `[[gnu::used]]` in a section without `KEEP()` is removed.
GCC's `[[gnu::retain]]` keeps a section on targets whose object format and
linker support it; GCC 13.2 for `arm-none-eabi` ignores it with a warning.
Check the map file
([BLD-06](#bld-06-produce-a-map-file-and-a-size-report-on-every-build)).

LTO changes what reaches the target in other ways too:

- Mark functions placed in a specific section (code executed from RAM, boot
  regions) `[[gnu::noinline]]`; otherwise they can be inlined into callers in
  other sections. That stops one way of moving code, not all: anything they
  call must be placed too, and only the map file and a test on the target
  show the result.
- Check in the map file that strong definitions win over weak ones.
- Run tests and stack analysis on the LTO build. Inlining changes stack
  frames, and LTO tends to expose latent undefined behavior and ODR violations.
- Keep debug builds without LTO.
- Prebuilt libraries gain nothing from LTO.
- Code reached through GNU ld's `--wrap` may need to be compiled without LTO
  ([MEM-03](memory.md#mem-03-make-heap-use-a-link-error)).

Sizes depend on the toolchain build, not only the compiler version: two builds
of the same GCC can link different C libraries. Compare sizes on one toolchain.

### BLD-06 Produce a map file and a size report on every build

Link with `-Wl,-Map=<name>.map,--cref` and run `size` on the image after every
link.

The map file shows where every byte of flash and RAM goes and, with `--cref`,
which object pulled each symbol in. Comparing size reports between builds
catches regressions when they land, such as a stray floating-point `printf`,
exception support or a heap allocator being linked in.

### BLD-07 Use a minimal C library, and opt in to float formatting explicitly

Link the size-optimized variant of the C library that ships with the toolchain
(for example newlib-nano with `--specs=nano.specs`). These variants leave out
floating-point formatting by default; add it only where needed (for newlib-nano,
`-u _printf_float`).

Check the result in the size report: float formatting alone can cost several
kilobytes.

### BLD-08 Export `compile_commands.json` and run clang-tidy against it

```cmake
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

```sh
clang-tidy-19 -p build/host-clang --config-file=config/.clang-tidy <sources>
```

clang-tidy reads the exact flags of every translation unit from the compilation
database. Only the Makefile and Ninja generators write it. Pass the
configuration with `--config-file` when it isn't in a parent directory of the
sources. With a cross compiler, clang-tidy may not find the compiler's own
system headers; pass them explicitly (for example with `--extra-arg=-isystem…`)
rather than adding source-level workarounds. The check set is in
[STY-03](style.md#sty-03-pass-the-provided-clang-tidy).
