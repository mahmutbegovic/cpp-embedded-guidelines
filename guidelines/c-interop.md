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
  struct vendor_uart_api // forwards to the C API
  {
      vendor_uart_api() = delete;
      static vendor_status transmit(vendor_uart_handle *h, std::uint8_t *data,
                                    std::uint16_t size, std::uint32_t timeout)
      {
          return VENDOR_UART_Transmit(h, data, size, timeout);
      }
  };

  template <typename CApi> class uart_impl : public uart
  {
      // calls CApi::transmit(...) and translates its status
  };

  uart_impl<vendor_uart_api> port;
  ```

The repository's examples use link-time substitution:
`tests/support/fake_vendor_uart.cpp` implements the vendor function for the
host tests, and the same `examples/src/vendor_uart.cpp` is built for the host
and the firmware.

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
    // lfs_file_read takes an lfs_size_t and returns the count as an
    // lfs_ssize_t, so read at most what the return type can report. A short
    // read is part of read()'s contract.
    constexpr std::size_t c_max_read = std::numeric_limits<lfs_ssize_t>::max();
    const std::size_t size = std::min(buffer.size(), c_max_read);
    const lfs_ssize_t n = lfs_file_read(&fs_, &file_, buffer.data(),
                                        static_cast<lfs_size_t>(size));
    if(n < 0)
    {
        return std::unexpected(translate(n));
    }
    return static_cast<std::size_t>(n);
}
```

The pointer and the length can't get out of sync at the call site
([MEM-06](memory.md#mem-06-pass-buffers-as-stdspan-not-as-a-pointer-and-a-length)).
The span's length is a `std::size_t`; the C API's length type is often
narrower. Check the length before converting it
([TYP-05](types.md#typ-05-range-check-a-narrowing-conversion-before-it-a-static_cast-shows-the-narrowing-but-doesnt-check-it)),
then either do what the API's contract allows (a short read, chunked writes)
or return an error. If the C function rejects an empty buffer or a null
pointer, handle the empty span before the call. A span doesn't validate how
it was constructed: a wrong pointer or count passed to its constructor is
still wrong.

### CI-04 Use `const_cast` only at the C call, with a comment

From `examples/src/vendor_uart.cpp`:

<!-- snippet: examples/src/vendor_uart.cpp#vendor_uart_write -->
```cpp
std::expected<void, uart_error>
vendor_uart::write(std::span<const std::byte> data) noexcept
{
    // The C API takes a 16-bit nonzero length: send in chunks, and send
    // nothing for an empty span.
    constexpr std::size_t c_max_chunk =
        std::numeric_limits<std::uint16_t>::max();
    while(!data.empty())
    {
        const auto chunk = data.first(std::min(data.size(), c_max_chunk));
        // VENDOR_UART_Transmit is documented not to modify the buffer; its
        // parameter just isn't const.
        auto *bytes = const_cast<std::uint8_t *>(
            reinterpret_cast<const std::uint8_t *>(chunk.data()));
        const auto status = VENDOR_UART_Transmit(
            handle_, bytes, static_cast<std::uint16_t>(chunk.size()),
            c_timeout_ms);
        if(auto result = translate(status); !result)
        {
            return result;
        }
        data = data.subspan(chunk.size());
    }
    return {};
}
```

The wrapper's own interface stays const-correct. Cast away `const` only for a
function whose documentation says it doesn't modify the buffer; if it
might, copy the data into a buffer the wrapper owns. The wrapper also
translates every status code
([ERR-07](errors.md#err-07-never-discard-status-codes-from-underlying-c-apis)),
skips the call for an empty span, and splits writes longer than the API's
16-bit length. `tests/host/interop_test.cpp` checks each of these against a
fake vendor driver, including the exact bytes sent.

### CI-05 Declare C-callable symbols `extern "C"`

Interrupt handlers named in a vector table, C library hooks (`_write`,
`_read`, `_sbrk`, `_fstat` and similar) and callbacks registered with C code
need C linkage. Without it, the name is mangled and the C side silently uses
a default implementation instead.

```cpp
extern "C" void TIMER0_IRQHandler()
{
    timer_status::clear<timer_update_flag>();
    g_ticks.post(++g_tick_count);
}

extern "C" int _write(int fd, char *ptr, int len);
```
