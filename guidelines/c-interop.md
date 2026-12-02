# C interop

C APIs are used through one C++ wrapper each. The wrapper owns the casts, the
status translation and the resource lifetime.

### CI-01 Confine each C API to one C++ wrapper; code outside the wrapper doesn't include the C header

```cpp
// fs/file.hpp: no littlefs header here
class file
{
  public:
    [[nodiscard]] std::expected<std::size_t, error>
    read(std::span<std::byte> buffer);
    // ...
};

// fs/file.cpp: the only translation unit that includes <lfs.h>
```

The C header's macros and global names stay out of the rest of the code base,
and the casts ([CI-04](#ci-04-use-const_cast-only-at-the-c-call-with-a-comment)),
status translation ([ERR-07](errors.md#err-07-never-discard-status-codes-from-underlying-c-apis))
and ownership ([CI-02](#ci-02-make-a-wrapper-non-movable-when-the-c-library-tracks-objects-by-address-see-cls-04))
live in one place.

How to substitute the C library in tests:

- **Default: link-time substitution.** Build the wrapper against a fake
  implementation of the C functions in the test target. No source changes.
- **Static shim as a template parameter.** Only when one image or test binary
  needs several backends, or the wrapper must be header-only:

  ```cpp
struct vendor_uart // forwards to the C API
{
    vendor_uart() = delete;
    static int transmit(handle *h, const std::uint8_t *data, std::uint16_t size)
    {
        return VENDOR_UART_Transmit(h, data, size);
    }
};

template <typename CApi> class uart_impl : public hal::uart
{
    // calls CApi::transmit(...)
};

uart_impl<vendor_uart> uart;
```

### CI-02 Make a wrapper non-movable when the C library tracks objects by address (see CLS-04)

Some C libraries keep pointers to objects you pass them. For example,
littlefs links every open `lfs_file_t` into a list by its address. Moving such
an object leaves the library pointing at the old location, so delete the move
operations as well as the copy operations:

```cpp
class file
{
  public:
    file(const file &) = delete;
    file &operator=(const file &) = delete;
    file(file &&) = delete;
    file &operator=(file &&) = delete;

  private:
    lfs_file_t file_{};
};
```

### CI-03 Expose `std::span` wrappers over pointer-and-length C APIs

```cpp
[[nodiscard]] std::expected<std::size_t, error>
read(std::span<std::byte> buffer)
{
    // The count comes back as an lfs_ssize_t: read at most what it can hold.
    // A short read is part of read()'s contract.
    const std::size_t size = std::min<std::size_t>(
        buffer.size(), std::numeric_limits<lfs_ssize_t>::max());
    const lfs_ssize_t n = lfs_file_read(&fs_, &file_, buffer.data(),
                                        static_cast<lfs_size_t>(size));
    if(n < 0)
    {
        return std::unexpected(error::read_failed);
    }
    return static_cast<std::size_t>(n);
}
```

The pointer and the length can't get out of sync at the call site
([MEM-06](memory.md#mem-06-pass-buffers-as-stdspan-not-as-a-pointer-and-a-length)).
The span's `std::size_t` length is often wider than the C API's size type:
limit or check it before the conversion
([TYP-05](types.md#typ-05-no-implicit-narrowing-check-the-range-before-a-static_cast-and-pin-size-assumptions-with-static_assert)),
and return an error where the API's contract doesn't allow a partial
operation.

### CI-04 Use `const_cast` only at the C call, with a comment

```cpp
std::expected<void, uart_error> write(std::span<const char> data) override
{
    if(data.empty())
    {
        return {}; // the vendor API requires a nonzero size
    }
    if(!std::in_range<std::uint16_t>(data.size()))
    {
        return std::unexpected(uart_error::too_long);
    }
    // The vendor API takes a non-const pointer but doesn't modify the buffer.
    auto *ptr =
        reinterpret_cast<std::uint8_t *>(const_cast<char *>(data.data()));
    switch(VENDOR_UART_Transmit(&handle_, ptr,
                                static_cast<std::uint16_t>(data.size())))
    {
    case VENDOR_OK:
        return {};
    case VENDOR_BUSY:
        return std::unexpected(uart_error::busy);
    default:
        return std::unexpected(uart_error::hardware);
    }
}
```

The wrapper's own interface stays const-correct. Cast away `const` only for a
function documented not to modify the buffer. The wrapper also checks the
length against the API's size type and translates every status
([ERR-07](errors.md#err-07-never-discard-status-codes-from-underlying-c-apis)).

### CI-05 Declare C-callable symbols `extern "C"`

Interrupt handlers named in a vector table, C library hooks (`_write`,
`_read`, `_sbrk`, `_fstat` and similar) and callbacks registered with C code
need C linkage. Without it, the name is mangled and the C side silently uses
a default implementation instead.

```cpp
extern "C" void TIMER0_IRQHandler()
{
    timer0::status::clear<timer0::update_flag>();
    events.post(event::tick);
}

extern "C" int _write(int fd, char *ptr, int len);
```
