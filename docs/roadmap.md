# BrainGuide development roadmap

## Hardware baseline

Behringer specifies a 96 kHz sample rate, 16-bit A/D and D/A conversion,
32-bit floating-point internal processing and two DC-coupled outputs. The
published maximum output level is 6.2 V; its reference convention must be
confirmed before changing gain staging.

The original Plaits uses a different, documented MCU and nominal 48 kHz DSP
rate. Its source is a reference for reusable synthesis primitives and not a
flashable BRAINS image. Identical resource tables do not establish an
identical implementation.

## Baseline milestone: SINE-0

The active build now targets the smallest possible sine-only C99 application
core. The earlier waveguide implementation is retained as opt-in research,
not linked. Complete the hardware evidence, target build and fixed-tone
bring-up in [the SINE-0 contract](target-bringup.md) before introducing models,
CV mapping, or UI.

Public BRAINIAC / brain_surgery evidence now supplies a candidate STM32H750
RAM application and audio layout. See [hardware-evidence.md](hardware-evidence.md).
SINE-0.1 target preview routes a shared 440 Hz nominal sine to a dry output
and a first-order phase-only all-pass output. The same standalone all-pass
primitive can later be evaluated for waveguide dispersion; no waveguide is
linked into this preview.

## Prior milestone: WIND-0.2

Ten shared driven wind models are integrated into the streaming DMA preview.
See [model design, controls and measurements](wind-models.md). Initial firmware
selects models via buttons at fixed default notes; calibrated playing controls
and real device validation are future milestones, gated on stock recovery.

## Active milestone: GUIDE-0.3

Twenty models share two delay lines; the string bank adds plucked and bowed
exciters, body radiation, bridge contact and coupled courses. See
[string models and host measurements](string-models.md). The panel simulation
selects both banks and retriggers with both buttons. Recovery gate unchanged.

## Workstreams

### A. Hardware and application research

- Confirm USB identity and stock firmware revision via read-only discovery.
- Find a legitimate application firmware image or documented development interface.
- Establish exact MCU/flash/RAM/QSPI, ADC/DAC, OLED, GPIO, clocks and calibration map.
- Determine update validation and recovery procedures for the exact revision.
- Map and document resource regions independently from code.

### B. Independent waveguide instrument (deferred until SINE-0)

See [architecture and control proposal](waveguide-design.md).

1. Implement a portable round-trip resonator with fractional delay, loss and
   signed reflections, and two output taps. **Initial prototype complete.**
2. Characterize tuning, dispersion, spectral loss, energy and worst-case
   control transitions; add measured test fixtures.
3. Build a physically meaningful travelling-wave junction for a gate-held bow
   and reed. Use a shared propagation primitive, not a duplicated oscillator bank.
4. Implement material and geometry morphs: string, bore, dispersive modes and
   sympathetic coupling. Research membranes separately.
5. Connect a normalized control/event interface for triggers, legato, pitch CV,
   timbre, excitation strength and optional external audio; evaluate valid
   combinations at the correct rates.
6. Measure CPU and memory. Account for transition state and the largest
   simultaneous set of delay lines. At 96 kHz a sample takes about 10.42
   microseconds; actual CPU clock and block size remain unknown.
7. Only then add a hardware-specific adapter, UI and installer.

### C. Future resource experiments

Offline compare original mathematical DSP curves with original BrainGuide
alternatives. Preserve array size/type constraints and measure spectra,
monotonic frequency mapping, discontinuities and output bounds. Resource
location alone does not demonstrate a safe update or new engine.

## Hardware gates

| Gate | Required evidence | Status |
| --- | --- | --- |
| 0 Target stock version | User-selected 1.0.3; USB/hardware revision check | Partial |
| 1 QSPI package | Hash and offline format verification | Long-form research confirmed |
| 2 Application image | Executable layout, version compatibility and interfaces | Community layout and update format; stock application missing |
| 3 Board and memory | Exact hardware map and CPU/flash/RAM limits | Candidate STM32H750 and wiring documented; user's board unverified |
| 4 Recovery | Proven way to recover stock and calibration for this revision | Open |
| 5 DSP prototype | Automated offline tests and real-time budget | SINE-0 host tests pass; target budget unknown |
| 6 Firmware build | Linker bounds, validated update, hardware tests | Offline target preview in CI; hardware blocked |
| 7 Hardware beta | Verified pitch, CV, output and update/recovery tests | Not started |

**Go:** read-only investigation and offline DSP development.

**No-go:** writing to target hardware until the memory layout, image
compatibility, updater constraints and recovery route are verified.

## Influences

- [Himalia](https://github.com/Plieuw/himalias): expressive excitation,
  natural decay, continuous control and playable physical modelling.
- [TD3Mod](https://github.com/Plieuw/td3mod): version-bound changes,
  event state, shared implementations, tests and hard firmware bounds.
- [Mutable Instruments Plaits](https://github.com/pichenettes/eurorack/tree/master/plaits):
  engine registry, reusable DSP components, shared buffer allocation and modes.
- [JT-4000 SDK](https://github.com/HelgeSverre/jt4000-sdk): host simulation and
  separation of hardware-specific SDK and firmware packaging. Its MCU, flash
  commands and recovery combination are not presumed to apply to BRAINS.
