SECTIONS{ . = 0; .text : {KEEP(*(.vec)) *(.text*) *(.rodata*) *(.data*)} . = 0x20000000; .bss : {*(.bss*) *(COMMON)} /DISCARD/ : {*(.ARM.exidx*)} }
