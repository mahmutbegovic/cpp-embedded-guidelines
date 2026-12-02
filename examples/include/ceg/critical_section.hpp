#ifndef CEG_CRITICAL_SECTION_HPP
#define CEG_CRITICAL_SECTION_HPP

#include <concepts>

namespace ceg
{

// An interrupt-masking policy: saves the current state, masks, and restores
// the saved state. cortex_m.hpp has the Cortex-M implementation; tests use a
// fake.
template <typename Irq>
concept IrqPolicy = requires(typename Irq::state_type state) {
    {
        Irq::save_and_disable()
    } noexcept -> std::same_as<typename Irq::state_type>;
    { Irq::restore(state) } noexcept;
};

// [critical_section]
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
// [critical_section]

} // namespace ceg

#endif // CEG_CRITICAL_SECTION_HPP
