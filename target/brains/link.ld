/* SPDX-License-Identifier: GPL-3.0-only
 * RAM application layout documented by brain_surgery and BRAINIAC. */
ENTRY(reset)
MEMORY { AXI (rwx) : ORIGIN = 0x24000000, LENGTH = 0x3FFF0 }
SECTIONS {
  .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) *(.data*)
            . = ALIGN(4); } > AXI
  .bss (NOLOAD) : { . = ALIGN(32); __bss_start = .;
                    *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > AXI
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
  __stack_top = 0x24070000;
  ASSERT(SIZEOF(.text) <= 0x3FFE0, "program record too large")
  ASSERT(__bss_end <= 0x2403FFF0, "BSS exceeds reserved application region")
}
