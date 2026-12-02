// Must fail to link: array new.
#include <cstdint>
void *volatile g_sink;
int main()
{
    g_sink = new std::uint32_t[4];
    return 0;
}
