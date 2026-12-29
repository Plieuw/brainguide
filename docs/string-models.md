# GUIDE-0.3 — string bank

Ten new original reduced models follow the ten WIND-0.2 models. Shared
48 kHz Q15 delay lines; no samples, heap, per-model delay allocation or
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
| 19 | Glass Bow | 329.63 | Experimental bowed string, buzzing bridge, higher fifth |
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
| Guitar | 3028 | 1 | 11083 | 0.9999 |
| Violin | 5022 | 5233 | 11535 | 0.9992 |
| Cello | 4487 | 5285 | 10769 | 1.0000 |
| Contrabass | 3523 | 4645 | 8829 | 0.9969 |
| Sitar | 1284 | 0 | 6948 | 1.0000 |
| Mandolin | 1772 | 0 | 9698 | 1.0000 |
| Viola | 4789 | 5185 | 10698 | 0.9995 |
| Hollywood Boombass | 2396 | 287 | 5621 | 1.0000 |
| Glass Bow | 4990 | 5367 | 13411 | 0.9998 |
| Gravity Harp | 1669 | 17 | 7240 | 1.0000 |

Plucks naturally have a lower time-averaged RMS than sustained bows. Tests
check fundamental energy, sub and fifth components, release/retrigger, phase
gain, bounds, pitch/control range and 20 model selections in register
simulation. Shared model state is 8316 bytes on the host. No physical panel,
analog level, subjective realism or real-time deadline has been verified.
