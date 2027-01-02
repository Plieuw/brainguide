# BrainGuide: hand-over for agents

How to connect to the module over USB, and what differs on a Behringer Victor: [VICTOR.md](VICTOR.md).

For oscillator and control work, see the [GUIDE-0.29 audio path review](docs/optimization-029.md), [implemented physical models](docs/lively.md) and [earlier DSP handoff](docs/oscillator-handoff.md). The handoff describes `7c9b8ff`.

State of 30 December 2026. Branch `feature/native-96khz`: GUIDE-0.6
(`feature/acoustic-voices`, PR #1) at 96 kHz. Not to be merged into `main` unless
the owner says so. Version string `GUIDE-0.44-96K`.

**SINE-0.1 and GUIDE-0.10-96K (commit 87a972c) run on the owner's module**, installed
with our pages on 30 December 2026. The owner reports that it works, with
Mycelium, the heaviest model, at about 80 percent load and 90 when pushed hard
with reverb. Tuning, output level,
individual knobs and jacks, and notices were not reported on. 0.11 runs there too,
and its error screen works: the owner photographed ERROR 5 in Cochlea at 98
percent after 33 minutes, and thinks it comes from changing models at extreme
settings. 0.13 answers that (see the traps). Everything else
below comes from host tests, emulation and reading: do not write otherwise until
the owner reports it.

## What it is

Custom firmware for the Behringer BRAINS Eurorack module (STM32H750, 400 MHz
Cortex-M7, 128 x 64 OLED). Thirty physically inspired models in three banks of
ten. One model plays at a time. The instrument at noon is only the starting
point: the owner wants acoustics "from another world", expression first.

The owner (Plieuw, maker signature `plieuwski`) writes Dutch, tersely, often from
a phone. Answer in Dutch and briefly. Code and docs are in English.

Code comments name the instrument a model takes its physics from; names on the
display are organisms. `docs/front-panel.md` lists both.

## What the owner decided

- Tune stays tune. FREQ and V/OCT are the only pitch controls. Other knobs may
  bend pitch only in their outer half.
- Singing bowl, not marimba. Phase distortion, not FM.
- Equalize all models first, then one ceiling. No clipping as an effect.
- Output at Eurorack level.
- LEVEL runs from soft to far overblown, strings too. TRIG is force, not a gate.
- Every knob may shift the whole concept, and all parameters influence each other
  as one organism.
- The display has its own, biological style, crisp lines, no generic visuals. It
  need not depict the instrument. Models are named after what it draws.
- Knobs are read ahead between blocks and held still by a learned band (`turn` in
  `ui/controls.c`); new knob code takes `input`, never the raw reading.
- FREQ rests on pure intervals (`tune` in `ui/controls.c`); V/OCT is never quantized.
- Knobs reach twice as far as they did (`roomy`, `send`). FREQ and reverb excepted.
- Models that sound alike get another setup: other feedback, or the second phase
  oscillator (`seconds[]`).
- Reverb from cross-fed delay lines, small to gigantic, set with MODEL held.
- Recovery through SynthTribe is acceptable.
- 96 kHz native, optimised, BLEP where it helps.
- An empty attenuverter lets in a source chosen per model, not always an envelope;
  models that overlap get a ring modulator, pitch shifter or other partner. It must
  go through the network and the feedback.
- More feedback points with all-passes per model, driven by pairs of knobs.
- Rebuild `docs/manual.pdf` only when the owner asks for it. This goes before any
  other line here about rebuilding it.
- The manual is whimsical and in English, not technical; every line stays true to
  the tables. Rebuild it after changing names, macros or scenes.
- When it crashes the display shows an error code to photograph.
- Hardware order: the SINE build first, then this one. Neighbours: start quietly.

## Signal path

```
converters -> ui/controls.c -> bg_panel, force, notes
bg_wind_run (core/wind.c), a whole block at a time; bg_wind_tick is a run of one
 one sample at a time, because it feeds back:
  model_tick: pipe_tick | string_tick | bg_solid_tick
    bonds_tick   three feedback points inside the model (dsp/knots.c)
  loudness correction (loudness[][], strain_level[][])
  bg_twist_tick  partner: noise, ring, shift, phase or oscillator
  bg_warp_tick   feedback network; returns into the model next sample
 the rest of the block at once, because it only listens:
  bg_sympathy_tick, section_run
  bg_space_run   reverb, 16 frames per turn; on the module n is a multiple of 16
  ceiling        the only limiter
target/brains/main.c: 96 kHz I2S, 64 frames per block, two blocks per half buffer
```

| File | Role |
|---|---|
| `core/models.h` | Every model in one block: all its lines, from body to pets |
| `core/wind.c` | Engine, what the lines of a model mean, macros, notes, force, control tick |
| `core/organism.c` | Eight coupled organs behind all parameters |
| `core/critter.c` | What each creature on the display does, done to its sound: one table, on the clock of the drawings |
| `dsp/vector_waveguide.c` | Scattering mesh of 3 to 5 delay lines, one shared pool |
| `dsp/string_tail.c` | Karplus-Strong tails: four old notes ring under the new one |
| `dsp/resonator.c` | Body formants, bowl modes, feedback partial |
| `dsp/solid.c`, `dsp/grid.h` | FDTD grids: skins, plates, bar, coil; their rows, two nodes at once, with the same bits in plain C (`-DGRID_PLAIN`) |
| `dsp/warp.c` | All-pass and delay network, four wirings, and an organ (gill) in its way back |
| `dsp/twist.c` | Partners tuned to the note |
| `dsp/knots.c` | Three all-pass feedback points that turn each other |
| `dsp/cross.c` | Cross modulation between a struck object and a sine |
| `dsp/sympathy.c` | At most five open strings that ring along, see `open_strings()` |
| `dsp/fold.c` | Folds and turns a wave inside one cycle of itself |
| `dsp/blep.h`, `dsp/fixed.h` | Band-limited edges; one-instruction products, same bits in plain C |
| `dsp/space.c` | Sixteen-line reverb |
| `dsp/choir.c` | The choir that the toadstools hear in it: four tuned throats and two mouths, after the tank |
| `ui/controls.c` | Inputs, calibration, triggers, MODEL layer |
| `ui/crash.c` | The error screen, for a photograph. Codes in `docs/front-panel.md` |
| `ui/keep.c` | What survives switching off, and the spare calibration |
| `ui/splash.c` | The opening film, a pure function of time; `ui/crash.c` goes before it |
| `ui/guests.c` | Now and then one visitor in depth, who lives where the model lives, first behind the picture and then in front of it; anatomy has to be right. Nothing may show through anything: `apart()`, `channel()` and `hide()` in `ui/vector_display.c` |
| `ui/canvas.c` | Dots, lines, discs and the grey raster for all who draw on pixels |
| `ui/vector_display.c` | Thirty organisms plus the lungs of the reverb. `hide` clears a body so it covers what is behind |
| `target/brains/` | Registers, DMA, OLED, startup, link, build |
| `sim/` | The same engine and display as WebAssembly in one page |

### What to edit in `core/models.h`

One block per model, one line per table; a model without a line does not have it.
`core/wind.c` reads the file once for each table. The lines are, in the order below:
ABOUT or STRUCK (`presets`), STRING, BODY (`voices`), MESH (`vectors`), MADE_OF, KNOBS
(`macros`), WORLD, TEMPER, GILL, CREASE, PETS (`sources`), BONDS, STRAIN, BEYOND, LOUDNESS,
FORCED (`strain_level`), and further CROSS, LINK, SYNC, SECOND, GESTURE, OVERTONE.

- `presets`, `strings`, `voices`, `vectors`, `materials`, `made_of`: the plain
  instruments.
- `macros[model][knob]`: what a knob does inside the instrument, three routes.
- `worlds[model]`: wiring and routes into the feedback network. They grow with
  the square of the knob.
- `tempers[model]`: how much network, climbing echo, own will and noise suits the
  creature. The owner found that many models turned to noise too soon.
- `gills[model]`: one filter or delay in the way back of the network, only for the
  creatures that leave the time for it, chosen by how each is built. The drawing
  follows it through `bg_wind_gill`.
- `creases[model]`: fold, tanh curve, all-pass and feedback as one curve inside one cycle
  of the wave (`bg_crest_knit`), in front of the network or in it, the knob that opens it,
  where the all-pass stands (below zero the wave pushes itself back), how many folds, how
  symmetric, and what pushes it (sync, FM or PD). `BG_FOLD_PULSE` makes a block instead. Never as effects in
  a row: a held note stays periodic and hardly higher than it was. Strings fold before the older
  notes join. Chosen by measuring (`tools/bench/run.sh overlap`): Tree Rings, Tortoise,
  Sunflower and Beetle got less distinct or shrill by it and do without; Roots, Cochlea,
  Feather, Moth, Mitosis and Mycelium have no time left for it.
- `meetings[family]`: what each pair of knobs does together.
- `sources[model]`: what each attenuverter lets in without a cable.
- `bonds[model]`: per feedback point the pair of knobs, from, to, filter.
- `strains[model]`: four routes for force, at soft, halfway past and end.
- `beyond[model]`: winds, the two partials after a break; bows, the whistling
  harmonic and the period count of the growl; plucked, the feedback partial and
  the pitch bend.
- `loudness`, `strain_level`: **generated**. Never edit by hand. Run
  `python3 tools/level_models.py --write` after any change to sound. If a value
  sticks at +-120, reset that row to zero and run again.

Targets 0 to 15 are shared by winds and strings (`PD` to `CHIFF`); solids reuse
the same slots as `BG_S_*`. Targets 16 to 22 are `W_*`, the network and geometry.

### Control tick, once per 64 samples

`strain()` turns pressure into effort and force routes. `live()` feeds the organs
with knobs, breath, loudness, brightness, space and all parameters.
`macro_goals()` combines everything: same direction as a + b - ab, opposite
directions subtract, then the organs scale the result. Expensive retuning takes
turns between ticks (`todo`, `beat`), so no block pays for all of it.

## Rules that keep it working

- C99, integers only, no heap, no libc in `core`, `dsp` and `ui`.
- With every knob at noon and natural force the panel path must equal the plain
  engine bit for bit. `panel-test` checks this.
- `syncs[]` in `core/wind.c` lists the models with a hard-synced source instead
  of phase distortion. For those the FM jack is `bg_panel.sync`, in octaves, and
  not BITE. Sync never changes the pitch; `sync-test` guards this.
- Cross modulation: `cross` in `seconds[]` for blown and bowed models, `crosses[]`
  with `dsp/cross.c` for plucked and struck ones. It is there to keep pairs
  apart; check with `tools/bench/run.sh overlap`, also the "own" column, because
  a model can move away at noon and still lose itself when knobs turn.
- That holds for `bg_panel.alive=0`. The module and the simulator set it to 1:
  then `bg_critters[]` in `core/critter.c` moves timbre and loudness at the pace
  of `ui.turn`. Change a drawing's rhythm and you change its row there as well.
  A movement never touches pitch, stiffness or tension. `critter-test` guards this.
- What moves by itself (lips, bow hair, jet, bridge) is in `dsp/lively.h` and comes in
  with `w->woken`: 0 without the live panel, under thrift and as FM sync goes up. See
  `docs/lively.md`. `lively-test` guards it; `tools/bench/run.sh live` compares models
  while they are played.
- New state must be reset in `fresh()`, or it leaks into the next model.
- The pressure 23500 (`BG_NATURAL`) is natural playing. Loudness is measured there.
- Keep the block budget: 266,722 cycles.
- Update records are fingerprinted. Do not touch the first bytes or the layout in
  `tools/pack_sine0.py` without reading `docs/hardware-evidence.md`.
- The module's EEPROM holds its only calibration. Never write outside the last 256
  bytes (0x7F00 up), which the owner allowed for the last model, the space and a
  spare calibration. `settings_write` in `main.c` is the only writer and refuses the
  rest; keep it so. Layout in `ui/keep.h`.
- Do not commit vendor firmware. Binaries are ignored by git.
- Reference: BRAINIAC by Nuno Zimas (MIT), https://github.com/nzimas/brainiac.
  Pin map, converter scaling, OLED start-up and clock sequence come from there.
  Keep the credits.

## Build and check

```
make firmware-sine     quiet 440 Hz test build
make sine-page         one HTML file that installs it over USB
make guide-page        the same for this firmware
make firmware          this firmware, two update files in build/brains
make core test target-test wind-test string-test voice-test overlap-test \
     panel-test ui-test splash-test keep-test controls-test source-test knots-test critter-test sync-test cross-test sympathy-test gill-test fold-test space-test \
     force-test articulation-test gesture-test section-test lively-test run-test expressive-test \
     wind-target-test model-vector-test vector-test pack-test
sh sim/build.sh        build/sim/index.html
make manual            docs/manual.pdf, from the tables and screens in the code
sh tools/bench/run.sh overlap
sh tools/bench/run.sh live
sh tools/bench/run.sh load
```

Tools: gcc, python3 with numpy, gcc-arm-none-eabi, qemu-system-arm, and clang
with lld for the simulator. CI runs the tests, also with address and undefined
behaviour sanitizers. Run the sanitizer line from
`.github/workflows/dsp-tests.yml` before pushing DSP changes: it has caught
real overflows in the grids.

- `links[]` and `gestures[]` in `core/wind.c`: thirteen modulators that follow the note, and
  what a stroke does to each model; see `docs/articulation.md`, and `docs/gesture-response.md` and `docs/sections.md` for movement and for the seven models that play in a group.
- `bg_controls_gliss` says which models slide, step or do neither. The time is the fifth
  value behind MODEL and is stored with the space; zero, as older records have, is off.

## Measured

| What | Result |
|---|---|
| Image | 129 KB, 177 KB RAM |
| Heaviest pair of blocks with reverb | per block 229,360 emulated instructions of 266,722 cycles (Moth), 220,200 in Mycelium (233,440 before GUIDE-0.20; older figures counted the controls twice); one display frame at most 440,000, in the foreground |
| Load on the module, as the display shows it | Mycelium about 80 percent, 90 when pushed hard with reverb (emulation: 89 at worst); the reverb switched off above 90 then, above 96 now. Before the savings of GUIDE-0.20 the owner read 97 at times in Mycelium; not read again since |
| Model loudness at noon | means 69 to 73 dB |
| Loudness when forced | +1 dB halfway, about +2 dB at the end; Beetle +6 dB |
| Knob ends against noon | 5 dB spread, average within about 4 dB per end |
| Pitch at half knob travel | within 25 cents |
| Reverb T60 | 0.12 s to 28 s, then self-sustaining |
| Overlap at noon | nearest pair Stentor and Tadpoles, 7.3 (was 3.8) |
| Random settings closest to their own model | 70 percent |
| Knob ends that move alike | 124 of 720 pairs (63 before the knobs reached twice as far) |

What plays in every block runs from ITCM (`link_wind.ld` lists it by name, `start.S`
copies it), new in GUIDE-0.16. In emulation (`tools/bench/boot.py`) an audio interrupt misses the
instruction cache some 400 times right after drawing instead of 5,700 to 13,700 times, with the same
sound. The load on the module with it has not been read yet. ITCM is full: something new
in there means something else out.

Instructions are not cycles. If the load stays over 97 percent or a block comes
late, `lighten` in `main.c` puts one thing aside at a time: most of the picture, old
notes, the feedback points and the partner, the network, and last of all the reverb (the
display says REVERB OFF). Drawing runs behind the sound but pushes its code out of the
cache, so that every block takes longer; the emulation does not see that. The owner lost
the reverb of 0.14 to a busy picture. So from 88 percent on the picture leaves out
the small companion and visitors and draws fewer frames. Until GUIDE-0.20 it left out the
greys too, so the owner hardly saw them on the heavy models; they evict no more than lines do. They
come back when it has stayed under 94 for a while, or with the next model. In 0.13 the
reverb went second, after one peak, and came back only under 78, which a heavy model
never is: the owner heard it go too soon. Hold BANK to read the load.

## Status of the requests

| Request | State |
|---|---|
| Comb filter, phase distortion, distinct models | Done |
| Singing bowl, materials | Done |
| Up to five overlapping string notes | Done |
| Knobs per model, all inputs, plug detection, calibration | Done, untested on hardware |
| Biological display, models named after it | Done; brightness and speed on the real OLED unknown |
| Second phase oscillator, models further apart | Done |
| Knobs twice as far | Done; notes with a very short ring get up to 17 dB softer |
| Ten FDTD instruments | Done |
| Equal loudness, then ceiling, Eurorack level | Done; about 5 V peak is an estimate |
| Reverb with MODEL held | Done; settings are lost at power-off |
| Force on TRIG and LEVEL | Done; voltages assume 8 V full scale |
| Feedback with all-passes and delays, wider waveguides | Done |
| One coupled whole | Done |
| Overlap check after all this | Done. Wider knobs cost distinctness: 87 to 70 percent. The owner asked for wild, so this was accepted by the agent, not by the owner |

## Open

1. Hardware test. Order: prove that SynthTribe can restore the original firmware,
   then SINE, then this build with the mixer closed.
2. Read back: pitch at 0 V, real load, gate voltages, output level, button feel,
   any NO CAL, NO KNOBS or REVERB OFF notice.
   The module had stock 1.0.3. SINE works on it (30 December 2026). The owner then
   asked for a page for this firmware as well: `docs/usb/`, open on the owner's
   word; connecting only identifies, erasing is a second button. The public pages
   are built by the workflow on `main`, this firmware from a pinned commit of
   this branch with GCC 13.2 (Ubuntu 24.04), the compiler used for measuring.
3. The older installer page (`docs/index.html`) stays locked (`docs/installer/release.json`,
   `installApproved: false`) because the stock program hash is unknown. The test
   kit uses BRAINIAC's web installer with self-chosen files. That route is
   untested with our files.
4. The heaviest models leave almost no margin; the reverb may switch itself off.
   Tadpoles and Vocal Folds lose their
   identity most easily.
5. Model and reverb settings are stored since 0.12; not yet confirmed on the module.
6. Nobody has judged the sound by ear on speakers. The simulator is the quickest
   way: high on a key is soft, low on a key is too hard.

## Traps already met

- Since 0.41 the copy of `.sound` from which `start.S` fills ITCM lies at 0x24020000 (SPARE), and the
  reverb (`.axi`) goes right over it after that. So never read `__sound_load` after start-up, keep
  the ITCM copy before the clearing of `.bss`, and do not add a restart that skips the loader.
- The loader leaves interrupts on (it runs USB). `start.S` switches them all off
  before `cpsie i`; without that the first one lands in `fault`: silence. SINE
  never enables interrupts, so SINE working says nothing about this.
- One late block used to mute the module for good. Now things are put aside one by
  one, and only when nothing is left does a long run of late blocks stop the
  sound, with ERROR 5 on screen.
- The load bench never played skins above 300 Hz. At extreme settings Heart,
  Fishbone and Tortoise took 92 to 95 percent all the time and up to 102 in one
  block (emulated), because their grid ran at 24 kHz. It stops at 16 kHz now and a
  skin sounds up to 430 Hz; higher notes play an octave lower.
- The echo line of the gills is only cleared for who has an echo; clearing it for
  everyone cost every model a peak when the network starts.
- The film used to end when the reverb was switched off. A heavy saved model made the
  start busy, and the owner lost the film and its closing circle in 0.13. Only a
  button or a turned knob may end it.
- What was let go must die: the network gives nothing back to a string or skin
  after the gate, or a loop in tune keeps it ringing louder and louder.
- A partner on an exact multiple of the note makes a push of DC in the attack.
  Feather came out 17 percent softer in one ear at depth 14000; 7000 is right.
- Stopping the DMA stream raises its flag once more. Not cleared, it interrupts
  for ever and the display never gets to say why.
- `bg_hi_add` rounds down. In a grid that only integrates, take losses off with
  `x - bg_hi()`, or a constant push builds up and a plate never falls silent.
- A loop that sings by itself needs `stamina` on struck models.
- `bg_warp_set` must clear before it stores its goals, or the network never runs.
- A tension that follows a low skin within one swing pumps it up forever.
- Free bars rock as a whole and overflow; `solid.c` brakes on distance too.
- The organs once pulled every knob toward one common state. They now scale what
  the knobs do; only a fifth is added directly.
- `git push` through this proxy needed `git -c push.negotiate=true push`.
