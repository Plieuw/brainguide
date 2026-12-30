# Articulation study for the 96 kHz engine

The module and simulator enable the live panel. Every new note captures
the playing force. One fast response shapes contact. A slower response
minus the fast one shapes the following resonance. Half of the remaining
slow response carries into the next stroke, capped at full scale.
Selecting another model clears both. Pitch changes through the glide API
leave these envelopes alone.

The table gestures in core/wind.c gives two control destinations, two
decay shifts and two signed Q15 depths per model. The nominal time
constants run from 11 to 683 ms. The existing MORPH smoothing also acts
on these controls. The 1.5 kHz update reuses the current control paths.
The shapes are design choices informed by the contrast between attack
and sustain in isolated notes. They are not fits to every instrument.

| Bank | Contact examples | Later response |
|---|---|---|
| Air | Stentor phase distortion, Diatom chiff, Xylem turbulence | Stentor brightness, Vocal Folds formant size, Lamprey coupling |
| Strings and bowl | Neuron friction, Fern pickup cancellation, Mitosis focus | Tree Rings body focus, Cochlea and Mycelium coupling |
| Solids | Heart beater noise, Fishbone radiation, Manta shell | Heart body, Fishbone wire contact, Sunflower radiation |

The unpatched test panel with alive disabled keeps the plain engine at
natural force. Above natural force that panel scales the new envelopes
by the positive effort. Direct use without a panel bypasses the new
gestures. The grid reads click, wires, radiation and shell mix directly,
so moving just these controls no longer triggers a full grid retune.

## Checks

Run make articulation-test to compare each live tone against a replay
with only the two new envelopes silenced. The test checks changed output,
pitch increment, output limits, relative decay and reset on selection.
For listening, build the host driver with the command below. It writes
two seconds per model in bank order, natural level, live panel enabled,
gate released after 1.5 seconds, native-endian signed 16-bit stereo.

    cc -O2 tools/articulation_demo.c core/*.c dsp/*.c -o build/articulation_demo
    build/articulation_demo > build/articulation.pcm

The branch retains the base firmware version and installer configuration.
It is experimental. Verify CPU headroom, levels and switching on the module
before publishing firmware.
