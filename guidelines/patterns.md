# Patterns

Structures that recur in firmware. Each has a run-time and a compile-time form;
pick the compile-time form when the participants are known at build time.

### PAT-01 Prefer compile-time composition when the participants are fixed at build time

If the set of components, subscribers or states doesn't change at run time,
express it as types: variadic templates
([TPL-05](templates.md#tpl-05-use-fold-expressions-for-compile-time-fan-out)),
transition tables, or a compile-time composition library such as
[cib](https://github.com/intel/compile-time-init-build). Calls are direct, and
no registry has to be sized, filled or bounds-checked.

### PAT-02 Schedule super-loop work with a fixed-capacity priority sequencer

From `examples/include/ceg/sequencer.hpp`:

<!-- snippet: examples/include/ceg/sequencer.hpp#sequencer -->
```cpp
struct task
{
    void (*run)() = nullptr;
    std::uint8_t priority = 0; // higher runs first
};

// Fixed-capacity priority queue of tasks. Interrupt handlers add() work; the
// main loop calls run_one(). Tasks of equal priority run in unspecified order.
template <std::size_t Capacity, IrqPolicy Irq> class sequencer
{
  public:
    // constexpr, so a constinit instance is initialized before any code runs,
    // including interrupt handlers.
    constexpr sequencer() noexcept = default;

    // Returns false and counts the task as dropped if the queue is full.
    [[nodiscard]] bool add(task t) noexcept
    {
        const critical_section<Irq> cs;
        if(size_ == Capacity)
        {
            ++dropped_;
            return false;
        }
        tasks_[size_++] = t;
        std::ranges::push_heap(std::span(tasks_).first(size_), {},
                               &task::priority);
        return true;
    }

    // Runs the highest-priority task, outside the critical section.
    bool run_one() noexcept
    {
        std::optional<task> next;
        {
            const critical_section<Irq> cs;
            if(size_ == 0)
            {
                return false;
            }
            std::ranges::pop_heap(std::span(tasks_).first(size_), {},
                                  &task::priority);
            next = tasks_[--size_];
        }
        next->run();
        return true;
    }

    [[nodiscard]] std::uint32_t dropped() const noexcept
    {
        const critical_section<Irq> cs;
        return dropped_;
    }

  private:
    std::array<task, Capacity> tasks_{};
    std::size_t size_ = 0;
    std::uint32_t dropped_ = 0;
};
```

Interrupt handlers `add` work; the main loop calls `run_one`. Access to the
queue follows
[CON-04](concurrency.md#con-04-do-check-then-act-inside-a-single-critical-section),
and tasks run outside the critical section
([CON-05](concurrency.md#con-05-do-no-work-inside-a-critical-section-beyond-the-shared-access)).

A full queue is reported, not hidden: `add` returns `false` and counts the
task in `dropped()`. A handler usually can't do anything better than drop the
task, so it discards the result explicitly and the main loop reports the
count. From `examples/firmware/main.cpp`:

<!-- snippet: examples/firmware/main.cpp#main_loop -->
```cpp
std::uint32_t reported_drops = 0;
while(true)
{
    while(g_sequencer.run_one())
    {
    }
    if(const auto dropped = g_sequencer.dropped();
       dropped != reported_drops)
    {
        report_dropped_tasks(dropped - reported_drops);
        reported_drops = dropped;
    }
}
```

The instance is a `constinit` object in static storage, because interrupt
handlers take no arguments and must reach it
([static storage](concurrency.md#static-storage-for-interrupt-shared-state)),
and it must be initialized before the first interrupt can call `add`
([LIF-06](lifetime.md#lif-06-construct-everything-an-interrupt-handler-uses-before-enabling-that-interrupt)).
The constructor is `constexpr` so that `constinit` compiles. Tasks here hold a
function pointer; a task that needs an object holds an `etl::delegate` bound
to one that outlives it
([MEM-08](memory.md#mem-08-bind-non-owning-callables-etldelegate-only-to-objects-that-outlive-them)).
`tests/host/concurrency_test.cpp` checks the order, the overflow count and
that tasks run with interrupts enabled.

### PAT-03 Observer: a fixed-capacity runtime registry, or a variadic compile-time publisher

| Subscribers known at | Form |
| --- | --- |
| Run time | Publisher holding `etl::vector<subscriber *, N>`; `register_sub` reports a full registry ([MEM-05](memory.md#mem-05-enable-bounds-checks-on-fixed-capacity-containers-etl_check_push_pop-and-handle-the-full-case)) |
| Build time | `publisher<Subs...>` with static `update()`, fanned out with a fold expression ([TPL-05](templates.md#tpl-05-use-fold-expressions-for-compile-time-fan-out)) |

### PAT-04 State machines: `enum class` + `switch` when small, the state pattern when states carry behavior, a transition table when large

| Machine | Form |
| --- | --- |
| A few states and events | `enum class` state and event, `switch` on the state |
| States with their own behavior and data | State pattern: one class per state, events as tag types so each state overrides only the events it handles |
| Many states and transitions | A transition table, for example [Boost.SML](https://github.com/boost-ext/sml): `*"idle"_s + event<button> / start_advertising = "advertising"_s` |

Keep actions out of the transition logic in all forms, so the table or
`switch` reads as the specification.

### PAT-05 Keep algorithms hardware-independent and test them on the host with fakes

From `tests/support/fake_accelerometer.hpp`:

<!-- snippet: tests/support/fake_accelerometer.hpp#fake_accelerometer -->
```cpp
// Replays a sequence of samples, then repeats the last one. The samples are
// borrowed: the caller keeps them alive for the fake's lifetime.
class fake_accelerometer final : public accelerometer
{
  public:
    explicit fake_accelerometer(std::span<const data> samples) noexcept
        : samples_(samples)
    {
        expects(!samples_.empty());
    }

    data get_data() noexcept override
    {
        const data sample = samples_[index_];
        if(index_ + 1 < samples_.size())
        {
            ++index_; // saturates at the last sample
        }
        return sample;
    }

  private:
    std::span<const data> samples_;
    std::size_t index_ = 0;
};
```

```cpp
TEST(tap_detector, detects_a_jump_on_any_axis)
{
    constexpr std::array samples{data{0, 0, 1}, data{0, 0, 1}, data{0.6F, 0, 1},
                                 data{0.6F, 0, 1}};
    ceg::testing::fake_accelerometer accel(samples);
    ceg::tap_detector detector(accel);
    EXPECT_FALSE(detector.run()); // first sample sets the baseline
    EXPECT_FALSE(detector.run());
    EXPECT_TRUE(detector.run());
    EXPECT_FALSE(detector.run());
}
```

The algorithm takes its inputs through an interface
([CLS-01](classes.md#cls-01-use-virtual-interfaces-for-runtime-substitution-and-test-fakes-keep-them-small-with-a-protected-non-virtual-destructor))
or a template parameter, so the same source builds for the target and for a
host test runner.

Define what a fake does at its edges: this one rejects an empty script,
repeats its last sample instead of letting the index run on, and borrows the
samples, so they must outlive it
([LIF-01](lifetime.md#lif-01-dont-let-a-span-string_view-or-other-view-outlive-the-data-it-refers-to)).
More on host testing in [testing.md](testing.md).

### PAT-06 Prefer standard algorithms over hand-written loops

`std::find_if`, `std::lower_bound`, `std::copy_if`, `std::sort` and the
`std::ranges` versions work on `std::array` and ETL containers, state the
intent, and don't allocate (except those listed in
[MEM-01](memory.md#mem-01-no-dynamic-allocation)).
