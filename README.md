# BrainGuide

**Behringer BRAINS as a digital-waveguide physical-modelling instrument.**

BrainGuide explores one shared waveguide architecture that can become a family
of playable acoustic and electroacoustic resonators, rather than a collection
of unrelated oscillator effects. It builds on the expressive modelling work in
[Himalia](https://github.com/Plieuw/himalias) and the versioned, memory-conscious
firmware workflow of [TD3Mod](https://github.com/Plieuw/td3mod).

The first hardware target is BRAINS Reloaded stock firmware **1.0.3**.
The current software is a standalone DSP research prototype, **not** replacement
firmware or a flasher.

## First implementation

- [Portable waveguide core](dsp/waveguide.hpp): fractional-delay round-trip
  propagation, string-like and closed/open-tube-like boundary polarity,
  pluck/strike exciters, external audio excitation, loss control and two taps.
- [Instrument architecture and proposed BRAINS controls](docs/waveguide-design.md).
- [Hardware research and development roadmap](docs/roadmap.md).
- [QSPI resource analysis](docs/qspi-research.md).

Test locally with a C++17 compiler:

```sh
make test
```

The test suite checks pitch at 48/96 kHz, nominal decay, separate pickup
signals, excitation, reset and stability under control changes. No firmware
or hardware drivers are needed.

## Research status

| Item | Status |
| --- | --- |
| Public BRAINS Reloaded QSPI image | Downloaded and fingerprinted |
| QSPI image packaging | Verified offline (Speck-64/128 CBC) |
| v1.0.2 versus v1.0.3 QSPI downloads | Byte-identical |
| Mutable Instruments DSP tables | 12 complete byte-for-byte matches |
| Sine lookup table | 1024 points per cycle; 1281 stored samples |
| Standalone waveguide DSP | Initial implementation; host tests passing |
| Actual application firmware | Not located |
| MCU, RAM, flash and hardware revision | Not confirmed |
| BRAINS-specific update and recovery path | Not verified |
| Flashable BrainGuide build | Not available |

The downloaded QSPI image appears to contain synthesis resources rather than the
complete executable application. This is a working hypothesis, not a fully mapped
memory layout.

## Principles

- Model travelling waves, excitation, reflection and energy loss first.
- Make the existing controls musically coherent across models.
- Share DSP state where possible; bound memory and audio-rate cost.
- Keep manufacturer firmware, extracted binaries and raw device dumps out of
  this repository.
- Do not flash unverified images or overwrite bootloader/calibration regions.

BrainGuide is independent of Behringer and Music Tribe. Trademark names identify
the target hardware only. Repository license: GPLv3 (see [LICENSE](LICENSE));
preserve the notices and licenses of separately incorporated open-source code.
