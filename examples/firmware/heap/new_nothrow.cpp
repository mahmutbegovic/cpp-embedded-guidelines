// Must fail to link: nothrow new, scalar and aligned.
#include <new>
struct alignas(64) aligned_block
{
    unsigned char bytes[64];
};
void *volatile g_sink;
void *volatile g_sink_aligned;
int main()
{
    g_sink = new(std::nothrow) int(1);
    g_sink_aligned = new(std::nothrow) aligned_block;
    return 0;
}
