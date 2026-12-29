# BRAINS Reloaded — QSPI resource analysis

Research date: 2026-12-29. Target: firmware 1.0.3.

## Release evidence

Public catalog: [BRAINS firmware records](https://synth-hub.elevatech.xyz/api/firmware?family=brains_rld&model=brains_rld). The catalog identifies both profiles as belonging to the same firmware family, `brains_rld`.

| Device profile | USB VID:PID | Parameter protocol in SynthHUB |
| --- | --- | --- |
| BRAINS | 1397:123C | 3 |
| BRAINS_RLD | 1397:12B3 | 2 |

These are public interoperability profiles, not verified board revision or flash-protocol identifiers.

Catalog versions 1.0.2 (2023-03-02) and 1.0.3 (2023-04-07) were independently downloaded and compared. The two QSPI files were byte-identical. This does **not** establish that the internal application firmware is identical across those releases.

| Property | Measured value |
| --- | --- |
| v1.0.3 catalog filename | BR_QSPI_CRY_V103.bin |
| Size | 932,632 bytes |
| MD5 | 4f496917d4bbaa8f1d0889bf159fdb1c |
| SHA-256 | 9536c7e1e414a0e7497ef1ba1600739eac1edb513b01cb0221f8d0146f5459b9 |
| Encrypted byte entropy | 7.99979853 bits/byte |
| Decoded byte entropy | 7.00195932 bits/byte |
| Decoded SHA-256 | 474f76fdd75e67e166cba04b7b2f66477e14b143e0cfec1839424f2f822405c3 |

The public JT-4000 SDK image-format research provided the Speck-64/128 CBC comparison. The algorithm implementation was first checked against a published test vector. Structured output and exact matches against public synthesis lookup tables provide independent evidence that the offline decode was successful.

No plausible Cortex-M vector table was found in the tested conventional address ranges, and no STM32, GD32, USB, BRAINS or ELF marker was found. The image is likely primarily a QSPI resource payload. Code at an unknown address, in another format or in another image is not excluded.

## Confirmed table map

The complete arrays in the public Mutable Instruments source were converted to little-endian numeric bytes and matched against the decoded QSPI data. Offsets below are **file offsets, not verified runtime addresses**.

| Table | Offset | Bytes | Type |
| --- | ---: | ---: | --- |
| lut_pitch_ratio_high | 0x000000 | 1024 | float32 |
| lut_pitch_ratio_low | 0x000404 | 1024 | float32 |
| lut_fold | 0x001E10 | 2064 | float32 |
| lut_fold_2 | 0x002620 | 2064 | float32 |
| lut_stiffness | 0x002E30 | 260 | float32 |
| lut_svf_shift | 0x002F34 | 1028 | float32 |
| lut_ws_inverse_tan | 0x003338 | 514 | int16 |
| lut_ws_inverse_sin | 0x00353A | 514 | int16 |
| lut_ws_linear | 0x00373C | 514 | int16 |
| lut_ws_bump | 0x00393E | 514 | int16 |
| lut_ws_double_bump | 0x003B40 | 514 | int16 |
| lut_lpc_excitation_pulse | 0x003D42 | 640 | int8 |

Total: 12 exact matches spanning 10,674 bytes (approximately 1.14% of the payload). The remainder has not been fully mapped.

## Sine table measurement

A separate mathematical match at offset 0x000808 identifies a 1281-float sine table with a 1024-point cycle and an extra quarter cycle plus endpoint. Maximum absolute error against sin(2*pi*i/1024) is 2.981e-8; 1276 of 1281 samples match the calculated float32 reference bit-for-bit.

| | Plaits source | BRAINS QSPI |
| --- | ---: | ---: |
| Points per cycle | 512 | 1024 |
| Stored samples | 641 | 1281 |
| Bytes (float32) | 2564 | 5124 |

This does not prove which table the running renderer selects. The FM quantizer partially matches at offset 0x001C0C; it is not a full exact match. An integrated wavetable prefix from the current public Plaits source did not match exactly.

## Open research questions

- Where is the executable application update or a vendor-documented application interface?
- What MCU, memory mapping and external QSPI part are present?
- What are the actual table formats and boundaries of the remaining resource regions?
- How are versions, payload lengths, checksums and resource compatibility verified by the stock updater?
- How are original calibration and settings preserved, and how can the exact hardware revision be recovered?

No stock or decoded binary is distributed here. No hardware update or recovery has been attempted.

## Sources

- [Official BRAINS product and specifications](https://behringer.com/en/products/0720-ABP)
- [SynthHUB BRAINS profile](https://github.com/utajum/SynthHUB/blob/master/app/src/data/devices/brains.json)
- [SynthHUB BRAINS_RLD profile](https://github.com/utajum/SynthHUB/blob/master/app/src/data/devices/brains-rld.json)
- [JT-4000 SDK image format research](https://github.com/HelgeSverre/jt4000-sdk/blob/8393bc530d1708d8fd8c6f2323ee4fcf2e90fb8f/docs/FIRMWARE.md)
- [Music Tribe PRO800 Firmware Packer](https://github.com/MusicTribeOpenSource/PRO800-Firmware-Packer)
- [stmlib units](https://github.com/pichenettes/stmlib/blob/master/dsp/units.cc)
- [Plaits resource arrays](https://github.com/pichenettes/eurorack/blob/master/plaits/resources.cc)
- [Plaits lookup table generation](https://github.com/pichenettes/eurorack/blob/master/plaits/resources/lookup_tables.py)
