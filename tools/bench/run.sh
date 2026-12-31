#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# sh tools/bench/run.sh overlap   which models and knobs sound alike (python3-numpy)
# BG_LIVE=1 BG_SEED=117 BG_PITCHES="196000 392000" sh tools/bench/run.sh overlap
# sh tools/bench/run.sh noise    how much of each model is noise, per knob
# sh tools/bench/run.sh tweak    how much a quick turn smears
# sh tools/bench/run.sh live    how far apart they stay while played: slides, swells, turns
# sh tools/bench/run.sh load      worst audio block per model (gcc-arm-none-eabi, qemu-system-arm)
set -e
cd "$(dirname "$0")/../.."; mkdir -p build
case "$1" in
overlap)
    cc -O2 -I. tools/bench/overlap.c core/*.c dsp/*.c -o build/overlap
    # four at a time, or the machine chokes
    set -- ${BG_PITCHES:-146832 293665}
    [ "$#" = 2 ] || { echo "Expected two pitches in mHz" >&2; exit 1; }
    for f do
        case "$f" in ''|*[!0-9]*) echo "Invalid pitch" >&2; exit 1;; esac
    done
    chunks=$(mktemp -d build/overlap.XXXXXX)
    for part in a b; do
        for m in 00 05 10 15 20 25; do echo "$1" "$m" "$chunks"; done |
            xargs -P4 -L1 sh -c './build/overlap "$0" "$1" $((${1#0}+5)) > "${2}/${1}"'
        cat "$chunks"/?? > build/overlap_"$part"
        rm "$chunks"/??
        shift
    done
    rmdir "$chunks"
    python3 tools/bench/overlap.py build/overlap_;;
noise|tweak)
    cc -O2 -I. tools/bench/$1.c core/*.c dsp/*.c -lm -o build/bench_$1
    for m in 0 5 10 15 20 25; do echo $1 $m; done |
        xargs -P4 -L1 sh -c './build/bench_$0 $1 $(($1+5)) > build/$0_$1'
    python3 tools/bench/$1.py build/$1;;
live)
    cc -O2 -I. tools/bench/live.c core/*.c dsp/*.c -o build/bench_live
    for m in 0 3 6 9 12 15 18 21 24 27; do echo $m; done |
        xargs -P4 -L1 sh -c './build/bench_live $0 $(($0+3)) > build/live_$0'
    python3 tools/bench/live.py build/live;;
load)
    arm-none-eabi-gcc -O2 -funroll-loops -fpeel-loops -fno-tree-pre -flto -fwhole-program -std=c99 -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -ffreestanding -fno-builtin \
        -fno-tree-loop-distribute-patterns -nostdlib -I. -T tools/bench/load.ld tools/bench/load.c \
        ui/controls.c core/*.c dsp/*.c -lgcc -o build/load.elf
    qemu-system-arm -M mps2-an500 -nographic -icount shift=0 -semihosting-config enable=on,target=native -kernel build/load.elf;;
*) echo "overlap, noise, tweak, live or load"; exit 1;;
esac
