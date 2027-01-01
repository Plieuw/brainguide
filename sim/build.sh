#!/bin/sh
# Builds one self-contained page: build/sim/index.html. Needs clang and lld.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/sim
clang --target=wasm32 -O2 -std=c99 -Wall -Wextra -Werror -ffreestanding -nostdlib -fno-builtin \
    -Wl,--no-entry -Wl,-z,stack-size=65536 sim/sim.c ui/vector_display.c core/wind.c core/organism.c core/critter.c core/sine.c core/allpass.c \
    dsp/vector_waveguide.c dsp/resonator.c dsp/string_tail.c dsp/solid.c dsp/space.c dsp/choir.c dsp/warp.c dsp/twist.c dsp/knots.c dsp/cross.c dsp/sympathy.c dsp/fold.c -o build/sim/brainguide.wasm
python3 - <<'PY'
import base64
page=open('sim/page.html').read()
wasm=base64.b64encode(open('build/sim/brainguide.wasm','rb').read()).decode()
assert page.count('@WASM@')==1
open('build/sim/index.html','w').write(page.replace('@WASM@',wasm))
PY
ls -l build/sim
