// ERR-08: what an out-of-range std::array::at() calls with -fno-exceptions
// depends on the library build. image_check asserts the observed behavior of
// newlib-nano's libstdc++_nano: it calls abort(), not __cxa_throw.
#include <array>
#include <cstddef>
volatile std::size_t g_index = 7;
int main()
{
    std::array<int, 4> values{};
    return values.at(g_index);
}
