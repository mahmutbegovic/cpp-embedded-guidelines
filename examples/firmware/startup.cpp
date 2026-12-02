// Minimal Cortex-M startup for the link fixtures: vector table, .data/.bss
// initialization, static constructors, main(). Unlike the C library's default
// startup it never calls exit(), which links in allocating exit handling.

#include <cstdint>

extern "C"
{
    extern std::uint32_t _sidata;
    extern std::uint32_t _sdata;
    extern std::uint32_t _edata;
    extern std::uint32_t _sbss;
    extern std::uint32_t _ebss;
    extern std::uint32_t _estack;

    void __libc_init_array();
    void ceg_call_main(); // call_main.c: C++ code can't call main()

    [[noreturn]] void Reset_Handler();
    void Default_Handler();
}

extern "C" void Default_Handler()
{
    while(true)
    {
    }
}

// Handlers the application doesn't define fall back to Default_Handler.
extern "C" [[gnu::weak, gnu::alias("Default_Handler")]] void
TIMER0_IRQHandler();

namespace
{
using vector_entry = void (*)();

// [vector_table]
// [[gnu::used]] keeps the compiler from discarding the table; KEEP() in the
// linker script keeps --gc-sections from discarding it (BLD-05).
[[gnu::used,
  gnu::section(".isr_vector")]] constinit const vector_entry g_vectors[17] = {
    reinterpret_cast<vector_entry>(&_estack), // initial stack pointer
    Reset_Handler,
    Default_Handler, // NMI
    Default_Handler, // HardFault
    Default_Handler, // MemManage
    Default_Handler, // BusFault
    Default_Handler, // UsageFault
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    Default_Handler, // SVCall
    Default_Handler, // DebugMonitor
    nullptr,
    Default_Handler,   // PendSV
    Default_Handler,   // SysTick
    TIMER0_IRQHandler, // IRQ 0
};
// [vector_table]
} // namespace

extern "C" [[noreturn]] void Reset_Handler()
{
    for(auto *src = &_sidata, *dst = &_sdata; dst < &_edata;)
    {
        *dst++ = *src++;
    }
    for(auto *dst = &_sbss; dst < &_ebss;)
    {
        *dst++ = 0;
    }
    __libc_init_array(); // static constructors, before interrupts are enabled
    ceg_call_main();
    while(true)
    {
    }
}
