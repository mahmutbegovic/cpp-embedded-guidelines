// MEM-01: cppcoreguidelines-no-malloc
#include <cstdlib>

void *allocate()
{
    return std::malloc(16);
}
