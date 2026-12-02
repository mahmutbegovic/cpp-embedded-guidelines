/* Must fail to link: aligned_alloc from C code. */
#include <stdlib.h>
void *volatile g_sink;
int main(void)
{
    g_sink = aligned_alloc(16, 32);
    return 0;
}
