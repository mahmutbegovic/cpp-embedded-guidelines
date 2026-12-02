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

Replace the global `operator new` overloads with definitions that call a
function that is never defined:

```cpp
#include <cstddef>
#include <new>

// Never defined. Any operator new that survives --gc-sections references it,
// so heap use becomes a link error that names the calling function.
[[noreturn]] void heap_allocation_is_forbidden();

void *operator new(std::size_t)
{
    heap_allocation_is_forbidden();
}
void *operator new[](std::size_t)
{
    heap_allocation_is_forbidden();
}
void *operator new(std::size_t, std::align_val_t)
{
    heap_allocation_is_forbidden();
}
void *operator new[](std::size_t, std::align_val_t)
{
    heap_allocation_is_forbidden();
}
```

With [BLD-04](build.md#bld-04-put-each-function-and-object-in-its-own-section-and-garbage-collect-unused-sections-at-link-time),
unused replacements are discarded and the image links. A single
`std::vector::push_back` makes the link fail with
`undefined reference to heap_allocation_is_forbidden()`.

Declaring the overloads `= delete` instead gives a compile error at the call
site with GCC, but it is not valid C++: a deleted definition must be the first
declaration, and `<new>` already declares these functions. Clang rejects it.

### MEM-04 If a standard container is unavoidable, back it with `std::pmr` over a static buffer

```cpp
std::array<std::byte, 256> buffer{};
std::pmr::monotonic_buffer_resource resource{buffer.data(), buffer.size(),
                                             std::pmr::null_memory_resource()};
std::pmr::vector<std::uint8_t> bytes{&resource};
```

Pass `std::pmr::null_memory_resource()` as the upstream resource. The default
upstream is the heap, so an exhausted buffer would silently fall back to
`new`. With the null upstream, exhaustion fails instead (with
`-fno-exceptions`, it calls `abort()`).

A monotonic resource never frees memory before it is destroyed. Size the
buffer for the container's peak, including growth, or call `reserve()` once.

### MEM-05 Enable bounds checks on fixed-capacity containers (`ETL_CHECK_PUSH_POP`) and handle the full case

Without `ETL_CHECK_PUSH_POP`, `push_back` on a full `etl::vector` writes past
the end of its storage. Define it in `etl_profile.h`
([`config/etl_profile.h`](../config/etl_profile.h)). An overflowing push is then
dropped; with `ETL_DEBUG` defined (for example in debug builds) it also
asserts.

The check stops memory corruption; it doesn't decide what the program should
do. Check capacity where a full container is possible and report it:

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
