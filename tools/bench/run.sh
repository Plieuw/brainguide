#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# sh tools/bench/run.sh overlap   which models and knobs sound alike (python3-numpy)
# sh tools/bench/run.sh noise    how much of each model is noise, per knob
# sh tools/bench/run.sh tweak    how much a quick turn smears
# sh tools/bench/run.sh load      worst audio block per model (gcc-arm-none-eabi, qemu-system-arm)
set -e
cd "$(dirname "$0")/../.."; mkdir -p build
case "$1" in
overlap)
    cc -O2 -I. tools/bench/overlap.c core/*.c dsp/*.c -o build/overlap
    # four at a time, or the machine chokes
    for f in 146832 293665; do for m in 00 05 10 15 20 25; do echo $f $m; done; done |
        xargs -P4 -L1 sh -c './build/overlap $0 $1 $((${1#0}+5)) > build/overlap_$0_$1'
    cat build/overlap_146832_* > build/overlap_a; cat build/overlap_293665_* > build/overlap_b; rm build/overlap_[12]*_*
    python3 tools/bench/overlap.py build/overlap_;;
noise|tweak)
    cc -O2 -I. tools/bench/$1.c core/*.c dsp/*.c -lm -o build/bench_$1
    for m in 0 5 10 15 20 25; do echo $1 $m; done |
        xargs -P4 -L1 sh -c './build/bench_$0 $1 $(($1+5)) > build/$0_$1'
    python3 tools/bench/$1.py build/$1;;
load)
    arm-none-eabi-gcc -O2 -funroll-loops -fpeel-loops -fno-tree-pre -flto -fwhole-program -std=c99 -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -ffreestanding -fno-builtin \
        -fno-tree-loop-distribute-patterns -nostdlib -I. -T tools/bench/load.ld tools/bench/load.c \
        ui/controls.c core/*.c dsp/*.c -lgcc -o build/load.elf
    qemu-system-arm -M mps2-an500 -nographic -icount shift=0 -semihosting-config enable=on,target=native -kernel build/load.elf;;
*) echo "overlap, noise, tweak or load"; exit 1;;
esac
