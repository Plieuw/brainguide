# BrainGuide development roadmap

## Hardware baseline

Behringer specifies a 96 kHz sample rate, 16-bit A/D and D/A conversion, 32-bit floating-point internal processing and two DC-coupled outputs. The published maximum output level is 6.2 V; its reference convention must be confirmed before changing gain staging.

The original Plaits uses a different, documented MCU and nominal 48 kHz DSP rate. Its source is a reference for reusable synthesis primitives and not a flashable BRAINS image. Identical resource tables do not establish an identical implementation.

## Workstreams

### A. Hardware and application research

- Confirm USB identity and stock firmware revision via read-only discovery.
- Find a legitimate application firmware image or documented development interface.
- Establish exact MCU/flash/RAM/QSPI, ADC/DAC, OLED, GPIO, clocks and calibration map.
- Determine update validation and recovery procedures for the exact revision.
- Map and document resource regions independently from code.

### B. Independent DSP prototype

Design portable, host-testable primitives, with explicit sample rate and no heap allocation in the audio path.

- Shared trigger/event state machine inspired by TD3Mod: accents, one-shot modulation, ratchets, pitch punches, external clocks.
- Complex oscillator, phase-related outputs, FM, sync, wavefold and rectification.
- Adaptive strings/resonators inspired by the Himalia work.
- Two-output modes where mathematically and electrically appropriate.
- Preserve the original timbre/morph/harmonics/frequency workflow and existing BANK/MODEL shortcuts.
- Separate UI/CV/control rate from audio rate. Timestamp triggers or process them at sub-block granularity.
- Shared workspace pool sized by the largest engine, not the sum of all engines; account for state transitions.
- Measure render cost, aliasing, gain, stability, timing and worst-case deadlines. At 96 kHz one sample period is about 10.42 microseconds; the actual CPU/clock and block size remain unknown.

### C. Future resource experiments

Offline compare original mathematical DSP curves with original BrainGuide alternatives. Keep array size/type constraints and explicitly measure spectra, monotonic frequency mapping, discontinuities and output bounds. Resource location alone does not demonstrate a safe update or new engine.

## Hardware gates

| Gate | Required evidence | Status |
| --- | --- | --- |
| 0 Target stock version | User-selected 1.0.3; USB/hardware revision check | Partial |
| 1 QSPI package | Hash and offline format verification | Long-form research confirmed |
| 2 Application image | Executable layout, version compatibility and interfaces | Open |
| 3 Board and memory | Exact hardware map and CPU/flash/RAM limits | Open |
| 4 Recovery | Proven way to recover stock and calibration for this revision | Open |
| 5 DSP prototype | Automated offline tests and real-time budget | Planned |
| 6 Firmware build | Linker bounds, validated update, hardware tests | Blocked |
| 7 Hardware beta | Verified pitch, CV, output and update/recovery tests | Not started |

**Go:** read-only investigation and offline DSP development.

**No-go:** writing to target hardware until the memory layout, image compatibility, updater constraints and recovery route are verified.

## Influences

- [TD3Mod](https://github.com/Plieuw/td3mod): version-bound patches, state machine, short gates, live/one-shot layer, emulator and CI, hard flash bounds.
- [Mutable Instruments Plaits](https://github.com/pichenettes/eurorack/tree/master/plaits): engine registry, reusable DSP components, shared buffer allocation, LPC, wavefold and modal models.
- [JT-4000 SDK](https://github.com/HelgeSverre/jt4000-sdk): host simulation and documented separation of hardware-specific SDK and firmware packaging. Its MCU, flash commands and recovery combination are not presumed to apply to BRAINS.
