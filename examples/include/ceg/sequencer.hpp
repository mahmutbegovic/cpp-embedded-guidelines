#ifndef CEG_SEQUENCER_HPP
#define CEG_SEQUENCER_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <ceg/critical_section.hpp>

namespace ceg
{

// [sequencer]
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
// [sequencer]

} // namespace ceg

#endif // CEG_SEQUENCER_HPP
