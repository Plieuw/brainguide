# GUIDE-0.3 — string bank

Names below are the instruments the models take their physics from. On the
module each has the name of what the display draws; [front panel](front-panel.md)
lists both.

Ten new original reduced models follow the ten WIND-0.2 models. Shared
Q15 delay lines (48 kHz then, 96 kHz since GUIDE-0.7); no samples, heap, per-model delay allocation or
separate stereo oscillators. OUT 1 is the radiated sound; OUT 2 is the same
sound passed through the frequency-dependent first-order all-pass (440 Hz
corner). This is phase stereo, not a measured binaural HRTF.

| # | Model | Default Hz | Excitation and resonator |
|---|---|---:|---|
| 11 | Guitar | 196.00 | Pluck, body shaping and slowly decaying string |
| 12 | Violin | 440.00 | Bow friction, bright body |
| 13 | Cello | 130.81 | Bow friction, deeper body |
| 14 | Contrabass | 82.41 | Bow friction, low body response |
| 15 | Sitar | 220.00 | Pluck, asymmetric bridge, coupled higher fifth |
| 16 | Mandolin | 392.00 | Two nearly unison plucked courses (~6 cents) |
| 17 | Viola | 261.63 | Bow friction, warmer midrange |
| 18 | Hollywood Boombass | 55.00 | Original cinematic pluck, octave-lower coupled string |
| 19 | Singing Bowl | 196.00 | Struck bowl, inharmonic beating modes ([details](acoustic-voices.md)); replaced Glass Bow |
| 20 | Gravity Harp | 146.83 | Experimental pluck, coupled lower fifth and body |

Plucks use a finite displacement/noise burst with no ongoing oscillator drive.
The bow uses a relative-velocity stick/slip approximation plus a phase seed for
predictable pitch. The return is positive for strings, with fractional delay and
pitch-compensated loss. Pickup/body shaping and bridge contact differentiate
models. Coupling reuses the second delay line. No calibrated acoustic
instrument or measured body impulse response is claimed.

## Controls

Left/right cycle 20 choices; the same ten indicator positions use their other
color bit in bank 2. Simultaneous buttons retrigger an attack; staggered release
does not change model. Candidate physical GPIO mapping and all colors require
device confirmation. Pitch and gate interfaces exist in C only. All preview
notes use fixed defaults; CV and knobs are not wired.

## Host results

At 48 kHz with pressure 23500, color 16384, gate held, first/last 0.5-second
direct RMS (Q15 units), peak and all-pass RMS ratio:

| Model | First RMS | Last RMS | Peak | OUT 2/OUT 1 |
|---|---:|---:|---:|---:|
| Guitar | 3697 | 254 | 10142 | 0.9997 |
| Violin | 3717 | 3878 | 10665 | 1.0000 |
| Cello | 4091 | 4711 | 12319 | 0.9997 |
| Contrabass | 3604 | 4732 | 10589 | 0.9959 |
| Sitar | 1832 | 0 | 12503 | 1.0000 |
| Mandolin | 1636 | 0 | 12413 | 1.0000 |
| Viola | 4426 | 4762 | 11237 | 0.9998 |
| Hollywood Boombass | 3003 | 65 | 8500 | 1.0000 |
| Singing Bowl | 2939 | 717 | 10414 | 1.0000 |
| Gravity Harp | 3006 | 15 | 11500 | 1.0000 |

Plucks naturally have a lower time-averaged RMS than sustained bows. Tests
check fundamental energy, sub and fifth components, release/retrigger, phase
gain, bounds, pitch/control range and 20 model selections in register
simulation. Shared model state is about 70 KB on the host, for all models together. No physical panel,
analog level, subjective realism or real-time deadline has been verified.
