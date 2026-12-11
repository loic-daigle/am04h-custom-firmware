/* Our code lives in the zero-filled cave between .ARM.exidx end (0xB4B48) and the .data load image
 * (0xBA4A4). It is loaded with the image and never touched by the stock firmware. */
MEMORY {
    CAVE  (rwx) : ORIGIN = 0xB4B50, LENGTH = 0xBA4A0 - 0xB4B50
    /* second cave: the dead stock USB-host stack (see inject.py, docs/dead_code.md). Code and
     * constants only: it holds stock bytes until we write it, so no .data / .bss there. */
    CAVE2 (rx)  : ORIGIN = 0x72270, LENGTH = 0x731B8 - 0x72270
}
SECTIONS {
    .text2 : { */menu.c.o(.text .text.* .rodata .rodata.*) } > CAVE2
    .text : { KEEP(*(.text.hook*)) *(.text*) *(.rodata*) } > CAVE
    .data : { *(.data*) } > CAVE
    .bss  : { *(.bss*) *(COMMON) } > CAVE
    /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }
}
