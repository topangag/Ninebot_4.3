OUTPUT_ARCH(riscv)
ENTRY(custom_lvgl_hook)

MEMORY
{
    /* V131: Boundary-corrected stock dead UI .text (165.625 KiB)
     * - Starts at 0x40074900: strictly past load_fonts error stubs (end 0x40074825)
     * - Ends   at 0x4009DF80: strictly before audio stubs (0x4009DF8E..0x4009DFFF) */
    DEAD_TEXT (rwx) : ORIGIN = 0x40074900, LENGTH = 0x00029680
    /* V131: 4.0 KiB .bss in stock ani_mgr dead .bss (32B aligned, auto-zeroed by stock _start) */
    DEAD_BSS  (rw)  : ORIGIN = 0x40428A20, LENGTH = 0x00001000
}

SECTIONS
{
    .entry 0x40074900 : {
        KEEP(*(.entry))
    } > DEAD_TEXT

    .text : ALIGN(4) {
        *(.text .text.*)
    } > DEAD_TEXT

    .rodata : ALIGN(4) {
        *(.rodata .rodata.* .srodata .srodata.*)
    } > DEAD_TEXT

    .data : ALIGN(4) {
        *(.data .data.* .sdata .sdata.*)
        . = ALIGN(4);
        _custom_data_end = .;
    } > DEAD_TEXT

    .bss (NOLOAD) : ALIGN(4) {
        _custom_bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(4);
        _custom_bss_end = .;
    } > DEAD_BSS

    /DISCARD/ : {
        *(.comment)
        *(.eh_frame)
        *(.riscv.attributes)
    }
}
