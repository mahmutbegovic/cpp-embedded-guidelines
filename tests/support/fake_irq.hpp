#ifndef CEG_TESTS_FAKE_IRQ_HPP
#define CEG_TESTS_FAKE_IRQ_HPP

namespace ceg::testing
{

// Interrupt policy for host tests: models one global interrupt-enable flag
// and records how critical sections use it.
struct fake_irq
{
    using state_type = bool; // interrupts were enabled

    static inline bool enabled = true;
    static inline int depth = 0;
    static inline int saves = 0;

    static state_type save_and_disable() noexcept
    {
        const bool was_enabled = enabled;
        enabled = false;
        ++depth;
        ++saves;
        return was_enabled;
    }

    static void restore(state_type was_enabled) noexcept
    {
        --depth;
        enabled = was_enabled;
    }

    static void reset() noexcept
    {
        enabled = true;
        depth = 0;
        saves = 0;
    }
};

} // namespace ceg::testing

#endif // CEG_TESTS_FAKE_IRQ_HPP
