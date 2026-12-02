/* Must fail to link: malloc from C code. */
#include <stdlib.h>
void *volatile g_sink;
int main(void)
{
    g_sink = malloc(16);
    return 0;
}
