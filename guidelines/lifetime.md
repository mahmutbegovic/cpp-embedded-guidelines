# Lifetime

Static allocation decides where an object lives, not whether a reference to
it is still valid when it is used. A pointer, view or callback can outlive
what it refers to in firmware just as on a desktop, and a peripheral or an
interrupt handler can use memory after the code that set it up has moved on.

Related rules elsewhere: dependencies injected by reference
([CLS-03](classes.md#cls-03-inject-dependencies-by-reference-through-the-constructor))
and non-owning callables
([MEM-08](memory.md#mem-08-bind-non-owning-callables-etldelegate-only-to-objects-that-outlive-them)).

### LIF-01 Don't let a span, string_view or other view outlive the data it refers to

**Don't**

```cpp
std::string_view device_name()
{
    const etl::string<16> name = read_name();
    return name; // refers to a local that is destroyed on return
}

std::span<const std::uint8_t> payload(const frame &f)
{
    return std::span(f.bytes()); // fine only while f lives
}
auto bytes = payload(receive()); // the frame is a temporary: bytes dangles
```

**Do** return owning values (a fixed-capacity string or array), or take the
view as a parameter, so its lifetime is the caller's:

```cpp
etl::string<16> device_name();
void parse(std::span<const std::uint8_t> payload); // used during the call only
```

A view, a pointer or a reference stored in a member must refer to something
that outlives the object holding it; say so in a comment where it isn't
obvious. A span doesn't check how it was built
([MEM-06](memory.md#mem-06-pass-buffers-as-stdspan-not-as-a-pointer-and-a-length)).

### LIF-02 Construct a dependency before the object that uses it, and destroy it after

Injected dependencies are stored as pointers
([CLS-03](classes.md#cls-03-inject-dependencies-by-reference-through-the-constructor)).
In one scope, objects are destroyed in reverse order of construction, so
declare the dependency first:

```cpp
int main()
{
    board_uart uart(board::uart0);
    modem<board_uart> m(uart); // uart outlives m
    // ...
}
```

Across translation units, the order of dynamic initialization of
namespace-scope objects is unspecified. Make shared static objects
`constinit`, or construct them in `main` in dependency order.

### LIF-03 Unregister a callback before the object it calls is destroyed

A callback registered with a longer-lived component (a publisher, a driver, a
timer) is a pointer into the registrant. Tie the registration to an object
whose destructor removes it. From `examples/include/ceg/lifetime.hpp`:

<!-- snippet: examples/include/ceg/lifetime.hpp#subscription -->
```cpp
// A listener registered with a publisher stays registered exactly as long as
// its subscription object exists, so the publisher never calls a destroyed
// listener.
class listener
{
  public:
    virtual void notify(int value) noexcept = 0;

  protected:
    listener() = default;
    ~listener() = default;
    listener(const listener &) = default;
    listener &operator=(const listener &) = default;
    listener(listener &&) = default;
    listener &operator=(listener &&) = default;
};

template <std::size_t Capacity> class publisher
{
  public:
    class subscription
    {
      public:
        subscription(publisher &pub, listener &l) noexcept
            : pub_(&pub), listener_(&l), active_(pub.add(l))
        {
        }
        ~subscription()
        {
            if(active_)
            {
                pub_->remove(*listener_);
            }
        }
        subscription(const subscription &) = delete;
        subscription &operator=(const subscription &) = delete;
        subscription(subscription &&) = delete;
        subscription &operator=(subscription &&) = delete;

        // False if the publisher was full and the listener isn't registered.
        [[nodiscard]] bool active() const noexcept
        {
            return active_;
        }

      private:
        publisher *pub_;
        listener *listener_;
        bool active_;
    };

    void publish(int value) noexcept
    {
        for(listener *l : listeners_)
        {
            l->notify(value);
        }
    }

  private:
    [[nodiscard]] bool add(listener &l) noexcept
    {
        if(listeners_.full())
        {
            return false;
        }
        listeners_.push_back(&l);
        return true;
    }
    void remove(listener &l) noexcept
    {
        for(auto it = listeners_.begin(); it != listeners_.end(); ++it)
        {
            if(*it == &l)
            {
                listeners_.erase(it);
                return;
            }
        }
    }

    etl::vector<listener *, Capacity> listeners_;
};
```

The subscription can't be copied or moved, so it can't outlive the scope it
was made in. A lambda that escapes (stored in a delegate, a task, a
registry) must not capture by reference anything that ends sooner: a local,
a parameter, or `this` of an object that can be destroyed first.
`tests/host/behavior_test.cpp` checks that a listener stops being called when
its subscription ends.

### LIF-04 Keep a buffer alive and unchanged until the peripheral is done with it

A DMA transfer or an interrupt-driven transmit reads or writes the buffer
after the call that started it has returned. A stack buffer then dangles, and
reusing the buffer corrupts the transfer.

**Don't**

```cpp
void send_status(dma_tx<uart_dma> &tx)
{
    std::array<std::byte, 8> frame = encode_status();
    static_cast<void>(tx.start(frame)); // frame is gone before DMA reads it
}
```

**Do** give the buffer a lifetime longer than the transfer, and don't touch
it until the driver says the transfer is complete. From `lifetime.hpp`:

<!-- snippet: examples/include/ceg/lifetime.hpp#dma_tx -->
```cpp
// Owns the "in flight" state of an asynchronous transmit. The buffer is
// borrowed from start() until the transfer completes: the caller keeps it
// alive and unmodified, and can't start another transfer meanwhile.
enum class dma_error
{
    busy,
    empty
};

template <typename Channel> class dma_tx
{
  public:
    explicit dma_tx(Channel &channel) noexcept : channel_(&channel)
    {
    }

    [[nodiscard]] std::expected<void, dma_error>
    start(std::span<const std::byte> buffer) noexcept
    {
        if(busy())
        {
            return std::unexpected(dma_error::busy);
        }
        if(buffer.empty())
        {
            return std::unexpected(dma_error::empty);
        }
        channel_->start(buffer);
        return {};
    }

    // The buffer may be reused or released only once this returns false.
    [[nodiscard]] bool busy() const noexcept
    {
        return channel_->busy();
    }

  private:
    Channel *channel_; // never null: set from a reference
};
```

If the core has a data cache, clean it before a DMA read and invalidate it
after a DMA write; the target's reference manual defines what is needed.
Host tests can check the driver's state logic (`tests/host/behavior_test.cpp`),
not the hardware's timing or cache behavior
([TST-06](testing.md#tst-06-validate-timing-interrupts-and-peripherals-on-the-target)).

### LIF-05 Don't keep an iterator, pointer or view into a container across a change to it

```cpp
auto it = std::ranges::find(listeners_, &l);
listeners_.push_back(&other); // may invalidate it (std::vector)
listeners_.erase(it);         // undefined if it was invalidated
```

Fixed capacity doesn't make iterators stable: `etl::vector::erase` and
`insert` shift elements, so iterators and pointers at or after the position
no longer refer to the same element. Look the position up again after
changing the container. Changing a container while iterating over it (a
listener that unsubscribes from inside `notify`) needs the same care: defer
the change, or iterate in a way the container documents as safe.

### LIF-06 Construct everything an interrupt handler uses before enabling that interrupt

An interrupt handler can run as soon as its interrupt is enabled. Anything it
touches must be fully constructed by then:

- Objects in static storage are `constinit` where possible, so they are
  initialized before any code runs
  ([CON-06](concurrency.md#con-06-no-dynamically-initialized-function-local-statics-in-code-reachable-from-interrupt-context)).
  The mailbox and the sequencer in `examples/firmware/main.cpp` are.
- Anything else is constructed in `main` before the interrupt is enabled in
  the peripheral and the interrupt controller.
- Static constructors run from the startup code before `main`, before the
  application has enabled any interrupt source. Don't enable one from a
  constructor: other static objects may not be constructed yet.

Tear-down mirrors this: disable the interrupt before destroying what it uses.
