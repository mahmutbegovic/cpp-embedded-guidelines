# Memory

All memory is sized at compile time and placed statically or on the stack.
Fixed-capacity containers come from the standard library (`std::array`) and,
by default, the [Embedded Template Library](https://www.etlcpp.com/) (ETL).

### MEM-01 No dynamic allocation

Do not use `new`, `malloc` or anything that calls them: standard containers
with the default allocator, `std::string`, `std::function`
([MEM-07](#mem-07-no-stdfunction-use-a-function-pointer-a-template-parameter-or-etldelegate)),
`std::shared_ptr`, `std::make_unique`.

A heap fragments, takes non-deterministic time, and fails at runtime in ways
the type system doesn't show. Without exceptions, a failed allocation ends in
`abort()`. Static allocation makes memory use visible in the map file and
fixes it at link time.

Some standard algorithms allocate internally: `std::stable_sort`,
`std::stable_partition` and `std::inplace_merge` try to allocate a temporary
buffer. Prefer `std::sort` and `std::partition`, or check the map file.

### MEM-02 Use fixed-capacity containers, with capacity as a template parameter or `constexpr`

```cpp
template <typename T, std::size_t N> class ring_buffer
{
    std::array<T, N> data_{};
    // ...
};

etl::vector<subscriber *, 8> subscribers_;
static constexpr std::size_t c_max_tasks = 16;
```

The capacity is part of the type or a named constant, so it shows up in code
review and in the map file.

### MEM-03 Make heap use a link error

Link a guard into the firmware image that replaces every allocation entry
point with a function that calls one that is never defined. With
[BLD-04](build.md#bld-04-put-each-function-and-object-in-its-own-section-and-garbage-collect-unused-sections-at-link-time),
the linker discards entry points nothing uses and the image links; a
reference that survives fails the link with
`undefined reference to 'ceg_heap_allocation_is_forbidden'`, naming the
function that allocates.

From [`config/no_heap.cpp`](../config/no_heap.cpp), the C++ side replaces the
replaceable allocation functions, which is standard C++:

<!-- snippet: config/no_heap.cpp#no_heap_cpp -->
```cpp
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
```

The C side can't be replaced portably. On GNU toolchains, `ld --wrap=malloc`
redirects every undefined reference to `malloc` to `__wrap_malloc`, which the
guard defines the same way, for each C allocator and newlib's reentrant
variants. In CMake:

```cmake
embedded_cpp_firmware_options(firmware) # --gc-sections, map, LTO
embedded_cpp_no_heap(firmware)          # the guard and the --wrap options
```

`embedded_cpp_no_heap()` adds the guard's object file to the executable's own
sources, so it is always linked and doesn't depend on archive order, and
compiles it without LTO, because the LTO plugin doesn't see that `--wrap`
makes the `__wrap_` functions used.

Placement `new` is not affected: it constructs in existing storage. Neither
is a bounded arena the program manages itself (a pool of fixed-size blocks in
static storage): it doesn't call these functions, so the guard doesn't see
it, and its capacity is the program's to check.

**Verified** with GCC 13.2 (`arm-none-eabi`, newlib-nano), in Debug and in
MinSizeRel with LTO, by `examples/firmware/CMakeLists.txt`: every one of
these fails to link on the guard, and only on the guard:

- scalar, array, aligned and `nothrow` `new`;
- `malloc`, `calloc`, `realloc` and `aligned_alloc` called from C;
- `new` in a separately compiled static library;
- `printf` (newlib's stdio allocates its buffers);
- `abort()` from newlib (its signal code allocates; see
  [ERR-05](errors.md#err-05-route-stdterminate-and-abort-to-one-fail-stop-handler-that-enters-the-safe-state));
- a static object with a non-trivial destructor, with newlib's default
  registration;
- `std::pmr` ([MEM-04](#mem-04-if-a-standard-container-is-unavoidable-check-that-stdpmr-links-without-the-heap-otherwise-use-a-fixed-capacity-container)).

A compliant program, placement `new`, and a static destructor with
`config/no_static_destructors.cpp` link, and the compliant image contains no
allocator symbol.

**Not covered**:

- `--wrap` rewrites only undefined references between object files. A call
  inside the object file that defines `malloc` (or a library built so that it
  calls an internal name) bypasses it.
- Allocators with other names (an RTOS heap, a vendor pool) are not wrapped;
  add their names to `EMBEDDED_CPP_WRAPPED_ALLOCATORS` or check the map file.
- The compiler may remove an allocation it can prove unnecessary; the guard
  checks what is linked, not what the source says.
- Other toolchains and C libraries need their own list and technique. The
  test shows what one toolchain does; it doesn't prove no allocator exists.

newlib's default startup code calls `exit()` paths that allocate, so the
firmware fixture uses its own reset handler, which never calls `exit()`.
Static objects with non-trivial destructors register them at startup through
`__aeabi_atexit`, which allocates in newlib; firmware that never returns from
`main()` can link [`config/no_static_destructors.cpp`](../config/no_static_destructors.cpp),
which makes the registration a no-op.

Declaring the overloads `= delete` instead gives a compile error at the call
site with GCC, but it is not valid C++: a deleted definition must be the first
declaration, and `<new>` already declares these functions. Clang rejects it.

### MEM-04 If a standard container is unavoidable, check that `std::pmr` links without the heap; otherwise use a fixed-capacity container

```cpp
std::array<std::byte, 256> buffer{};
std::pmr::monotonic_buffer_resource resource{buffer.data(), buffer.size(),
                                             std::pmr::null_memory_resource()};
std::pmr::vector<std::uint8_t> bytes{&resource};
```

Pass `std::pmr::null_memory_resource()` as the upstream resource. The default
upstream is the heap, so an exhausted buffer would fall back to `new`. With
the null upstream, exhaustion fails instead (with exceptions disabled, it
ends the program; see [ERR-01](errors.md#err-01-do-not-throw)).

That keeps the container off the heap, but the library may still link the
heap. With GCC 13.2's `libstdc++_nano` for `arm-none-eabi`, it does: the
object file that defines `std::pmr::memory_resource` also constructs
`new_delete_resource()` at startup, which references aligned `operator new`.
Any use of `std::pmr`, including a resource you write yourself, links it, and
the heap guard rejects the program (`heap_pmr_null_upstream` in
`examples/firmware/CMakeLists.txt`). With that library, use fixed-capacity
containers ([MEM-02](#mem-02-use-fixed-capacity-containers-with-capacity-as-a-template-parameter-or-constexpr)).
With another library, link a test program under the guard before relying on
`std::pmr`.

A monotonic resource never frees memory before it is destroyed. Size the
buffer for the container's peak, including growth, or call `reserve()` once.

### MEM-05 Enable bounds checks on fixed-capacity containers (`ETL_CHECK_PUSH_POP`) and handle the full case

Without `ETL_CHECK_PUSH_POP`, `push_back` on a full `etl::vector` writes past
the end of its storage. Define it in `etl_profile.h`
([`config/etl_profile.h`](../config/etl_profile.h)), with `ETL_LOG_ERRORS`, and
register a handler. Checked with ETL 20.49.0 (`tests/host/etl_profile_test.cpp`,
with and without `NDEBUG`): a push on a full vector, or a pop on an empty one,
calls the handler and is not performed. Without `ETL_LOG_ERRORS`, ETL calls
`assert()` in debug builds and skips the operation silently in release
builds. Recheck when you change the ETL version or its configuration.

Make the handler treat the error as a bug (ERR-04): the firmware fixture's
handler calls `fatal_error`. The check stops memory corruption; it doesn't
decide what the program should do. Check capacity where a full container is
possible and report it:

```cpp
std::expected<void, error> register_sub(subscriber &sub)
{
    if(subs_.full())
    {
        return std::unexpected(error::no_capacity);
    }
    subs_.push_back(&sub);
    return {};
}
```

### MEM-06 Pass buffers as `std::span`, not as a pointer and a length

**Don't**

```cpp
void write(const char *data, std::size_t len);
```

**Do**

```cpp
void write(std::span<const char> data);
```

A span keeps the pointer and the length together, works with `std::array`,
`etl::vector` and C arrays, and lets a fixed size be part of the type
(`std::span<const std::uint8_t, 6>`).

A span is only as correct as its construction: built from a pointer and a
count, it trusts them. It doesn't own the data or extend its lifetime
([LIF-01](lifetime.md#lif-01-dont-let-a-span-string_view-or-other-view-outlive-the-data-it-refers-to)),
and in C++23 its `operator[]` is unchecked. Build spans from containers and
arrays where you can, and check indices that come from input.

### MEM-07 No `std::function`; use a function pointer, a template parameter or `etl::delegate`

`std::function` may allocate when the callable doesn't fit its internal buffer,
whose size is implementation-defined. Its copy semantics and type erasure hide
that cost.

| Need | Use |
| --- | --- |
| No state | function pointer |
| Callable type known at compile time | template parameter |
| Free function, member function or lambda chosen at run time | `etl::delegate` ([MEM-08](#mem-08-bind-non-owning-callables-etldelegate-only-to-objects-that-outlive-them)) |

### MEM-08 Bind non-owning callables (`etl::delegate`) only to objects that outlive them

`etl::delegate` stores a pointer to the callable, not a copy. A delegate bound
to a temporary dangles as soon as the full expression ends. It may appear to
work while the lambda captures nothing; the behavior is still undefined.

**Don't**

```cpp
task t([] { blink(); }); // temporary lambda; the delegate dangles
```

**Do**

```cpp
static constexpr auto blink_task = [] { blink(); };
task t(blink_task);

// Or bind a function or member function at compile time:
auto d = etl::delegate<void()>::create<blink>();
auto m = etl::delegate<void()>::create<led, &led::toggle>(status_led);
```
