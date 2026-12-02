// Heap allocation guard (MEM-03). Link this object into firmware images with
// embedded_cpp_no_heap() from flags.cmake; compile it without LTO.
//
// Every allocation entry point below calls a function that is never defined.
// With --gc-sections, entry points nothing references are discarded and the
// image links. A reference to any of them that survives fails the link with
// "undefined reference to `ceg_heap_allocation_is_forbidden'".
//
// What this covers, and what it doesn't, is listed in guidelines/memory.md
// (MEM-03). Placement new is not affected: it is an inline library function
// that allocates nothing.

#include <cstddef>
#include <new>

extern "C" [[noreturn]] void ceg_heap_allocation_is_forbidden();

// [no_heap_cpp]
// Replaceable global allocation functions ([new.delete]): replacing them is
// standard C++. Deallocation functions are left alone; virtual destructors
// reference operator delete even in programs that never allocate.
// NOLINTBEGIN(misc-new-delete-overloads): operator delete is deliberately kept
void *operator new(std::size_t /*size*/)
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new[](std::size_t /*size*/)
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new(std::size_t /*size*/, std::align_val_t /*alignment*/)
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new[](std::size_t /*size*/, std::align_val_t /*alignment*/)
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new(std::size_t /*size*/,
                   const std::nothrow_t & /*tag*/) noexcept
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new[](std::size_t /*size*/,
                     const std::nothrow_t & /*tag*/) noexcept
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new(std::size_t /*size*/, std::align_val_t /*alignment*/,
                   const std::nothrow_t & /*tag*/) noexcept
{
    ceg_heap_allocation_is_forbidden();
}
void *operator new[](std::size_t /*size*/, std::align_val_t /*alignment*/,
                     const std::nothrow_t & /*tag*/) noexcept
{
    ceg_heap_allocation_is_forbidden();
}
// NOLINTEND(misc-new-delete-overloads)
// [no_heap_cpp]

// [no_heap_c]
// C allocation functions, reached through GNU ld's --wrap=<symbol>: the
// linker redirects undefined references to <symbol> into __wrap_<symbol>.
// The list matches newlib, including its reentrant _r variants, which its own
// stdio and atexit code call. The names are fixed by the linker and newlib.
// NOLINTBEGIN(bugprone-reserved-identifier, readability-identifier-naming)
struct _reent;

extern "C"
{
    void *__wrap_malloc(std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_calloc(std::size_t /*count*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_realloc(void * /*ptr*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_reallocf(void * /*ptr*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_aligned_alloc(std::size_t /*alignment*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_memalign(std::size_t /*alignment*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_valloc(std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap_pvalloc(std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__malloc_r(_reent * /*reent*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__calloc_r(_reent * /*reent*/, std::size_t /*count*/,
                           std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__realloc_r(_reent * /*reent*/, void * /*ptr*/,
                            std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__reallocf_r(_reent * /*reent*/, void * /*ptr*/,
                             std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__memalign_r(_reent * /*reent*/, std::size_t /*alignment*/,
                             std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__valloc_r(_reent * /*reent*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
    void *__wrap__pvalloc_r(_reent * /*reent*/, std::size_t /*size*/)
    {
        ceg_heap_allocation_is_forbidden();
    }
}
// NOLINTEND(bugprone-reserved-identifier, readability-identifier-naming)
// [no_heap_c]
