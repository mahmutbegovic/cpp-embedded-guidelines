/* Must fail to link: calloc from C code. */
#include <stdlib.h>
void *volatile g_sink;
int main(void)
{
    g_sink = calloc(4, 4);
    return 0;
}
