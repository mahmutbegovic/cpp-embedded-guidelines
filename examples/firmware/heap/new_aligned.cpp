// Must fail to link: aligned new (alignment above the default).
struct alignas(64) aligned_block
{
    unsigned char bytes[64];
};
void *volatile g_sink;
int main()
{
    g_sink = new aligned_block;
    return 0;
}
