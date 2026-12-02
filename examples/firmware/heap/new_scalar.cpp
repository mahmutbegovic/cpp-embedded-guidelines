// Must fail to link: scalar new.
#include <cstdint>
void *volatile g_sink;
int main()
{
    g_sink = new std::uint32_t(1);
    return 0;
}
