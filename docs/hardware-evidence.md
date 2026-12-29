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

## SINE-0 preview

The target adapter intentionally uses a static circular DMA buffer rather than
interrupt-driven streaming for initial fixed-tone bring-up. It is generated once
by our existing 12-byte sine core. 2400 frames x 2 channels x 32 bits = 19200
bytes. At nominal 96 kHz there are exactly 11 cycles; the documented PLL2 rate
yields approximately 439.918 Hz. The device output voltage remains unmeasured.

- Target startup, bounded linker script and I2S/DMA setup, no UI, ADC, EEPROM,
  USB or flash writes in the running application.
- Signed samples repeated in both 16-bit halves, as the upstream tone test
  proved on hardware. Conservative peak = 3000/32767 (-20.8 dBFS).
- Outputs held muted until generated audio is ready; modelled crystal
  failure leaves mute asserted.
- Host register test verifies clock order, DMA count/destination, sample
  duplication, 11 cycles, peak, seamless loop and forbidden-write exclusions.
- Offline packer validates raw vectors, program checksum/header/padding,
  generates an empty resource record and decrypts both to verify them.
- GitHub Actions builds the ARM cross-target candidate (not physically tested).

## Remaining blocker: stock recovery

BRAINIAC's updater uses the original loader and does not replace internal flash.
However, installing its program and resource records **does overwrite the
original external contents**. We have only the stock 1.0.3 resource record;
the matching executable record is still missing locally.

brainsoup demonstrates that the old SynthTribe 2.5.9 official Windows package
contains both records for 1.0.2 at fixed offsets; that fact cannot establish
the version or offsets of 1.0.3. We must obtain a legitimate complete stock
update for the user's revision, or confirm an independently verified stock
restoration procedure, before device installation. The existing sine candidate
does not modify the loader or write the settings EEPROM itself. No complete
hardware recovery is claimed.

All generated files are newly compiled BrainGuide code or its original empty
resource record. No stock or decoded manufacturer program data is distributed.
