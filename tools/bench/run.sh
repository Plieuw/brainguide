#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# sh tools/bench/run.sh overlap   which models and knobs sound alike (python3-numpy)
# sh tools/bench/run.sh load      worst audio block per model (gcc-arm-none-eabi, qemu-system-arm)
set -e
cd "$(dirname "$0")/../.."; mkdir -p build
case "$1" in
overlap)
    cc -O2 -I. tools/bench/overlap.c core/*.c dsp/*.c -o build/overlap
    ./build/overlap 146832 > build/overlap_a & ./build/overlap 293665 > build/overlap_b; wait
    python3 tools/bench/overlap.py build/overlap_;;
load)
    arm-none-eabi-gcc -O2 -std=c99 -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -ffreestanding -fno-builtin \
        -fno-tree-loop-distribute-patterns -nostdlib -I. -T tools/bench/load.ld tools/bench/load.c \
        ui/controls.c core/*.c dsp/*.c -lgcc -o build/load.elf
    qemu-system-arm -M mps2-an500 -nographic -icount shift=0 -semihosting-config enable=on,target=native -kernel build/load.elf;;
*) echo "overlap or load"; exit 1;;
esac
