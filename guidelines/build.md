# Build

Compiler and linker settings for resource-constrained targets. The flags are
for GCC and Clang. [`config/flags.cmake`](../config/flags.cmake) applies the
target-independent ones to a CMake target.

### BLD-01 Pin the language standard and fail the build if the compiler can't provide it

Set `CMAKE_CXX_STANDARD 23`, `CMAKE_CXX_STANDARD_REQUIRED ON` and
`CMAKE_CXX_EXTENSIONS OFF`.

Without `CMAKE_CXX_STANDARD_REQUIRED`, CMake treats the standard as a request
and silently falls back to an older one when the compiler lacks support. With
extensions off, the build uses `-std=c++23` instead of `-std=gnu++23`, so
non-standard code fails to compile instead of working on one compiler only
(see [CT-05](compile-time.md#ct-05-dont-rely-on-compiler-extensions-in-constant-expressions)).

```cmake
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
```

### BLD-02 Disable exceptions, RTTI and thread-safe statics

Compile with `-fno-exceptions -fno-rtti -fno-threadsafe-statics`.

Exceptions bring unwind tables and the unwinder; RTTI brings `typeinfo` data
for every polymorphic class; thread-safe statics bring guard variables and
locking calls around every function-local static. Errors are reported in the
return type instead ([errors.md](errors.md)). Without thread-safe statics, see
[CON-06](concurrency.md#con-06-no-function-local-statics-in-code-reachable-from-interrupt-context).

### BLD-03 Build with `-Wall -Wextra`

These catch implicit conversions, unused results, missing initializers and
similar defects at no runtime cost. Fix warnings rather than suppressing them;
suppress a specific warning only for third-party headers.

### BLD-04 Put each function and object in its own section and garbage-collect unused sections at link time

Compile with `-ffunction-sections -fdata-sections`; link with
`-Wl,--gc-sections`.

The linker then drops every function and object that nothing references,
including unused parts of vendor libraries.

With LTO, pass `-ffunction-sections -fdata-sections` to the link step as
well. GCC generates the code at link time and does not take these flags from
the compile step, so without them the LTO output is a single `.text` section
and nothing in it is garbage-collected. CMake passes `CMAKE_CXX_FLAGS` to the
link step but not `target_compile_options`.
[MEM-03](memory.md#mem-03-make-heap-use-a-link-error) also relies on this.

### BLD-05 Enable LTO in release builds; measure the saving and test the LTO image as shipped

Link-time optimization inlines and removes code across translation units.
Typical savings are several percent of `.text`, and more for small images. Turn
it on through CMake rather than a raw `-flto`, so static libraries are archived
with the LTO-aware tools:

```cmake
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported)
if(ipo_supported)
    set_property(TARGET firmware PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    set_property(TARGET firmware PROPERTY INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
endif()
```

LTO changes what reaches the target, so:

- Mark symbols that are reached only from assembly, a linker script or by
  address `[[gnu::used]]`, and check the map file
  ([BLD-06](#bld-06-produce-a-map-file-and-a-size-report-on-every-build)) that
  they survived. A vector table defined in C++ is the usual case.
- Mark functions placed in a specific section (code executed from RAM, boot
  regions) `[[gnu::noinline]]`; otherwise they can be inlined into callers in
  other sections.
- Check in the map file that strong definitions win over weak ones.
- Run tests and stack analysis on the LTO build. Inlining changes stack
  frames, and LTO tends to expose latent undefined behavior and ODR violations.
- Keep debug builds without LTO.
- Prebuilt libraries gain nothing from LTO.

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

clang-tidy reads the exact flags of every translation unit from the compilation
database. With a cross compiler, clang-tidy may not find the compiler's own
system headers; pass them explicitly (for example with `--extra-arg=-isystem…`)
rather than adding source-level workarounds. The check set is in
[STY-03](style.md#sty-03-pass-the-provided-clang-tidy).
