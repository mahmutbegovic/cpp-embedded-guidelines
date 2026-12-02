// Must fail to link: newlib's stdio allocates its buffers through _malloc_r.
#include <cstdio>
int main()
{
    std::printf("%d\n", 1);
    return 0;
}
