// Must fail to link: the allocation happens in a separately compiled static
// library (heap_library.cpp).
void *library_allocate();
void *volatile g_sink;
int main()
{
    g_sink = library_allocate();
    return 0;
}
