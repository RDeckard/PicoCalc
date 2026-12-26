ENTRY(reset_handler)
MEMORY {
   ROM (rx) : ORIGIN = 0x08000000, LENGTH = 16K
   SRAM (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}
SECTIONS {
   .vectors ORIGIN(ROM) : { KEEP(*(.vectors)) } > ROM
   .gate 0x08000200 : { KEEP(*(.gate)) } > ROM
   .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > ROM
   .data : { *(.data*) } > SRAM AT> ROM
   .bss (NOLOAD) : { _zero = .; *(.bss*) *(COMMON) . = ALIGN(4); _end = .; } > SRAM
   /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) }
   ASSERT(SIZEOF(.data) == 0, "Early startup has no data initializer")
   ASSERT(SIZEOF(.gate) == 24, "Unexpected maintenance ABI")
   ASSERT(_end <= 0x20000c00, "Do not touch warm handoff")
}
