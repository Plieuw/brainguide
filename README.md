# BrainGuide

Unofficial research and development project for the Behringer BRAINS / BRAINS Reloaded Eurorack module.

The first target is stock firmware **1.0.3**. BrainGuide is not yet a replacement firmware or a flasher. It applies the lessons from [TD3Mod](https://github.com/Plieuw/td3mod), with a focus on expressive modulation, shared DSP building blocks, predictable CPU/memory usage, and verified recovery.

## Research status

| Item | Status |
| --- | --- |
| Public BRAINS Reloaded QSPI image | Downloaded and fingerprinted |
| QSPI image packaging | Verified offline (Speck-64/128 CBC) |
| v1.0.2 versus v1.0.3 QSPI downloads | Byte-identical |
| Mutable Instruments DSP tables | 12 complete byte-for-byte matches |
| Sine lookup table | 1024 points per cycle; 1281 stored samples |
| Actual application firmware | Not located |
| MCU, RAM, flash and hardware revision | Not confirmed |
| BRAINS-specific update and recovery path | Not verified |
| Flashable BrainGuide build | Not available |

The downloaded QSPI image appears to contain synthesis resources rather than the complete executable application. This is a working hypothesis, not a fully mapped memory layout.

## Documentation

- [QSPI resource analysis and table map](docs/qspi-research.md)
- [Development roadmap and verification gates](docs/roadmap.md)

## Project principles

- Keep the stock hardware workflow and original functions wherever practical.
- Develop an independent DSP test environment before targeting the physical module.
- Use one shared event/control layer and memory-aware DSP primitives.
- Keep manufacturer firmware, extracted binaries and raw device dumps out of this repository.
- Do not flash unverified images or overwrite bootloader/calibration regions.

BrainGuide is independent of Behringer and Music Tribe. Trademark names identify the target hardware only. Repository license: GPLv3 (see [LICENSE](LICENSE)); preserve the notices and licenses of any separately incorporated open-source code.
