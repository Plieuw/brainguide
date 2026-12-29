# BrainGuide

**Behringer BRAINS as a digital-waveguide physical-modelling instrument.**

Current milestone: **SINE-0 — minimal firmware core**, targeting BRAINS Reloaded
stock firmware 1.0.3. The active engine is deliberately a single sine oscillator.
The earlier waveguide experiments are preserved, but are not linked into the
active core. No replacement firmware or flashable update is available yet.

## SINE-0

- C99, independent of MCU/toolchain, hardware, operating system and vendor DSP.
- One 32-bit phase accumulator, pitch supplied in millihertz at control rate.
- 65-entry Q15 quarter-wave table (130 bytes), with linear interpolation.
- Default 96 kHz, configurable to the verified actual audio rate.
- Default 440 Hz, identical OUT 1/OUT 2 at half normalized full scale.
- No FX, envelopes, model selection, waveguide or display driver.
- 12 bytes of oscillator state; no heap or floating-point math in audio callback.
- Explicit hardware integration boundary: [target bring-up contract](docs/target-bringup.md).

```sh
make                 # build/libbrainguide-core.a (host static library)
make test            # sine tests at 48 and 96 kHz
make research-test   # independent earlier waveguide experiment
make firmware        # intentionally fails until the real target is verified
```

The archive is a development library for the compiler that builds it,
**not a BRAINS firmware image**.

## Research and next steps

- [SINE-0 implementation](core/sine.c) and [C interface](core/sine.h)
- [Target bring-up contract](docs/target-bringup.md)
- [Hardware and application research](docs/qspi-research.md)
- [Development roadmap](docs/roadmap.md)
- [Preserved waveguide design and research](docs/waveguide-design.md)

| Item | Status |
| --- | --- |
| Minimal sine engine | Host-tested at 48 and 96 kHz |
| Portable core library | Builds; target object not yet compiled |
| QSPI resource image 1.0.3 | Downloaded, fingerprinted and analyzed |
| Original executable firmware | Not located |
| MCU, RAM, flash and hardware revision | Not confirmed |
| BRAINS-specific update and recovery path | Not verified |
| Flashable BrainGuide build | Blocked |

The downloaded QSPI package appears to contain synthesis resources rather than
the complete executable. Do not treat it as an application update target.

BrainGuide builds on expressive modelling in
[Himalia](https://github.com/Plieuw/himalias) and the versioned firmware workflow
of [TD3Mod](https://github.com/Plieuw/td3mod). It is independent of Behringer and
Music Tribe. Trademark names identify target hardware only. Repository license:
GPLv3 (see [LICENSE](LICENSE)). Manufacturer firmware and extracted binaries
are excluded.
