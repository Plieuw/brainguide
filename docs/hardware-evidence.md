# BRAINS target evidence — 2026-12-29

## Breakthrough: public community implementations

The earlier QSPI-only analysis did not identify executable code or hardware.
Three independently accessible community projects now give a strong path:

- [BRAINIAC](https://github.com/nzimas/brainiac/tree/09b0ea7004bf3344ddaf422cd2f41ba635fb05b1)
  (MIT), released 2026-12-29. It reports successful audio tone tests on a
  physical module and documents stock 1.0.3 wiring.
- [brain_surgery](https://github.com/rj1804/brain_surgery), identifies its
  target as **STM32H750VBTx** in the Makefile, and describes external QSPI
  storage and a RAM-resident application. We do not use its replacement loader.
- [brainsoup](https://github.com/rj1804/brainsoup), a Linux updater for stock
  firmware 1.0.2. Its source extracts two records from one old official Windows
  SynthTribe executable. The two-record layout matches BRAINIAC's current
  updater.

These reports are consistent with one another, but we have not read the chip
marking or exercised the loader on the user's particular module.

## Candidate target

| Area | Community evidence |
| --- | --- |
| MCU | STM32H750VBTx Cortex-M7; 128 KiB internal flash, 1 MiB total SRAM in this MCU family |
| Original bootloader | Internal MCU flash; leave unchanged |
| External QSPI | 2 MiB according to brain_surgery |
| Application | Loaded from the storage program region into AXI RAM at 0x24000000 |
| Program record | 0x40040 bytes (262208), includes 16-byte decoded header and 64-byte tail |
| Resource record | 932632 bytes; mapped update address 0x90040000 |
| Header | Program size, additive checksum, magic and reserved word |
| Application limit | Less than approximately 256 KiB; loader also imposes minimum declared length |
| Audio clock | 8 MHz crystal; stock-like PLL2 /7 /256 produces 95982.143 Hz |
| Audio output | SPI3/I2S master transmit, stereo, 32-bit slots, 16-bit samples |
| Audio pins | PC7 MCLK, PC10 BCLK, PC12 data, PA15 LRCLK, AF6 |
| DMA | DMA2 stream 1, request 62 |
| Analog output enable | PE11, active low |
| Calibration | Separate I2C1 EEPROM; no writes in SINE-0 |

The MCU family parameters are independently documented in the
[STMicroelectronics product page](https://www.st.com/en/microcontrollers-microprocessors/stm32h750-value-line.html).
The per-device mapping is community evidence, not an official service manual.

## SINE-0.1 all-pass preview

The target adapter intentionally uses a static circular DMA buffer rather than
interrupt-driven streaming for initial fixed-tone bring-up. It is generated once
by the 24-byte sine + all-pass core. 2400 frames x 2 channels x 32 bits = 19200
bytes. A 25 ms warm-up runs before rendering the shared 25 ms DMA loop, containing
exactly 11 cycles on both channels. The documented PLL2 rate yields approximately
439.918 Hz on each output. OUT 1 is dry, OUT 2 is first-order all-pass with
approximately -90° relative phase at nominal 440 Hz. No runtime synthesis or
interrupt streaming; voltage and physical channel order remain unmeasured.

- Target startup, bounded linker script and I2S/DMA setup, no UI, ADC, EEPROM,
  USB or flash writes in the running application.
- Signed samples repeated in both 16-bit halves, as the upstream tone test
  proved on hardware. Conservative peak = 3000/32767 (-20.8 dBFS).
- Outputs held muted until generated audio is ready; modelled crystal
  failure leaves mute asserted.
- Host register test verifies clock order, DMA count/destination, 16-bit slot
  duplication, same pitch (11/11 cycles), quadrature, unity gain, equal peaks,
  seamless wrap on both channels and forbidden-write exclusions.
- Offline packer validates raw vectors, program checksum/header/padding,
  generates an empty resource record and decrypts both to verify them.
- Historical mono SINE-0 reference: [GitHub Actions build 52535543372](https://github.com/Plieuw/brainguide/actions/runs/52535543372) passed the host tests and GNU Arm 14.2.1 cross-build.
    Original mono ELF sections: text 2824 B, data 0 B, BSS 19200 B. Raw RAM application
  2824 B; packaged program 262208 B, empty data 932632 B. These are build
  results, not a physical module test.
- [Historical mono artifact pair and diagnostics](https://github.com/Plieuw/brainguide/actions/runs/52535543372/artifacts/18150313895)
  (do not install until recovery is confirmed).
- Current SINE-0.1 build and firmware fingerprints: [GitHub Actions](https://github.com/Plieuw/brainguide/actions)
  and [installer](https://plieuw.github.io/brainguide/). The 19200 B DMA BSS and
  256 KiB region are unchanged. Register tests verify 11/11 cycles, equal
  digital peaks of 3000, max steps of 87/87 counts, and near-zero channel dot
  product at default quadrature. No physical-device test yet.

## Phase measurements

At nominal 96 kHz, with the phase corner fixed at 440 Hz:

| Pitch (both channels) | OUT 2 phase relative to OUT 1 |
| --- | --- |
| 110 Hz | -28.071° |
| 220 Hz | -53.128° |
| 440 Hz | -90.000° |
| 880 Hz | -126.880° |
| 1760 Hz | -151.955° |

Measured steady-state gain ratio is within 0.000002 of unity at these pitches.
The fixed-point all-pass can also be used independently of the sine generator
for future waveguide dispersion experiments.

## WIND-0.2 streaming extension (not hardware validated)

The active preview replaces the static sine DMA loop with two 64-frame halves,
48 kHz nominal fixed-point waveguide synthesis and 2x interpolation to I2S.
Half-transfer/completion flags are polled; deadline/error detection mutes the
module. The original SINE-0.1 build remains available. PD10/PD9 and model
indicator pins follow the pinned BRAINIAC panel source; host tests exercise
all ten selections and confirm writes stay in the inactive half. The real
module's physical channel order, buttons, indicator mapping, timing and CPU
headroom have not been tested. No ADC/EEPROM writes are introduced.
See [wind-models.md](wind-models.md).

## Remaining blocker: stock recovery

BRAINIAC's updater uses the original loader and does not replace internal flash.
However, installing its program and resource records **does overwrite the
original external contents**. We have only the stock 1.0.3 resource record;
the matching executable record is still missing locally. The upstream
[BRAINIAC restore section](https://nzimas.github.io/brainiac/install.html) names
the exact 1.0.3 pair: `BR_QSPI_CRY_V103.bin` and
`BR_INTFLASH_CRY_V103.bin`. It does not redistribute them.

The public SynthHUB catalog currently exposes only the QSPI filename for
1.0.2 and 1.0.3. We also downloaded the official
[SynthTribe 3.2.4 Windows ZIP](https://cdn-media.empowertribe.com/4483b075e91b0f90c6ab6bbdcb0ac883/Synthtribe-3.2.4.zip)
for static inspection only, never executing the installer. It contains one
106,509,952-byte executable (SHA-256
`904869ba1fefa427f75269eee3ebd78799874252814b484544c98afb0291c6c2`).
Neither exact stock filename (ASCII or UTF-16LE), nor multiple exact slices of
the known decoded or re-encoded QSPI payload were found. The PE has large
Enigma sections; this observation does not rule out virtualized, compressed,
or dynamically downloaded resources. No executable unpacking or device update
was performed. The official package is not committed to this repository.

brainsoup demonstrates that the old SynthTribe 2.5.9 official Windows package
contains both records for 1.0.2 at fixed offsets; that fact cannot establish
the version or offsets of 1.0.3. We must obtain a legitimate complete stock
update for the user's revision, or confirm an independently verified stock
restoration procedure, before device installation. The existing sine candidate
does not modify the loader or write the settings EEPROM itself. No complete
hardware recovery is claimed.

All generated files are newly compiled BrainGuide code or its original empty
resource record. No stock or decoded manufacturer program data is distributed.

## GUIDE-0.3 update

The active preview extends WIND-0.2 with ten string models in the same two
delay lines. Host register tests cover twenty choices, both indicator banks,
retrigger and overrun mute. See [string bank](string-models.md). The recovery
blocker and physical testing requirements above remain unchanged.

## GUIDE-0.5-vector-dev (development branch)

See [the front-panel research and control contract](eurorack-interface.md).
BANK and MODEL selection semantics now follow the stock controls. One model
uses the shared vector-feedback engine and sample arena; no analog register
initialization or calibration writes have been introduced. Recovery remains
blocked.

## GUIDE-0.6-acoustic-dev (development branch)

- The 0.5 tree did not link for ARM: GCC emitted `memset` calls for zeroed
  local arrays. The adapter now supplies `memset` and `memcpy`.
- Earlier previews left the CPU on the 64 MHz internal clock with the data
  cache off: 1333 cycles per 48 kHz model sample, while the heaviest models
  need about 1500 instructions. The wind/string build now uses 400 MHz
  (PLL1 M4 N400 P2, voltage scale 1) and enables the data cache, following
  the pinned BRAINIAC `firmware/brains` sources. That leaves 8333 cycles.
- The register model checks PLL order, bus dividers before the switch, 400 MHz
  and an unchanged 95982.1 Hz audio rate. None of this has run on a module.
- Knobs, jacks, plug detection and calibration are read as in the pinned BRAINIAC
  sources. The settings memory is addressed for reading only.
- Recovery: BRAINIAC states that the loader is never written and that SynthTribe
  installs the original firmware. Our installer writes the same two regions with
  the same commands. Not yet tried on the user's module.
- SINE-0.1 deliberately keeps the 64 MHz tone-test sequence.

## GUIDE-0.11-96K

- Runs on the owner's module. After 2014 seconds it stopped with ERROR 5 TOO HEAVY
  in Cochlea at 98 percent, photographed from the display. So the error screen
  works, and a full load does occur on the module.
- Since 0.13 two blocks of 64 frames share a half buffer, so a heavy block borrows
  time from a light one (latency 2.7 ms instead of 1.3), and overload makes the
  sound lighter before it stops. Host tests and emulation only.

## GUIDE-0.10-96K (development branch)

- The models now run at the audio rate itself: 64 frames per block, no 2x
  interpolation. The block budget is unchanged at 266,722 cycles.
- At full rate: exciters, waveguide mesh, body resonances, partners. At half
  rate: ringing old notes, bowl modes, feedback network, the three inner feedback
  points, control. At quarter rate: the reverb tank. The FDTD grids keep the step
  rate of their physics. The rest of the signal passes these parts at full rate.
- The engine state is in DTCM, DMA buffer and reverb in AXI RAM.
- Load in emulation is in AGENTS.md. Emulated instructions are not cycles, and
  none of this has run on a module.
