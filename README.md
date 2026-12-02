# cpp-embedded-guidelines

Modern C++ guidelines for resource-constrained embedded systems.

The rules cover building, memory, error handling, types, compile-time
computation, templates, classes, hardware access, C interop, concurrency,
common patterns and style. Each rule has an ID, a one-line statement, the
reasoning behind it and, where it helps, code showing what to do and what to
avoid.

## Assumptions

- C++23, built with GCC 13 or later, or Clang 19 or later. Earlier Clang
  versions don't get `std::expected` from GCC's standard library.
- CMake as the build system.
- No heap, no exceptions, no RTTI.
- The [Embedded Template Library](https://www.etlcpp.com/) (ETL) for
  fixed-capacity containers and delegates, or an equivalent library.

## Contents

| File | IDs | Topic |
| --- | --- | --- |
| [build.md](guidelines/build.md) | BLD | Compiler and linker settings |
| [memory.md](guidelines/memory.md) | MEM | Static allocation, containers, callables |
| [errors.md](guidelines/errors.md) | ERR | Error handling without exceptions |
| [types.md](guidelines/types.md) | TYP | Strong types, enums, conversions, initialization |
| [compile-time.md](guidelines/compile-time.md) | CT | `constexpr`, `static_assert`, lookup tables |
| [templates.md](guidelines/templates.md) | TPL | Generic code, concepts, static polymorphism |
| [classes.md](guidelines/classes.md) | CLS | Interfaces, dependencies, ownership |
| [hardware.md](guidelines/hardware.md) | HW | Registers, fields, drivers |
| [c-interop.md](guidelines/c-interop.md) | CI | Wrapping C libraries |
| [concurrency.md](guidelines/concurrency.md) | CON | Interrupt handlers, shared data, critical sections |
| [patterns.md](guidelines/patterns.md) | PAT | Schedulers, observers, state machines, host testing |
| [style.md](guidelines/style.md) | STY | Naming, formatting, headers |

[AGENTS.md](AGENTS.md) lists every rule on one line, linked to its full text.

## Using the guidelines

**In code review**, refer to rules by ID: "MEM-08: this delegate is bound to a
temporary."

**With coding agents**, add the repository to your project (for example as a
git submodule) and point your project's `AGENTS.md` at it:

```markdown
Follow the C++ rules in docs/cpp-embedded-guidelines/AGENTS.md.
```

Claude Code reads `CLAUDE.md`; import the index there with
`@docs/cpp-embedded-guidelines/AGENTS.md`.

**In the build**, [`config/`](config) has ready-to-use files:

| File | Purpose |
| --- | --- |
| [`flags.cmake`](config/flags.cmake) | Applies the target-independent BLD rules to a CMake target |
| [`.clang-format`](config/.clang-format) | Formatting (STY-02) |
| [`.clang-tidy`](config/.clang-tidy) | Static analysis and naming (STY-03) |
| [`etl_profile.h`](config/etl_profile.h) | ETL bounds checks (MEM-05) |

## Relation to the C++ Core Guidelines

These rules apply the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)
to resource-constrained targets. They were checked against the Core
Guidelines for conflicts, but not exhaustively, rule by rule. These
deviations are deliberate:

| Core Guidelines | Here | Why |
| --- | --- | --- |
| NR.3: Don't avoid exceptions | ERR-01: Do not throw | The Core Guidelines cover this case in E.25–E.27; [errors.md](guidelines/errors.md) follows them. |
| Type.1 (type profile): Don't use `reinterpret_cast` | TYP-06, HW-01 | Memory-mapped I/O and C APIs need it; confined to register types and C wrappers. |
| I.2, I.3: Avoid non-`const` globals and singletons | State shared with interrupt handlers | Interrupt handlers take no arguments; see [concurrency.md](guidelines/concurrency.md#static-storage-for-interrupt-shared-state). |
| NL.17, NL.18: K&R-derived layout, `T& r`, `T* p` | STY-02: Allman braces, no space before `(`, `T &r`, `T *p` | Consistency with the book's code; the Core Guidelines give both as defaults for when there are no constraints. |

## Background

The rules are based on the book
[*C++ in Embedded Systems: A Practical Transition from C to Modern C++*](https://www.amazon.com/dp/B0F2MWYLWW)
and its [code repository](https://github.com/PacktPublishing/Cpp-in-Embedded-Systems).
For structuring firmware builds with CMake, see
[*Building Firmware with CMake*](https://www.amazon.com/dp/1807307433).

## License

[MIT](LICENSE).
