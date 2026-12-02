#ifndef CEG_CORTEX_M_HPP
#define CEG_CORTEX_M_HPP

#include <cstdint>

#if !defined(__ARM_ARCH)
#error "cortex_m.hpp is for Arm Cortex-M targets"
#endif

namespace ceg
{

// [cortex_m_irq]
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
// [cortex_m_irq]

} // namespace ceg

#endif // CEG_CORTEX_M_HPP
