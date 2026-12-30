/* SPDX-License-Identifier: GPL-3.0-only
 * Layout after BRAINIAC (MIT, see UPSTREAM.md): program, reverb and DMA buffer in
 * AXI memory, which the DMA can reach; everything else and the stack in DTCM,
 * which answers without waiting. AXI stays within the 256 KB proven by the loader. */
ENTRY(reset)
MEMORY { AXI (rwx) : ORIGIN = 0x24000000, LENGTH = 0x3FFF0
         DTCM (rw) : ORIGIN = 0x20000000, LENGTH = 0x20000 }
SECTIONS {
  .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) *(.data*)
            . = ALIGN(4); } > AXI
  .axi (NOLOAD) : { . = ALIGN(32); __bss_start = .;
                    *(.bss.axi*) . = ALIGN(4); __bss_end = .; } > AXI
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); __fast_end = .; } > DTCM
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
  __stack_top = 0x20020000;
  ASSERT(SIZEOF(.text) <= 0x3FFE0, "program record too large")
  ASSERT(__bss_end <= 0x2403FFF0, "BSS exceeds reserved application region")
  ASSERT(__fast_end <= 0x2001C000, "too little room for the stack")
}
