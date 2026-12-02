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

```cpp
template <typename Task, std::size_t Size> class sequencer
{
  public:
    sequencer() = delete;

    // Returns false if the queue is full; the task is not added.
    [[nodiscard]] static bool add(Task task)
    {
        const critical_section cs;
        if(queue.size() == Size)
        {
            return false;
        }
        queue.push(task);
        return true;
    }

    static void run()
    {
        std::optional<Task> next;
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
            next->execute();
        }
    }

  private:
    static inline std::priority_queue<Task, etl::vector<Task, Size>> queue{};
};
```

Interrupt handlers `add` work; the main loop calls `run`. A full queue is
reported to the caller, never dropped silently. A handler that can't do
anything better than drop the task counts the drop where the main loop can
report it. The sequencer is
static because interrupt handlers take no arguments and must reach it
([static storage](concurrency.md#static-storage-for-interrupt-shared-state)). Tasks hold an
`etl::delegate` and a priority
([MEM-08](memory.md#mem-08-bind-non-owning-callables-etldelegate-only-to-objects-that-outlive-them)).
Access to the queue follows
[CON-04](concurrency.md#con-04-do-check-then-act-inside-a-single-critical-section)
and [CON-05](concurrency.md#con-05-do-no-work-inside-a-critical-section-beyond-the-shared-access).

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

```cpp
class fake_accelerometer final : public accelerometer
{
  public:
    // The samples must be nonempty and outlive the fake.
    explicit fake_accelerometer(std::span<const data> samples)
        : samples_(samples)
    {
        expects(!samples_.empty());
    }
    data get_data() override
    {
        const data sample = samples_[index_];
        if(index_ + 1 < samples_.size())
        {
            ++index_; // then repeats the last sample
        }
        return sample;
    }

  private:
    std::span<const data> samples_;
    std::size_t index_ = 0;
};

TEST(tap_detector, detects_sudden_change)
{
    constexpr std::array<accelerometer::data, 3> samples{
        {{0, 1, 0}, {0, 1, 0}, {0, 2, 0}}};
    fake_accelerometer accel(samples);
    tap_detector detector(accel);

    EXPECT_FALSE(detector.run());
    EXPECT_FALSE(detector.run());
    EXPECT_TRUE(detector.run());
}
```

The algorithm takes its inputs through an interface
([CLS-01](classes.md#cls-01-use-virtual-interfaces-for-runtime-substitution-and-test-fakes-keep-them-small-with-a-protected-non-virtual-destructor))
or a template parameter, so the same source builds for the target and for a
host test runner.

### PAT-06 Prefer standard algorithms over hand-written loops

`std::find_if`, `std::lower_bound`, `std::copy_if`, `std::sort` and the
`std::ranges` versions work on `std::array` and ETL containers, state the
intent, and don't allocate (except those listed in
[MEM-01](memory.md#mem-01-no-dynamic-allocation)).
