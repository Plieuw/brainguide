# Articulation study for the 96 kHz engine

The module and simulator enable the live panel. Every new note captures
the playing force. One fast response shapes contact. A slower response
minus the fast one shapes the following resonance. Half of the remaining
slow response carries into the next stroke, capped at full scale.
Selecting another model clears both. Pitch changes through the glide API
leave these envelopes alone.

The GESTURE lines in core/models.h gives two control destinations, two
decay shifts and two signed Q15 depths per model. The nominal time
constants run from 11 to 683 ms. The existing MORPH smoothing also acts
on these controls. The 1.5 kHz update reuses the current control paths.
The shapes are design choices informed by the contrast between attack
and sustain in isolated notes. They are not fits to every instrument.

| Bank | Contact examples | Later response |
|---|---|---|
| Air | Stentor phase distortion, Diatom chiff, Xylem turbulence | Stentor brightness, Vocal Folds formant size, Lamprey coupling |
| Strings and bowl | Neuron friction, Fern pickup cancellation, Mitosis focus | Tree Rings body focus, Cochlea coupling, Mycelium brightness |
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

Merged in GUIDE-0.18. Mycelium brightens instead of changing its coupling, which
cost 2300 instructions a block on the heaviest model. CPU headroom, levels and
switching have not been verified on the module yet.

## Coupled modulation on the live panel

Thirteen voices add a pitch-tracking sine before the existing audio partner
and feedback network. Its amplitude depends on the voice's measured level,
one of its two slow sources and one additional signal. The previous block
provides level and brightness, so the sound feeds back into the modulation.
Both output channels use the same multiplier. Silence stays silent.
There is no new cable assignment. The normalled knob sources and external
CV routing still work independently of this internal coupling.

| Model | Ratio to played pitch | Slow source | Additional signal |
|---|---:|---|---|
| Diatom | 1.500 | LFO | contact |
| Lamprey | 0.500 | envelope | inverse brightness |
| Vocal Folds | 1.245 | drift | body rise |
| Fern | 0.335 | dice | inverse brightness |
| Neuron | 3.600 | LFO | brightness |
| Tree Rings | 0.750 | envelope | body rise |
| Cochlea | 6.636 | envelope | brightness |
| Moth | 1.663 | drift | body rise |
| Amoeba | 0.189 | envelope | inverse brightness |
| Mitosis | 2.375 | dice | inverse brightness |
| Heart | 0.600 | dice | contact |
| Tortoise | 2.690 | dice | body rise |
| Flytrap | 3.375 | envelope | contact |

The modulation depth follows its target by roughly one eighth per
control update. Its phase continues across glides. Between 12 and 18 kHz
at 96 kHz the target fades to zero to limit high sidebands. This cannot
remove aliasing from all the nonlinear paths. Load shedding at level 2
also fades it out. The model selector clears phase, step and depth.

Feather had one as well, at 3.580. It made an acoustic mandolin sound out of tune and
was taken out in GUIDE-0.19; the figures below still include it.

### Reproduce the comparison

Run the following twice with the same benchmark tools, first against
core and dsp from 627b15f, then against the coupled revision.

    BG_LIVE=1 sh tools/bench/run.sh overlap
    BG_LIVE=1 BG_SEED=117 BG_PITCHES="196000 392000" sh tools/bench/run.sh overlap

Each run compares 30 models at 41 settings. Each setting combines features
of two pitches. The score counts the nearest other setting belonging to
the same model, using the existing spectral, temporal and harmonic features.
A high score can also result from narrower knob ranges. Inspect knob reach
and the worst pairs alongside the score. It is not a listening test.

| Pitch requests (Hz) | Same-model neighbours before | Coupled | Mean knob reach before / coupled |
|---|---:|---:|---:|
| 146.832 and 293.665 | 1017/1230 | 1091/1230 | 10.65 / 10.36 |
| 196 and 392, second seed | 1025/1230 | 1078/1230 | 10.64 / 10.34 |

The second pair was reserved for checking the chosen ratios. On that run
Fern rose from 25 to 30 matches out of 41, while Feather and Roots each
lost one match. The mean distance from each model's centre setting fell
by about 3%. These results cover the live panel with both attenuverters
centred. Patched modulation and the full pitch range remain outside this
comparison. Solids still fold pitch requests to the grid's usable range.
