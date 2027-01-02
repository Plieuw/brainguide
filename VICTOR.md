# VICTOR: how to connect to the Behringer module

For an agent that has not worked on this before. It covers two Eurorack modules that are close relatives:

- **BRAINS** (this repository). What is written here runs on the owner's module.
- **Victor**. Not tried by us. Everything about it is read from
  [metamorph-romulus](https://github.com/authornull/metamorph-romulus/tree/4f5b7a9934a964125fd7a87f6f82557715fe06b4)
  (MIT), whose authors report it from hardware.

**Find out first which module is on the table.** The chip, the file format and most of the protocol are the
same. The USB id, the buttons, the pins and the contents of the flash are not. A file for one must never go
into the other: both loaders take records of the same size and encoding, so nothing may stop you.

## Rules

1. Connecting and identifying is free. **Erasing is not**: ask the owner before every install. Erasing wipes
   the whole external flash, on a Victor the patches and samples too.
2. Before the first install, have the owner check that SynthTribe sees the module and offers the original
   firmware. That is the way back.
3. Never write the internal flash. The loader lives there, and it is what makes a failed install repairable.
4. Never write the calibration in the EEPROM (`0x0000`-`0x00FF`). It exists only there.
5. Do not commit or share Behringer's files.
6. Mixer down, no headphones, at every first start.
7. An agent in the cloud has no USB. Build there; the owner connects, in Chrome or Edge on a computer.
   Phones, Safari and Firefox have no Web Serial.

## The two side by side

| | BRAINS | Victor |
| --- | --- | --- |
| Chip | STM32H750VB, Cortex-M7, 400 MHz, 8 MHz crystal | STM32H750, the same |
| USB in update mode | serial, `1397:123C` | serial, `1397:12A0` |
| Into update mode | rack off, hold both buttons (BANK and MODEL), rack on | rack off, hold X/MOD and SAVE, rack on |
| Or by software | not known | stock firmware: SysEx `F0 00 20 32 00 01 4C 02 F7`; or EEPROM `0x7FC0` = `AA`, then switch off and on |
| First question | `AA 55`, answer holds `BE_P0E6H_BOOT8` | their flasher skips it and starts with `7F` |
| Block size used | 32 bytes | 128 bytes |
| Data record | 932,632 bytes from us, at most `0x1C0000` | `0x1BF000` bytes, or `0x40848` for the original |
| What the program is | the whole firmware, run from `0x24000000` | a small selector there, which loads the firmware from flash to `0x24040000` |
| Original files | `BR_QSPI_CRY_V103.bin`, `BR_INTFLASH_CRY_V103.bin` | `VICTOR_INTFLASH_CRY_V106.bin` and its QSPI file |
| Audio | 95,982 Hz, two outputs | 134,375 Hz in their firmware |
| USB while playing | none, our firmware has no USB | MIDI |

SynthHUB lists another id, `1397:12B3`, for "BRAINS_RLD". We have not met it.

## The conversation

A USB serial port, opened at 115200 baud. You send, the module answers, you check every byte, and only then
go on. `79` means yes. `xor` is all bytes of that message xor-ed together.

| Step | Send | Expect | Wait at most |
| --- | --- | --- | --- |
| 1. Who are you (BRAINS) | `AA 55` | `79 0E` + `BE_P0E6H_BOOT8` in ASCII + `79` | 5 s |
| 2. Hello | `7F` | `79` | 5 s |
| 3. Which chip | `02 FD` | `79 01 04 21 79` | 5 s |
| **From here on it is destructive** | | | |
| 4. Erase | `44 BB` | `79` | 5 s |
| 5. Everything | `FF FF 00` | `79` | 40 s |
| 6. Nothing, for 60 seconds | | | |
| 7. Write a block | `31 CE` | `79` | 5 s |
| 8. Where | address, 4 bytes, high byte first, + `xor` | `79` | 5 s |
| 9. What | length - 1, the bytes, + `xor` of both | `79` | 15 s |
| 10. Start | `21 DE` | perhaps `79`; USB may already be gone | 3 s |

- Do not skip step 6. The module says yes while the flash chip may still be busy.
- Repeat 7 to 9, first for the whole **data** record from `0x90040000`, then for the whole **program**
  record from `0x24000000`. No other addresses.
- After a wrong answer: stop. Do not try to get back in step. Rack off, hold the buttons, rack on, start again.
- Broken off after step 4, the module has no firmware but still its loader. Just install again.

It looks like ST's own serial loader, but it is Behringer's. Other commands of ST are not known to work here,
and reading memory back is not known to work at all: an install is checked by its answers and by listening.

Working code: [`docs/installer/transport.mjs`](docs/installer/transport.mjs) (`identify`, `writeIdentified`,
`BrowserLink`), its page [`docs/usb/app.mjs`](docs/usb/app.mjs), and a simulated module in
[`tests/installer.test.mjs`](tests/installer.test.mjs). For the Victor: `docs/flasher.js` and
`docs/images.js` in metamorph-romulus.

### Only look who is there

Steps 1 to 3 for a BRAINS, for Linux, nothing to install. It erases nothing. `python3 look.py /dev/ttyACM0`
(the name may differ). Tested against a simulated module, not on a real one.

```python
import os, select, sys, termios, time, tty
fd = os.open(sys.argv[1], os.O_RDWR | os.O_NOCTTY)
tty.setraw(fd)
mode = termios.tcgetattr(fd); mode[4] = mode[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, mode)
def ask(send, expect, seconds=5):
    os.write(fd, send); got = b""; end = time.monotonic() + seconds
    while len(got) < len(expect) and select.select([fd], [], [], max(0, end - time.monotonic()))[0]:
        got += os.read(fd, len(expect) - len(got))
    if got != expect:
        sys.exit(f"sent {send.hex(' ')}, got {got.hex(' ') or 'nothing'}. Nothing was erased.")
ask(b"\xaa\x55", b"\x79\x0eBE_P0E6H_BOOT8\x79")
ask(b"\x7f", b"\x79")
ask(b"\x02\xfd", b"\x79\x01\x04\x21\x79")
print("BRAINS loader found. Nothing was erased.")
```

## The two files

Both are encoded with SPECK64/128 in CBC mode, the same key for BRAINS and Victor. Use
[`tools/brains_codec.py`](tools/brains_codec.py); [`tools/pack_sine0.py`](tools/pack_sine0.py) makes the pair
for BRAINS and checks it by decoding it again.

**Program**, always 262,208 bytes (`0x40040`): `0x40000` encoded bytes, then 64 zeros that are not encoded.
Decoded:

| Offset | Content |
| --- | --- |
| 0 | size: image + 16, rounded up to 8, and for BRAINS at least `0x12000` |
| 4 | sum of all bytes of the image, 32 bits |
| 8 | `0xEFACEFAC` |
| 12 | 0 |
| 16 | the image, then zeros |

Numbers are little-endian. The image is linked at `0x24000000` and begins with its vector table: stack
pointer, then the reset address with bit 0 set. Our packer insists on `0x24070000` for the first. At every
power-on the loader copies the program from flash to that address and starts it.

**Data** goes to the flash from `0x40000`. We need nothing there, so ours is a line of text and zeros.

## Once your program runs

The loader leaves things on. Do this first, see [`target/brains/start.S`](target/brains/start.S):

- Interrupts off. Switch off and clear every one of them: the loader was using USB. Otherwise the first one
  ends in silence.
- SysTick off, and a waiting SysTick or PendSV forgotten.
- Vector table to `0x24000000`, caches cleared and then on, `.bss` cleared.
- Feed the watchdog (`0xAAAA` to `0x58004800`) in case one runs.
- Clean the data cache for what the DMA plays. The DMA cannot reach `0x20000000`.

Sound, the same pins on both: I2S on SPI3, PC7 master clock, PC10 bit clock, PC12 data, PA15 left/right (AF6),
slots of 32 bits. On BRAINS each slot holds the 16-bit sample twice, and the outputs are mute until PE11 goes low.

Screen, the same kind on both: 128 x 64 on PB13 clock, PB15 data. BRAINS has PB12 select, PB14 data/command,
PD8 reset, and its picture starts two columns in.

### Knobs and jacks of BRAINS

16 bits. For the jacks 32768 is the middle and the voltage is upside down: higher in, lower reading.

| Control | Pin | Converter | | Jack | Pin | Converter |
| --- | --- | --- | --- | --- | --- | --- |
| FREQ | PA2 | ADC1 14 | | V/OCT | PA5 | ADC2 19 |
| HARMONICS | PC2_C | ADC3 0 | | HARMONICS | PA6 | ADC1 3 |
| TIMBRE | PC0 | ADC1 10 | | TIMBRE | PC5 | ADC1 8 |
| MORPH | PA0 | ADC1 16 | | MORPH | PA7 | ADC1 7 |
| FM amount | PA3 | ADC1 15 | | FM | PC4 | ADC1 4 |
| TIMBRE amount | PC1 | ADC1 11 | | LEVEL | PB0 | ADC1 9 |
| MORPH amount | PA1 | ADC1 17 | | TRIG | PB1 | ADC1 5 |
| | | | | MODEL | PA4 | ADC1 18 |

- Is a cable in it? A selector on PD0 to PD2 (PD3 high while it changes), read on PC3_C (ADC3 1). Address 3 TRIG,
  4 LEVEL, 5 TIMBRE, 6 FM, 7 MORPH. Above `0xE000` there is. The other jacks cannot tell.
- Buttons, low is pressed, pull-ups on: PD10 BANK, PD9 MODEL. Wait some milliseconds before the first reading.
- Lights: 24 bits, PE12 clock, PE6 data, PE4 latch.

**On a Victor many of these pins are something else.** PA4 and PA5 are outputs there, PA3 is a button, PC0 is
V/OCT. Use the table in its `devkit/README.md`, never this one.

### EEPROM

32 KiB on I2C1, PB6 and PB7, address `A0`, two address bytes.

| BRAINS | |
| --- | --- |
| `0x40`-`0x8F` | calibration: eight times offset and slope as floats, in 10 bytes each; order MODEL, V/OCT, FM, HARMONICS, TIMBRE, MORPH, TRIG, LEVEL |
| `0x90` | `BB` if it is there |
| `0x7F00`-`0x7FBF` | BrainGuide's own, the only place where we write |
| `0x7FC0` | **Leave alone.** On a Victor `AA` here starts the updater at the next power-on. Not known for BRAINS |

On a Victor `0x0000`-`0x007F` holds settings and calibration, `0x0840`-`0x103F` the presets.

## Build and install (BRAINS)

```
make firmware-sine && make sine-page    a quiet 440 Hz tone. Always the first thing to try
make firmware && make guide-page        the whole of BrainGuide
```

Each gives one HTML file in `build/` with the firmware inside. The owner opens it in Chrome or Edge. It asks
who is there first; erasing is a second button. Live: [tone](https://plieuw.github.io/brainguide/sine.html),
[BrainGuide](https://plieuw.github.io/brainguide/guide.html).

For a Victor do not change the USB id in these pages and try. Start from metamorph-romulus: its `devkit/`
builds for the Victor, and its page installs "your own build".

## When it does not work

| What you see | What it is |
| --- | --- |
| Empty list in the browser | Not in update mode, a cable that only charges, SynthTribe still open, or the other module |
| No or strange answer at step 1 | Half a conversation from before. Rack off, hold the buttons, rack on |
| Stopped while writing | No firmware now, but the loader is there. Install again |
| Installed, but dark and silent | Rack off and on. Then the test tone. Then the original |
| The tone works, your firmware does not | Look at the interrupts of the loader first: the tone never uses them |
| ERROR and a number on the screen | BrainGuide's own, see `docs/front-panel.md` |

## How sure is this

- **Seen on the owner's BRAINS**: update mode, steps 1 to 10 with our page, the file format, sound, screen,
  several versions in a row.
- **Not confirmed there**: going back to the original, exact voltages and the calibration.
- **From others**: pins and clocks from [BRAINIAC](https://github.com/nzimas/brainiac) by Nuno Zimas (MIT), who
  read them from the stock program; the protocol from BRAINIAC and
  [brainsoup](https://github.com/rj1804/brainsoup); everything about the Victor from authornull. Keep these credits.

More: [AGENTS.md](AGENTS.md), [hardware evidence](docs/hardware-evidence.md),
[provenance](target/brains/UPSTREAM.md).
