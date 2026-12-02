// Must fail to link without no_static_destructors.cpp: registering a static
// destructor goes through newlib's atexit code, which can allocate.
struct with_destructor
{
    int value = 0;
    ~with_destructor()
    {
        value = 1;
    }
};
with_destructor g_object;
int main()
{
    return g_object.value;
}
