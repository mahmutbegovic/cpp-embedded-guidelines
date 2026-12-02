#ifndef CEG_MAILBOX_HPP
#define CEG_MAILBOX_HPP

#include <atomic>
#include <cstdint>
#include <optional>
#include <type_traits>

#include <ceg/critical_section.hpp>

namespace ceg
{

// [mailbox]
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
// [mailbox]

// [atomic_mailbox]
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
// [atomic_mailbox]

} // namespace ceg

#endif // CEG_MAILBOX_HPP
