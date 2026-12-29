# BrainGuide: the waveguide as instrument

## Design direction

The model is not a sample player or an oscillator bank with a resonator effect.
The sound is a travelling wave repeatedly interacting with a boundary, a
loss filter, an exciter and an output observation point.

A reduced round-trip string/pipe loop is the starting point. Several future
instruments may share this kernel, while different boundary, junction and
excitation algorithms give them their own behaviour. Do not equate every
resonator with a waveguide: a true membrane or plate may require a 2D
waveguide mesh or a separate modal approximation.

```text
 Trigger / CV / external audio
             |
       excitation model
             |
             v
        [ injection ] <---- [ reflection + loss ] <----+
             |                                          |
             +------------ travelling delay ------------+
                            |              |
                          tap A          tap B
                            |              |
                           OUT 1          OUT 2
```

## Model roadmap

| Family | Propagation | Excitation and boundaries | Stage |
| --- | --- | --- | --- |
| Strings | Reduced round-trip waveguide | Pluck, strike, external; restoring polarity | Prototype |
| Closed/open tubes | Reduced antiperiodic round-trip loop | Impulse/external; opposite reflection polarity | Prototype |
| Bowed strings | Explicit bidirectional string and bow junction | Friction, pressure, velocity, legato | Next |
| Wind and brass | Bore sections with junctions and radiation losses | Reed, jet, lip feedback | Planned |
| Bars / metallic objects | Dispersive guide or modal approximation | Mallet, strike position, frequency-dependent loss | Research |
| Coupled resonators | Multiple guides sharing a junction | Sympathetic resonance, body coupling | Research |

The current pipe is only a linear antiperiodic resonator: it does not yet
simulate breath, reed oscillation, bore geometry, or radiation. The string
is likewise a reduced loop, not a full two-direction bowed-string model.

## Proposed panel mapping

Use the existing BRAINS panel, not a new menu system. Mapping requires
confirmation of the hardware input paths, normalled connections, and firmware
semantics; the proposal is not implemented in the prototype.

| Existing control | Proposed waveguide role |
| --- | --- |
| Frequency / V/OCT | Fundamental pitch or propagation length |
| Harmonics | Structure: boundary type, stiffness, coupling or bore geometry within the selected family |
| Timbre / TIMBRE CV | Excitation character: hardness, bow pressure, breath, reed or noise |
| Morph / MORPH CV | Damping, resonant decay and body interaction |
| TRIG | Attack/strike, or onset of a sustained excitation |
| LEVEL | Excitation energy/dynamic response, not simply output volume |
| FM | Pitch/length modulation, with controlled transitions |
| OUT 1 | Primary vibration / wave observed at reference tap |
| OUT 2 | A second view of that wave, e.g. displacement versus bridge/body proxy |
| MODEL / BANK | Select material/model family |
| OLED | Waveform and model feedback, subject to the available display interface |

This mapping is provisional. A DC-coupled CV jack is *not* automatically an
audio input: bandwidth, scaling and the actual ADC path must be measured before
assigning external audio excitation on the device.

## First DSP implementation

- One circular line per instance; interpolation is linear with non-negative
  weights. One-zero loss filter also uses non-negative weights; signed
  feedback magnitude is strictly below one (fixed-control loop).
- String: nominal pitch = sample rate / round-trip delay.
- Antiperiodic tube: nominal pitch = sample rate / twice round-trip delay.
- Low-frequency fractional phase compensation for the two-tap loss filter.
  At higher frequencies the exact phase can depart from this approximation.
- Round-trip feedback gain derives from nominal low-frequency T60 in seconds.
  Actual upper-partial decay also depends on loss and interpolation.
- Smoothed parameter changes; the delay is intentionally pitch-modulated
  during glides. Boundary family switches clear the state between notes.
- Two different readout paths are provided. They are proxies, not calibrated
  physical pickups or stereo output processing.
- External input is an AC-coupled normalized sample injection in the host
  prototype, **not** a hardware CV or voltage interface.
- The feedback loop is not hard-clipped. Continuous resonant excitation can
  raise output amplitude significantly. A separately validated, musical
  gain/energy calibration stage is needed before hardware use.

## Resource budget

The reference instance contains 4096 floats (16 KiB) and about 104 bytes of
other state on the tested x86-64 ABI. At 96 kHz its nominal minimum pitch is
about 23.45 Hz (string) or 11.73 Hz (tube). Actual target RAM and CPU budget
are unknown. Capacity is a compile-time power of two.

The audio callback uses bounded work, no allocation, no buffer clears and
no exponential or trigonometric calculation. Coefficients are set at control
rate. The current prototype does not contain a host benchmark representative
of the target processor, and the hardware's peak load is unknown.

## Acceptance tests and next stage

- Numerical pitch: string and tube at 55, 110, 440 and 880 Hz, both 48 and
  96 kHz. Narrow-band measurement grid: 0.1% frequency spacing; acceptance
  tolerance 8 cents. This is not a comprehensive tuning or aliasing test.
- Nominal decay: -60 dB after 0.5 s at 240 Hz and full brightness, using an
  integer round trip at 48 kHz.
- Separate tap output, both exciter modes, silence after reset, and finite
  output during a one-second parameter/trigger stress run.
- Next: characterize fractional-delay loss over the full pitch range, add
  excitation-position and pickup geometry, compare two-direction string
  junctions, implement gate-held bow and reed mechanisms, and verify energy
  during rapid CV and audio-rate FM.
- Hardware adapter remains blocked until application layout, recovery,
  sample rate, ADC/DAC scaling, and processing budget are verified.

## Technical references

- [Behringer BRAINS Quick Start Guide, controls and panel](https://cdn-media.empowertribe.com/278b4e3cd5b94c6aab7156879d84c838/QSG_BE_0720-ABP_BRAINS_WW.pdf#page=8)
- [Karplus–Strong explanation, Stanford](https://theory.stanford.edu/~blynn/sound/karplusstrong.html)
- [Commuted synthesis and bidirectional waveguides, CMU](https://www.cs.cmu.edu/~15322/book/ch12/02.html)

The prototype is original implementation code, not copied from either text.
