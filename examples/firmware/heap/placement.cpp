// Must link: placement new constructs in existing storage; nothing is
// allocated.
#include <new>
alignas(int) unsigned char g_storage[sizeof(int)];
void *volatile g_sink;
int main()
{
    g_sink = new(g_storage) int(5);
    return 0;
}
