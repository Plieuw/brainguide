/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Nuno Zimas (BRAINIAC tone_test), see LICENSE-MIT.
 * Retained startup for SINE-0, based on pinned upstream commit. */
.syntax unified
.cpu cortex-m7
.thumb
.section .vectors,"a",%progbits
.word __stack_top
.word reset
.rept 164
.word fault
.endr

.text
.global reset
.thumb_func
.type reset,%function
reset:
    cpsid i
    ldr r0, =__stack_top
    msr msp, r0
    movs r1, #0
    msr control, r1
    isb
    ldr r0, =0xe000e010      /* SysTick off */
    str r1, [r0]
    ldr r0, =0xe000ed08      /* vector table */
    ldr r2, =0x24000000
    str r2, [r0]
    dsb
    isb
    ldr r0, =0xe000ef50      /* fresh instruction cache, then on */
    str r1, [r0]
    dsb
    isb
    ldr r0, =0xe000ed14
    ldr r2, [r0]
    orr r2, r2, #(1 << 17)
    str r2, [r0]
    dsb
    isb
    ldr r0, =__bss_start
    ldr r1, =__bss_end
    movs r2, #0
1:  cmp r0, r1
    bhs 2f
    str r2, [r0], #4
    b 1b
2:  movs r0, #0
    bl main_loop
3:  b 3b

.thumb_func
.type fault,%function
fault:
    b fault
