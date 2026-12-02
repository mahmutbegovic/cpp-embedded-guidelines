// Built into its own static library for library_alloc.cpp.
#include <cstdint>
void *library_allocate()
{
    return new std::uint32_t[8];
}
