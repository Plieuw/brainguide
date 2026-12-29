#!/bin/sh
# Compile and package offline only. Never accesses USB or writes hardware.
set -eu
cd "$(dirname "$0")/../.."
ARM=${ARM:-arm-none-eabi}
for tool in gcc objcopy size nm; do
    command -v "$ARM-$tool" >/dev/null || { echo "Missing $ARM-$tool"; exit 1; }
done
mkdir -p build/brains
OUT=build/brains
"$ARM-gcc" -Os -Wall -Wextra -Wpedantic -Werror -std=c99 -mcpu=cortex-m7 -mthumb -mfloat-abi=soft \
    -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -ffunction-sections -fdata-sections -nostdlib -T target/brains/link.ld \
    -Wl,--gc-sections,--build-id=none,-Map,"$OUT/sine0.map" \
    target/brains/start.S target/brains/main.c core/sine.c core/allpass.c -lgcc -o "$OUT/sine0.elf"
"$ARM-objcopy" -O binary -j .text "$OUT/sine0.elf" "$OUT/sine0.raw"
"$ARM-size" "$OUT/sine0.elf"
"$ARM-nm" -n "$OUT/sine0.elf" > "$OUT/sine0.symbols"
python3 tools/pack_sine0.py "$OUT/sine0.raw" "$OUT/BrainGuide_SINE-0.1_PREVIEW_program.bin" "$OUT/BrainGuide_SINE-0.1_PREVIEW_data.bin"
cp target/brains/PREVIEW-NOTICE.md "$OUT/"
(cd "$OUT" && sha256sum BrainGuide_SINE-0.1_PREVIEW_*.bin > SHA256SUMS)
