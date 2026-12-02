/* Generic Cortex-M memory map for the link fixtures: 128 KiB flash at
 * 0x08000000, 16 KiB RAM at 0x20000000. The images are linked and inspected,
 * not run on hardware. */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 16K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    /* BLD-05: nothing references the vector table, so --gc-sections would
     * remove it without KEEP. [[gnu::used]] only stops the compiler from
     * dropping it. */
    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    /* Retention fixture: kept with KEEP. Its .ceg_used_only twin has no rule
     * here and is garbage-collected. */
    .ceg_kept :
    {
        KEEP(*(.ceg_kept))
    } > FLASH

    .text :
    {
        *(.text*)
        *(.rodata*)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
        __preinit_array_start = .;
        KEEP(*(.preinit_array))
        __preinit_array_end = .;
        __init_array_start = .;
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } > FLASH

    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM
}
