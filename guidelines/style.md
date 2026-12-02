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
`readability-*`, minus `modernize-use-trailing-return-type`,
`performance-no-int-to-ptr` (memory-mapped I/O needs integer-to-pointer
casts) and `readability-identifier-length`. It sets no language standard;
clang-tidy takes it from `compile_commands.json`
([BLD-08](build.md#bld-08-export-compile_commandsjson-and-run-clang-tidy-against-it)).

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
