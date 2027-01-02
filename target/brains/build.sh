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
OPT=-Os
LINK=target/brains/link.ld
PARTS="-j .text"
case "${1:-wind}" in
  wind) VERSION=GUIDE-0.44-96K; MODE=-DBRAIN_WIND; OPT="-O2 -funroll-loops -fpeel-loops -fno-tree-pre -flto"; LINK=target/brains/link_wind.ld; PARTS="-j .vectors -j .sound -j .text"; EXTRA="core/wind.c core/organism.c core/critter.c dsp/vector_waveguide.c dsp/resonator.c dsp/string_tail.c dsp/solid.c dsp/space.c dsp/choir.c dsp/warp.c dsp/twist.c dsp/knots.c dsp/cross.c dsp/sympathy.c dsp/fold.c ui/vector_display.c ui/controls.c ui/crash.c ui/splash.c ui/guests.c ui/canvas.c ui/keep.c" ;;
  sine) VERSION=SINE-0.1; MODE=; EXTRA= ;;
  *) echo "Unknown preview mode"; exit 1 ;;
esac
"$ARM-gcc" $OPT -Wall -Wextra -Wpedantic -Werror -std=c99 -mcpu=cortex-m7 -mthumb -mfloat-abi=soft \
    $MODE -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -ffunction-sections -fdata-sections -nostdlib -T $LINK \
    -Wl,--gc-sections,--build-id=none,-Map,"$OUT/sine0.map" \
    target/brains/start.S target/brains/main.c core/sine.c core/allpass.c $EXTRA -lgcc -o "$OUT/sine0.elf"
"$ARM-objcopy" -O binary $PARTS "$OUT/sine0.elf" "$OUT/sine0.raw"
"$ARM-size" "$OUT/sine0.elf"
"$ARM-nm" -n "$OUT/sine0.elf" > "$OUT/sine0.symbols"
python3 tools/pack_sine0.py "$OUT/sine0.raw" "$OUT/BrainGuide_${VERSION}_PREVIEW_program.bin" "$OUT/BrainGuide_${VERSION}_PREVIEW_data.bin"
cp target/brains/PREVIEW-NOTICE.md "$OUT/"
(cd "$OUT" && sha256sum BrainGuide_${VERSION}_PREVIEW_*.bin > SHA256SUMS)
