/* Our code lives in the zero-filled cave between .ARM.exidx end (0xB4B48) and the .data load image
 * (0xBA4A4). It is loaded with the image and never touched by the stock firmware. */
MEMORY { CAVE (rwx) : ORIGIN = 0xB4B50, LENGTH = 0xBA4A0 - 0xB4B50 }
SECTIONS {
    .text : { KEEP(*(.text.hook*)) *(.text*) *(.rodata*) } > CAVE
    .data : { *(.data*) } > CAVE
    .bss  : { *(.bss*) *(COMMON) } > CAVE
    /DISCARD/ : { *(.ARM.exidx*) *(.comment) *(.ARM.attributes) }
}
