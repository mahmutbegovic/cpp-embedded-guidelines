// Host implementation of the fail-stop handler: report the location and
// abort, so death tests can observe it.
#include <cstdio>
#include <cstdlib>
#include <source_location>

#include <ceg/expects.hpp>

[[noreturn]] void ceg::fatal_error(std::source_location loc) noexcept
{
    std::fprintf(stderr, "fatal_error: %s:%u\n", loc.file_name(),
                 static_cast<unsigned>(loc.line()));
    std::abort();
}
