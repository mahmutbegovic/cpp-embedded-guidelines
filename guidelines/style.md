# Style

Naming is checked by clang-tidy and layout by clang-format, using the configs
in [`config/`](../config).

### STY-01 Name everything `lower_case`, except `CamelCase` template parameters and concepts; private members end in `_`, `constexpr` variables start with `c_`

| Element | Rule | Example |
| --- | --- | --- |
| Namespaces, classes, structs, functions, methods, variables | `lower_case` | `hal::uart`, `get_reading()` |
| Template parameters | `CamelCase` | `Traits`, `Field`, `UartImpl` |
| Concepts | `CamelCase` | `Arithmetic`, `FieldOf` |
| Private members | trailing `_` | `handle_`, `current_state_` |
| `constexpr` variables | `c_` prefix | `c_baudrate_default`, `c_mask` |

Concept naming isn't checked by clang-tidy.

### STY-02 Format with the provided `.clang-format`

[`config/.clang-format`](../config/.clang-format): Allman braces, 4-space
indent, 80 columns, no space before parentheses (`if(`, `while(`), no
single-line functions or `if` statements.

### STY-03 Pass the provided `.clang-tidy`

[`config/.clang-tidy`](../config/.clang-tidy) enables `bugprone-*`, `misc-*`,
`clang-analyzer-*`, `modernize-*`, `performance-*`, `portability-*` and
`readability-*`, and four checks from `cppcoreguidelines-*` that enforce rules
here. Every enabled check is an error (`WarningsAsErrors: '*'`). It leaves out:

| Check | Why |
| --- | --- |
| `modernize-use-trailing-return-type` | style this repository doesn't use |
| `performance-no-int-to-ptr` | memory-mapped I/O needs integer-to-pointer casts |
| `readability-identifier-length` | short names are fine in short scopes |
| `performance-enum-size` | contradicts [TYP-04](types.md#typ-04-use-enum-class-specify-the-underlying-type-only-when-size-or-representation-matters) |
| `bugprone-dynamic-static-initializers` | clang-tidy 19 reports `constexpr` static data members of class templates, which are constant-initialized |

Headers under a `vendor/` directory are excluded. It sets no language
standard; clang-tidy takes it from `compile_commands.json`
([BLD-08](build.md#bld-08-export-compile_commandsjson-and-run-clang-tidy-against-it)).
Tested with clang-tidy 19: `clang-tidy --verify-config` accepts the file, the
example code passes, and each fixture in `tests/tidy/violations/` fails with
the check listed below.

Automated coverage of the rules is partial. Where a rule has a check, the
check finds some violations, not all:

| Rule | Check | Coverage |
| --- | --- | --- |
| MEM-01 | `cppcoreguidelines-no-malloc`; the link-time guard (MEM-03) | partial: `malloc` family and the linked image |
| CT-01 | `cppcoreguidelines-macro-usage` | macros that could be constants or functions |
| TYP-05 | `bugprone-narrowing-conversions`; `-Wconversion` (BLD-03) | integer narrowing into signed types; the compiler covers unsigned |
| TYP-08 | `cppcoreguidelines-pro-type-member-init` | members left uninitialized by a constructor |
| CLS-02 | `modernize-use-override` | an override without `override` |
| CLS-04 | `cppcoreguidelines-special-member-functions` | that the five are declared together, not that they are right |
| ERR-06 | `bugprone-unused-return-value`, `-Werror=unused-result` | `[[nodiscard]]` and listed types such as `std::expected` |
| CON-02 | none | `volatile` misuse and unprotected sharing need review |
| STY-01 | `readability-identifier-naming` | the cases configured below |
| STY-02 | `clang-format --dry-run --Werror` | full |

Rules without an entry have no automated check here. The other enabled
checks find defects these rules don't name.

### STY-04 Order includes: standard, third-party, project

```cpp
#include <array>
#include <cstdint>
#include <span>

#include <etl/vector.h>
#include <lfs.h>

#include <hal/uart.hpp>
#include <util/units.hpp>
```

Separate the groups with a blank line; clang-format sorts within each group.

Use the angle-bracket form for headers found through the include path and
the quoted form for headers relative to the including file (Core Guidelines
SF.12).
