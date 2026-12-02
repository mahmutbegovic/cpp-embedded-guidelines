# Concurrency

Interrupt handlers and the main loop share data. These rules keep that sharing
correct. For clearing status flags in handlers, see
[HW-04](hardware.md#hw-04-clear-write-1-to-clear-and-write-0-to-clear-flags-with-a-dedicated-operation-never-with-set).
For buffers that outlive the call that starts a transfer, see
[LIF-04](lifetime.md#lif-04-keep-a-buffer-alive-and-unchanged-until-the-peripheral-is-done-with-it).

Code blocks marked "from" a file are copied from sources in this repository
that are compiled and tested; the others are illustrative.

## Static storage for interrupt-shared state

Interrupt handlers take no arguments, so anything they share with the main
loop lives in static storage: a namespace-scope object or a static class
member. This is the exception to the Core Guidelines' rules against non-const
global variables and singletons (I.2, I.3). Keep it narrow:

- Only state that an interrupt handler reads or writes.
- Internal linkage: an unnamed namespace in the file that defines the
  handler, or a private static member of the class that owns it.
- `constinit`, so it is initialized before any code runs
  ([CON-06](#con-06-no-dynamically-initialized-function-local-statics-in-code-reachable-from-interrupt-context)).
- Accessed only as the rules below allow.

### CON-01 Keep interrupt handlers short: set a flag or enqueue, then return

From `examples/firmware/main.cpp`:

<!-- snippet: examples/firmware/main.cpp#timer_isr -->
```cpp
extern "C" void TIMER0_IRQHandler()
{
    timer_status::clear<timer_update_flag>();
    g_ticks.post(++g_tick_count); // coalesces; g_ticks.overwritten() counts
    // A full sequencer refuses the task and counts it in dropped(); the main
    // loop reports the count. The handler has nothing else to do about it.
    static_cast<void>(g_sequencer.add({.run = process_tick, .priority = 10}));
}
```

No logging or `printf`, no blocking waits, no calls into code that takes a
critical section for long. The work runs in the main loop or a scheduled task
([PAT-02](patterns.md#pat-02-schedule-super-loop-work-with-a-fixed-capacity-priority-sequencer)).

Decide what happens when the queue or mailbox is full, and make it visible: a
handler can't wait for space, so it either drops the item or replaces an
older one. Count what it drops or replaces and report the count from the main
loop. Never let a full queue go unnoticed.

### CON-02 Share data through a lock-free `std::atomic` or inside a critical section; `volatile` is for memory-mapped I/O only

An atomic flag does not protect a separate object. In the following, the
handler can overwrite `latest_sample` while the main loop is reading it, after
the flag was already taken:

**Don't**

```cpp
std::atomic<bool> sample_ready{false};
sample latest_sample; // written by the handler, read by the main loop

if(sample_ready.exchange(false, std::memory_order_acquire))
{
    process(latest_sample); // the handler may be writing it right now
}
```

**Do**: keep the value and its "present" flag together, and read and clear
them in one critical section. From `examples/include/ceg/mailbox.hpp`:

<!-- snippet: examples/include/ceg/mailbox.hpp#mailbox -->
```cpp
// Passes the latest value from an interrupt handler to the main loop.
// Updates coalesce: a post() before the previous value was taken replaces
// it, and overwritten() counts how often that happened. Use a queue instead
// when every value must be processed.
template <typename T, IrqPolicy Irq> class mailbox
{
    static_assert(std::is_trivially_copyable_v<T>,
                  "copies happen with interrupts masked; keep T small");

  public:
    // Producer: the interrupt handler.
    void post(const T &value) noexcept
    {
        const critical_section<Irq> cs;
        if(full_)
        {
            ++overwritten_;
        }
        value_ = value;
        full_ = true;
    }

    // Consumer: the main loop. The value and the flag are read and cleared
    // together, so a post() can't interleave and the copy is coherent.
    [[nodiscard]] std::optional<T> take() noexcept
    {
        const critical_section<Irq> cs;
        if(!full_)
        {
            return std::nullopt;
        }
        full_ = false;
        return value_;
    }

    [[nodiscard]] std::uint32_t overwritten() const noexcept
    {
        const critical_section<Irq> cs;
        return overwritten_;
    }

  private:
    T value_{};
    bool full_ = false;
    std::uint32_t overwritten_ = 0;
};
```

The consumer gets a copy and processes it after the critical section ends
([CON-05](#con-05-do-no-work-inside-a-critical-section-beyond-the-shared-access)).
This mailbox keeps only the latest value; use a fixed-capacity queue when
every value must be processed.

A payload that fits in one lock-free atomic word needs no critical section:
publish the value and its "present" marker in a single store. From the same
file:

<!-- snippet: examples/include/ceg/mailbox.hpp#atomic_mailbox -->
```cpp
// Lock-free alternative for a payload that fits one lock-free atomic word:
// the value and its "present" marker are published in a single store, so
// there is no separate object to protect. Requires lock-free exchange.
class atomic_word_mailbox
{
  public:
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

    // Producer: stores a 31-bit payload; bit 31 marks it as present.
    void post(std::uint32_t payload) noexcept
    {
        word_.store((payload & c_payload_mask) | c_present,
                    std::memory_order_release);
    }

    [[nodiscard]] std::optional<std::uint32_t> take() noexcept
    {
        const auto word = word_.exchange(0, std::memory_order_acquire);
        if((word & c_present) == 0)
        {
            return std::nullopt;
        }
        return word & c_payload_mask;
    }

  private:
    static constexpr std::uint32_t c_present = 0x8000'0000U;
    static constexpr std::uint32_t c_payload_mask = 0x7FFF'FFFFU;
    std::atomic<std::uint32_t> word_{0};
};
```

`volatile` forces each access to happen but gives no atomicity and no
ordering with other memory accesses, so it doesn't make shared data safe.

Use `std::atomic<T>` only where `std::atomic<T>::is_always_lock_free` holds
on the target, and state it with `static_assert`. On cores without atomic
read-modify-write instructions (for example ARMv6-M), GCC reports even
`std::atomic<bool>` as not always lock-free: loads and stores compile inline,
but `exchange` and `fetch_add` become `__atomic_*` library calls that the C
library usually doesn't provide. On those cores, protect the shared data with
a critical section ([CON-03](#con-03-implement-critical-sections-as-raii-guards-that-save-and-restore-the-interrupt-state)).

### CON-03 Implement critical sections as RAII guards that save and restore the interrupt state

From `examples/include/ceg/critical_section.hpp`:

<!-- snippet: examples/include/ceg/critical_section.hpp#critical_section -->
```cpp
// Masks interrupts for its lifetime and restores the state found on entry, so
// nested use and use with interrupts already masked are correct.
template <IrqPolicy Irq> class critical_section
{
  public:
    critical_section() noexcept : state_(Irq::save_and_disable())
    {
    }
    ~critical_section()
    {
        Irq::restore(state_);
    }

    critical_section(const critical_section &) = delete;
    critical_section &operator=(const critical_section &) = delete;
    critical_section(critical_section &&) = delete;
    critical_section &operator=(critical_section &&) = delete;

  private:
    typename Irq::state_type state_;
};
```

The interrupt policy is a type parameter, so host tests can use a fake that
records nesting. For Arm Cortex-M, from `examples/include/ceg/cortex_m.hpp`:

<!-- snippet: examples/include/ceg/cortex_m.hpp#cortex_m_irq -->
```cpp
// Masks all interrupts with configurable priority on this core via PRIMASK.
// NMI and HardFault are not masked. This synchronizes with interrupt handlers
// on the same core only; it is not a lock for other cores or RTOS threads.
struct cortex_m_irq
{
    using state_type = std::uint32_t;

    static state_type save_and_disable() noexcept
    {
        state_type primask;
        asm volatile("mrs %0, primask\n\tcpsid i" : "=r"(primask) : : "memory");
        return primask;
    }

    static void restore(state_type primask) noexcept
    {
        asm volatile("msr primask, %0" : : "r"(primask) : "memory");
    }
};
```

Restoring the saved state, rather than enabling interrupts unconditionally,
keeps nested critical sections correct and makes the guard safe to use where
interrupts are already disabled, including inside an interrupt handler. The
host tests check nesting and restoration with a fake policy; the Cortex-M
policy itself is checked only by compiling it.

Masking interrupts excludes only the interrupt sources it masks, on the core
that masks them. It is not a lock between cores, it doesn't exclude a DMA
controller, and under an RTOS use the RTOS's primitives for sharing between
threads. If some interrupts must stay enabled (by priority masking, for
example), data they share needs another mechanism.

### CON-04 Do check-then-act inside a single critical section

**Don't**

```cpp
if(queue.size() < c_capacity) // an interrupt can fill the queue here
{
    const critical_section cs;
    queue.push(item);
}
```

**Do**

```cpp
{
    const critical_section cs;
    if(queue.size() < c_capacity)
    {
        queue.push(item);
    }
}
```

### CON-05 Do no work inside a critical section beyond the shared access

```cpp
std::optional<task> next;
{
    const critical_section cs;
    if(!queue.empty())
    {
        next = queue.top();
        queue.pop();
    }
}
if(next)
{
    next->execute(); // with interrupts enabled
}
```

Interrupt latency grows with the longest critical section. Copy the data out,
release the guard, then process it.

### CON-06 No dynamically initialized function-local statics in code reachable from interrupt context

With thread-safe statics disabled
([BLD-02](build.md#bld-02-disable-exceptions-rtti-and-thread-safe-statics)),
the first-call initialization of a function-local static has no guard. If an
interrupt calls the function while the main loop is initializing it, the
object is initialized twice, or used before it is initialized.

A static that is constant-initialized has no first-call initialization, so
this doesn't apply to it. Make that explicit with `constinit`, which fails to
compile if the initialization isn't constant. Prefer namespace-scope objects
with internal linkage for shared state:

```cpp
namespace
{
constinit std::array<std::uint8_t, 64> rx_buffer{};
}
```

Initialize anything else before enabling the interrupts that reach it
([LIF-06](lifetime.md#lif-06-construct-everything-an-interrupt-handler-uses-before-enabling-that-interrupt)).
The same hazard exists between RTOS threads, so the rule applies to code
reachable from more than one thread too.

### CON-07 Bound the worst-case stack depth from the shipped build; no recursion in interrupt context

Compile with `-fstack-usage` for per-function frame sizes, and
`-Wstack-usage=<bytes>` to warn about frames above a limit. These are inputs
to a worst-case analysis, not a bound by themselves. The bound comes from the
deepest call path, including calls through function pointers and virtual
functions, plus the deepest nesting of interrupt handlers that preemption
allows, plus what the hardware stacks on interrupt entry.

Analyze the build you ship: LTO and inlining change frame sizes
([BLD-05](build.md#bld-05-enable-lto-in-release-builds-measure-the-saving-and-test-the-lto-image-as-shipped)).
With GCC and LTO, the compile step reports only what it compiles; pass
`-fstack-usage` at link time as well, and the report comes from the link step
(`<output>.ltrans<N>.ltrans.su`). `config/flags.cmake` does both, and the
firmware fixture checks that the reports exist in Debug and Release builds.

Recursion makes the worst case unbounded. Don't use it in interrupt context,
and elsewhere only with a proven depth limit. Measure the stack on target as
well (fill it with a pattern and check the high-water mark), and treat the
measurement as a check of the analysis, not a replacement for it.
