/* Must fail to link: realloc from C code. */
#include <stdlib.h>
void *volatile g_sink;
int main(void)
{
    g_sink = realloc(0, 16);
    return 0;
}
