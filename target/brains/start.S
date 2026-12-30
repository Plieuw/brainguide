/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Nuno Zimas (BRAINIAC tone_test), see LICENSE-MIT.
 * Retained startup for SINE-0, based on pinned upstream commit. */
.syntax unified
.cpu cortex-m7
.thumb
.section .vectors,"a",%progbits
#ifdef BRAIN_WIND
.word 0x24070000        /* what the loader sees; reset moves it to __stack_top */
#else
.word __stack_top
#endif
.word reset
#ifdef BRAIN_WIND
.rept 13
.word fault
.endr
.word tick             /* 15: SysTick, looks whether everything still moves */
.rept 57
.word fault
.endr
.word bg_audio_irq     /* interrupt 57: DMA2 stream 1 */
.rept 92
.word fault
.endr
#else
.rept 164
.word fault
.endr
#endif

.text
.global reset
.thumb_func
.type reset,%function
reset:
    cpsid i
#ifdef BRAIN_WIND
    /* From BRAINIAC: fast data memory on, and all of it written once, a word at
     * a time, before anything reads it. This also clears .bss there. */
    ldr r0, =0xe000ef94
    ldr r1, [r0]
    orr r1, r1, #1
    str r1, [r0]
    dsb
    isb
    ldr r0, =0x20000000
    ldr r1, =0x20020000
    movs r2, #0
9:  str r2, [r0], #4
    cmp r0, r1
    blo 9b
    dsb
    /* The same for the fast program memory: on, filled with the code that plays, and
     * the rest cleared. Eight bytes at a time, as its error correction wants. */
    ldr r0, =0xe000ef90
    ldr r1, [r0]
    orr r1, r1, #1
    str r1, [r0]
    dsb
    isb
    movs r0, #0
    movs r2, #0
    movs r3, #0
    ldr r1, =__sound_start
4:  cmp r0, r1
    bhs 4f
    strd r2, r3, [r0], #8
    b 4b
4:  ldr r1, =__sound_load
    ldr r4, =__sound_end
4:  cmp r0, r4
    bhs 4f
    ldrd r2, r3, [r1], #8
    strd r2, r3, [r0], #8
    b 4b
4:  movs r2, #0
    movs r3, #0
    ldr r1, =0x00010000
4:  cmp r0, r1
    bhs 4f
    strd r2, r3, [r0], #8
    b 4b
4:  dsb
    isb
#endif
    ldr r0, =__stack_top
    msr msp, r0
    movs r1, #0
    msr control, r1
    isb
    ldr r0, =0xe000e010      /* SysTick off */
    str r1, [r0]
#ifdef BRAIN_WIND
    ldr r0, =0xe000ed04      /* from BRAINIAC: a waiting SysTick or PendSV forgotten */
    mov r2, #0x0a000000
    str r2, [r0]
#endif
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
#ifdef BRAIN_WIND
    /* From BRAINIAC firmware/brains/start.S. The DMA buffer is cleaned to
     * memory after each rendered half (clean_region in main.c). */
    movs r1, #0
    ldr r0, =0xe000ed94      /* memory protection off: default map */
    dmb
    str r1, [r0]
    dsb
    isb
    ldr r0, =0xe000ed14      /* data cache: if off, forget its contents and turn it on */
    ldr r7, [r0]
    tst r7, #(1 << 16)
    bne 7f
    ldr r0, =0xe000ed84
    str r1, [r0]
    dsb
    ldr r0, =0xe000ed80
    ldr r1, [r0]
    ubfx r2, r1, #13, #15
    ubfx r3, r1, #3, #10
    ldr r0, =0xe000ef60
5:  mov r4, r3
6:  lsl r5, r4, #30
    orr r5, r5, r2, lsl #5
    str r5, [r0]
    subs r4, r4, #1
    bpl 6b
    subs r2, r2, #1
    bpl 5b
    dsb
    ldr r0, =0xe000ed14
    orr r7, r7, #(1 << 16)
    str r7, [r0]
    dsb
    isb
7:  /* From BRAINIAC: every interrupt the loader left behind (it ran USB) off and
     * forgotten. All but the audio one lead to fault, which would be silence. */
    ldr r0, =0xe000e180
    mov r1, #0xffffffff
    movs r3, #8
8:  str r1, [r0, #0x100]
    str r1, [r0], #4
    subs r3, r3, #1
    bne 8b
    dsb
    isb
#endif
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

#ifdef BRAIN_WIND
.thumb_func
.type tick,%function
tick:                    /* what was interrupted lies on the stack: r0-r3, r12, lr, pc, psr */
    mov r0, sp
    b bg_monitor

/* Every fault and every interrupt nobody asked for. The stack may be what broke,
 * so the report gets one of its own. */
.thumb_func
.type fault,%function
fault:
    cpsid i
    mrs r0, msp
    mrs r1, ipsr
    ldr r2, =bg_crash_stack+2048
    mov sp, r2
    bl bg_fault
    b .
#else
.thumb_func
.type fault,%function
fault:
    b fault
#endif
