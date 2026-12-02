#!/bin/sh
# clang-format and clang-tidy over the first-party sources, as CI runs them.
# Needs a configured host-clang build (cmake --preset host-clang) for the
# compilation database.
set -eu
cd "$(dirname "$0")/.."
CLANG_FORMAT=${CLANG_FORMAT:-clang-format-19}
CLANG_TIDY=${CLANG_TIDY:-clang-tidy-19}
BUILD=${BUILD:-build/host-clang}

# STY-02: everything first-party; the vendor stand-ins are excluded.
git ls-files --cached --others --exclude-standard -- \
    '*.cpp' '*.hpp' '*.c' '*.h' \
    ':!:examples/include/ceg/vendor/*' ':!:examples/firmware/vendor_stub.*' |
    xargs "$CLANG_FORMAT" --style=file:config/.clang-format --dry-run --Werror

# STY-03: the translation units that cover the example headers, the vendor
# wrapper and the link-time helpers.
"$CLANG_TIDY" --version
"$CLANG_TIDY" -p "$BUILD" --config-file=config/.clang-tidy --quiet \
    tests/strict/instantiate.cpp \
    examples/src/vendor_uart.cpp \
    config/no_heap.cpp \
    config/no_static_destructors.cpp
echo "lint: clean"
