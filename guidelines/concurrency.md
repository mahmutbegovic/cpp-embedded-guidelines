# Concurrency

Interrupt handlers and the main loop share data. These rules keep that sharing
correct. For clearing status flags in handlers, see
[HW-04](hardware.md#hw-04-clear-write-0write-1-to-clear-flags-by-writing-the-mask-never-read-modify-write).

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

```cpp
extern "C" void UART0_IRQHandler()
{
    const auto byte = uart0::data::read();
    rx_queue.push(byte); // fixed-capacity, interrupt-safe queue
}

int main()
{
    while(true)
    {
        while(auto byte = rx_queue.pop())
        {
            protocol.feed(*byte);
        }
    }
}
```

No logging or `printf`, no blocking waits, no calls into code that takes a
critical section for long. The work runs in the main loop or a scheduled task
([PAT-02](patterns.md#pat-02-schedule-super-loop-work-with-a-fixed-capacity-priority-sequencer)).

### CON-02 Share data through a lock-free `std::atomic` or inside a critical section; `volatile` is for memory-mapped I/O only

```cpp
sample latest_sample{}; // shared with the handler
bool sample_ready = false;

extern "C" void ADC_IRQHandler()
{
    latest_sample = adc0::data::read();
    sample_ready = true;
}

std::optional<sample> next;
{
    const critical_section cs; // the handler can't run in here
    if(sample_ready)
    {
        next = latest_sample;
        sample_ready = false;
    }
}
if(next)
{
    process(*next); // a local copy, with interrupts enabled
}
```

An atomic `sample_ready` flag alone doesn't protect `latest_sample`. After the
main loop takes the flag, the handler can run again and overwrite the sample
while it is being read. Copy the sample and clear the flag together, with
the handler masked, then work on the copy. (On a single core the handler
runs to completion, so it needs no guard of its own.) A later update overwrites an unread one; use a queue if
every sample must be processed.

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

```cpp
class critical_section
{
  public:
    critical_section() : primask_(__get_PRIMASK())
    {
        __disable_irq();
    }
    ~critical_section()
    {
        __set_PRIMASK(primask_);
    }

    critical_section(const critical_section &) = delete;
    critical_section &operator=(const critical_section &) = delete;

  private:
    std::uint32_t primask_;
};
```

Restoring the saved state, rather than enabling interrupts unconditionally,
keeps nested critical sections correct and makes the guard safe to use where
interrupts are already disabled, including inside an interrupt handler. The
example uses CMSIS intrinsics; use the equivalent for your core.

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
object is initialized twice. A static that is constant-initialized has no
first-call initialization and is not affected; `constinit` makes the compiler
check that. Otherwise use namespace-scope objects with `constinit`, or
initialize before enabling interrupts.

```cpp
constinit std::array<std::uint8_t, 64> rx_buffer{};
```

### CON-07 Bound stack usage, check it with `-fstack-usage` on the shipped build, and use no recursion in interrupt context

Compile with `-fstack-usage` for per-function frame sizes, and
`-Wstack-usage=<bytes>` to warn about frames above a limit. Analyze the build
you ship: LTO and inlining change frame sizes
([BLD-05](build.md#bld-05-enable-lto-in-release-builds-measure-the-saving-and-test-the-lto-image-as-shipped)).
The per-function reports are inputs to a worst-case analysis, not a bound by
themselves. The worst case is the deepest main-loop call chain (including
calls through function pointers and virtual functions) plus the deepest
nesting of interrupt handlers, plus the exception frames the core pushes on
each interrupt entry.

Recursion makes the worst case unbounded. Don't use it in interrupt context,
and elsewhere only with a proven depth limit.
