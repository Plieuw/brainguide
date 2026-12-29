# BrainGuide

**Behringer BRAINS as a digital-waveguide physical-modelling instrument.**

Current milestone: **SINE-0.1 — all-pass phase-stereo preview**, targeting the
community-documented STM32H750 BRAINS Reloaded hardware (stock 1.0.3). The active engine is deliberately a single sine oscillator routed directly and through a first-order all-pass filter.
The earlier waveguide experiments are preserved, but are not linked into the
active core. An offline ARM update-record build is now defined; it is not device-tested
and must not be installed until stock recovery is confirmed.

## Browser installer

[Open BrainGuide installation](https://plieuw.github.io/brainguide/). The GitHub Pages
workflow builds SINE-0.1 and fingerprints both update records. The installer remains
locked until the stock 1.0.3 recovery pair and board compatibility are verified.
Official recovery is linked to SynthTribe; original files are never uploaded or
redistributed. See [installer policy and protocol notes](docs/installer/README.md).

## SINE-0.1 all-pass stereo

- C99, independent of MCU/toolchain, hardware, operating system and vendor DSP.
- One 32-bit phase accumulator, pitch supplied in millihertz at control rate.
- 65-entry Q15 quarter-wave table (130 bytes), with linear interpolation.
- Default 96 kHz, configurable to the verified actual audio rate.
- Same 440 Hz nominal pitch on both outputs; OUT 1 direct, OUT 2 all-pass.
- 440 Hz default phase corner (~90° relative lag); other pitches naturally receive other phase shifts, with unity steady-state magnitude.
- One 25 ms circular DMA loop (2400 frames, 19,200 B). No runtime DSP/IRQ.
- No FX, envelopes, model selection, waveguide or display driver.
- 24 bytes of oscillator + all-pass state; no heap or floating-point math in audio callback.
- Explicit hardware integration boundary: [target bring-up contract](docs/target-bringup.md).

```sh
make                 # build/libbrainguide-core.a (host static library)
make test            # sine tests at 48 and 96 kHz
make research-test   # independent earlier waveguide experiment
make target-test     # host register simulation of BRAINS adapter
make pack-test       # offline record format tests
make firmware        # ARM cross-build of experimental update-record pair
```

The default archive is a host development library, not an update.
The separate ARM build produces two experimental records; see
[target evidence and recovery blocker](docs/hardware-evidence.md).

## Research and next steps

- [SINE-0 implementation](core/sine.c), [C interface](core/sine.h), and [standalone fixed-point all-pass](core/allpass.c) for later waveguide experiments.
- [Target bring-up contract](docs/target-bringup.md)
- [Hardware evidence and SINE-0 preview](docs/hardware-evidence.md)
- [Hardware and application research](docs/qspi-research.md)
- [Development roadmap](docs/roadmap.md)
- [Preserved waveguide design and research](docs/waveguide-design.md)

| Item | Status |
| --- | --- |
| Minimal sine engine | Host-tested at 48 and 96 kHz |
| Portable core library | Host tests pass |
| STM32H750 target adapter | Host register-model tests and ARM cross-build pass |
| QSPI resource image 1.0.3 | Downloaded, fingerprinted and analyzed |
| Original executable firmware | Not located |
| MCU, RAM, flash | Community documentation identifies STM32H750VBTx; user's board not verified |
| BRAINS-specific update | Original loader record format documented |
| Stock 1.0.3 recovery | Missing BR_INTFLASH_CRY_V103.bin |
| BrainGuide device test | Blocked until recovery confirmed |

The downloaded QSPI package appears to contain synthesis resources rather than
the complete executable. Do not treat it as an application update target.

BrainGuide builds on expressive modelling in
[Himalia](https://github.com/Plieuw/himalias) and the versioned firmware workflow
of [TD3Mod](https://github.com/Plieuw/td3mod). It is independent of Behringer and
Music Tribe. Trademark names identify target hardware only. Repository license:
GPLv3 (see [LICENSE](LICENSE)). Manufacturer firmware and extracted binaries
are excluded.
