# SINE-0: target bring-up contract

## Current target update

See [hardware-evidence.md](hardware-evidence.md): public BRAINIAC and
brain_surgery work establishes an STM32H750 candidate and operational audio
register sequence. The adapter now renders a static DMA loop. The limits below
remain the bring-up requirements, not a claim that the user's board is verified.

## Minimal active application

The first on-device application, when the target is proven, should do only this:

1. Start the MCU and preserve the original bootloader and calibration storage.
2. Initialize the verified clocks and audio peripheral/codec; keep outputs muted
   until their timing and numerical format are configured.
3. Initialize the sine core; the fixed circular DMA preview uses nominal 96 kHz
   to give integer-length cycles, with actual pitch derived from the audio clock.
4. Deliver a shared 440 Hz nominal sine directly to OUT 1 and through a
   first-order all-pass to OUT 2; 90° phase lag at the nominal 440 Hz corner.
5. Keep an authorized recovery/update path available.

The first version deliberately has no waveguide, model registry, envelopes,
effects, screens, LED animation, or parameter mapping. The core accepts a
shared frequency and a separate all-pass corner; the hardware test stays at
fixed nominal 440 Hz for both outputs.
FREQ and calibrated V/OCT, LEVEL, other CVs and OLED are separate milestones
after fixed-tone output and recovery are verified.

## Stable audio interface

The portable C99 core includes a state structure (24 bytes), init,
shared pitch, independent all-pass corner, sample tick and block rendering:

```c
bg_state core;
bg_init(&core, 96000u); // nominal static-loop rate
bg_set_frequency_millihz(&core, 440000u);
bg_set_phase_corner_millihz(&core, 440000u);
// From the audio task, with frames owned by that task:
bg_render(&core, frames, count);
```

The adapter must convert signed Q15 values to the verified DAC/codec format.
The first-sine peak is 16383/32767 in normalized units. This is **not** a
claim about voltage or module headroom; scaling and analog polarity must be
measured. There is no CV ADC conversion, clock initialization, DMA,
interrupt vector, bootloader, linker script, USB device stack or flash routine
in this core. Pitch and phase-corner updates are made by the owner of the audio state at a block
boundary. A future adapter must marshal asynchronous controls appropriately.

## Measured host implementation

GCC on x86-64, `-Os -ffreestanding -fno-builtin`:

| Measurement | Result |
| --- | --- |
| State | 24 B (including 12 B all-pass) |
| Quarter sine table | 130 B |
| Object reported text (includes read-only sections / metadata) | 1215 B combined (750 B sine + 465 B all-pass) |
| Object writable data / BSS | 0 / 0 B |
| External runtime dependencies (host core library) | None; sine calls the bundled all-pass object |
| Maximum sine error over 65,536 test phases | 0.00009528 normalized |
| Audio sample peak | ±16383 Q15 |
| Pitch | 55, 110, 440, 880, 5000 and 20000 Hz; 48 and 96 kHz |
| Output | Same pitch, all-pass frequency-dependent relative phase; unity steady-state gain |

These are host measurements, not firmware size or target-cycle measurements.
In particular, the control-rate 64-bit division may require a compiler
runtime helper on a 32-bit MCU. The sample path uses fixed-point arithmetic and only power-of-two scaling.
The all-pass is reusable as a standalone state in core/allpass.h. Its corner
can be set at control rate; valid range 10 Hz to sample rate / 8. Pitch changes
do not retune the all-pass; the frequency-dependent phase is intentional.
No fixed delay (Haas) or oscillator detune is used. It is phase stereo, not a
complete head-related binaural spatial simulation.

## Hardware evidence / blockers

The manufacturer confirms 96 kHz processing, 16-bit A/D and D/A,
32-bit floating-point internal processing, two DC-coupled outputs and
USB firmware updating. These facts do not identify the MCU or codec pinout.

Public SynthHUB device profiles record USB VID:PID 1397:123C and 1397:12B3
for BRAINS and BRAINS_RLD, respectively. The BRAINS_RLD profile identifies
update type 3, but SynthHUB's firmware status implementation explicitly
does not flash. Neither the profile nor the public QSPI resource image
establishes an application-image format or recovery procedure.

| Required evidence | Why it matters | Status |
| --- | --- | --- |
| Exact MCU and board revision | Toolchain, clock, peripherals | STM32H750VBTx documented by community; user's revision unverified |
| Application executable and memory layout | Entry point, interrupt vectors, linker ranges | RAM layout documented; stock executable missing |
| Audio peripheral (DAC or codec, data format, clocks, pins) | Safe, correctly scaled audio | SPI3 and DMA mapping reported proven by BRAINIAC; analog scaling not measured |
| ADC/pot/CV path and calibration storage | Future controls and calibrated pitch | Public wiring; calibration untouched |
| Stock updater/application-format validation | Correct update package, not resource image | Community record format; offline pack tests |
| Version-matched recovery | Recover stock application and settings | Unknown |

Read-only next evidence: USB identity and stock version visible while
connected normally; legitimate stock application-update package or vendor
documentation if available. A Chromebook/Linux USB listing may help distinguish
the profile (with the device exposed to Linux), but it does not identify
the MCU. No probing or writing commands are implemented, and no teardown
is required for this step.

## Build gates

1. **SINE-0 host**: build portable archive, run numeric and sanitizer tests.
2. **Target compile**: after MCU and toolchain are confirmed, compile the
   portable core for that exact architecture.
3. **Target link**: verified startup, hardware adapter and memory layout;
   explicitly validate all sections and reserved ranges.
4. **Update package**: verified stock-compatible application format and recovery.
5. **Device validation**: shared 440 Hz nominal, phase relation, sample timing, output scaling,
   calibration preservation and recovery. Hardware tests only after gates 2–4.
6. **Panel controls**: FREQ/V/OCT first, then LEVEL, other CVs and display.
7. **Waveguide research**: introduce one model at a time after the sine base
   works on target.

The separate `make firmware` target creates **experimental, not device-tested**
application and empty-data records with an Arm GNU toolchain. It performs no
installation. Preserve the existing waveguide code as research; do not include
it in SINE-0. The device-validation gate remains blocked pending stock recovery.

## Sources

- [BRAINS official specifications](https://behringer.com/en/products/0720-ABP)
- [SynthHUB BRAINS_RLD device profile](https://github.com/utajum/SynthHUB/blob/master/app/src/data/devices/brains-rld.json)
- [SynthHUB firmware status implementation](https://github.com/utajum/SynthHUB/blob/master/app/src/lib/firmware.ts)
- [Local QSPI research notes](qspi-research.md)
