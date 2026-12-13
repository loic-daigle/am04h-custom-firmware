/* Our code lives in the zero-filled cave between .ARM.exidx end (0xB4B48) and the .data load image
 * (0xBA4A4). It is loaded with the image and never touched by the stock firmware. */
MEMORY {
    CAVE  (rwx) : ORIGIN = 0xB4B50, LENGTH = 0xBA4A0 - 0xB4B50
    /* second cave: the dead stock USB-host stack (see inject.py, docs/dead_code.md). Code and
     * constants only: it holds stock bytes until we write it, so no .data / .bss there. */
    CAVE2 (rx)  : ORIGIN = 0x72270, LENGTH = 0x731B8 - 0x72270
    CAVE3 (rx)  : ORIGIN = 0x71E4C, LENGTH = 0x7221E - 0x71E4C
    CAVE4 (rx)  : ORIGIN = 0x73588, LENGTH = 0x73944 - 0x73588
    CAVE5 (rx)  : ORIGIN = 0x75154, LENGTH = 0x75458 - 0x75154
    CAVE6 (rx)  : ORIGIN = 0x75C2C, LENGTH = 0x75EF8 - 0x75C2C
    CAVE7 (rx)  : ORIGIN = 0x48A44, LENGTH = 0x48E38 - 0x48A44
    CAVE8 (rx)  : ORIGIN = 0x7AE90, LENGTH = 0x7B360 - 0x7AE90
}
SECTIONS {
    .text2 : { */menu.c.o(.text .text.* .rodata .rodata.*) */usbname.c.o(.text .text.* .rodata .rodata.*) } > CAVE2
    .text3 : { */keymap.c.o(.text .text.* .rodata .rodata.*) */crosshair.c.o(.text .text.* .rodata .rodata.*) } > CAVE3
    .text5 : { */uvc.c.o(.text .text.* .rodata .rodata.*) */idle.c.o(.text .text.* .rodata .rodata.*) */dashcam.c.o(.text .text.* .rodata .rodata.*) } > CAVE5
    .text8 : { */audmem.c.o(.text .text.* .rodata .rodata.*) */remote.c.o(.text .text.* .rodata .rodata.*) */offlog.c.o(.text .text.* .rodata .rodata.*) */movfile.c.o(.text .text.* .rodata .rodata.*) } > CAVE8
    .text7 : { */sdlog.c.o(.text .text.* .rodata .rodata.*) */encstep.c.o(.text .text.* .rodata .rodata.*) } > CAVE7
    .text6 : { */memstat.c.o(.text .text.* .rodata .rodata.*) */usbfix.c.o(.text .text.* .rodata .rodata.*) */defaults.c.o(.text .text.* .rodata .rodata.*) */pcview.c.o(.text .text.* .rodata .rodata.*) } > CAVE6
    .text4 : { */motion.c.o(.text .text.* .rodata .rodata.*) } > CAVE4
    .text : { KEEP(*(.text.hook*)) *(.text*) *(.rodata*) } > CAVE
    .data : { *(.data*) } > CAVE
    .bss  : { *(.bss*) *(COMMON) } > CAVE
    /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }
}
