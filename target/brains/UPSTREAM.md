# Hardware and packaging provenance

BrainGuide implements its own sine core and test fixtures. The target adapter
uses the community-published hardware startup / register setup from
[Nuno Zimas's BRAINIAC](https://github.com/nzimas/brainiac/tree/09b0ea7004bf3344ddaf422cd2f41ba635fb05b1)
(2026-12-29, MIT). See LICENSE-MIT. The upstream tone test was reported audible
on the device on 2026-12-28. The relevant files are:

- `firmware/tone_test/start.S` (retained; attributed in file).
- `firmware/tone_test/main.c` (clock and audio setup adapted into our small
  target adapter, with its display, buttons and test-sine arrays removed).
- `firmware/tone_test/link.ld` (documented RAM layout; our script adds bounds).
- `docs/wiring.md` (output-enable, I2S and clock evidence).
- `tools/brains_codec.py` (retained MIT codec, upstream credits authornull's
  metamorph-romulus). `tools/brains_pack.py` and
  [BRAINIAC FX](https://github.com/nzimas/brainiac-fx)'s empty data generator
  informed the new, validated, offline packer.

Additional public sources: [rj1804/brain_surgery](https://github.com/rj1804/brain_surgery)
identifies STM32H750VBTx, external 2 MiB QSPI, 16-byte header, RAM entry and
range checks. [rj1804/brainsoup](https://github.com/rj1804/brainsoup) documents
the stock USB updating and two record locations, and locates both records
inside one particular official SynthTribe 2.5.9 Windows executable.

We do not use or distribute the replacement bootloader, vendor images or
device-writing code. The upstream hardware notes are evidence for the
candidate, not physical verification of this user's revision.

WIND-0.2 panel and DMA service: source evidence from
[firmware/brains/main.c at the pinned BRAINIAC commit](https://github.com/nzimas/brainiac/blob/09b0ea7004bf3344ddaf422cd2f41ba635fb05b1/firmware/brains/main.c).
PD10/PD9 active-low buttons; PE4/PE6/PE12 indicator latch/data/clock; DMA2
stream 1 half/full flags. BrainGuide independently implements a polling service
and model switch fade, rather than copying the upstream synthesis or UI.

GUIDE-0.6: the 400 MHz PLL1/voltage/bus-divider sequence and the data-cache
and memory-protection startup code come from `firmware/brains/main.c` and
`firmware/brains/start.S` of the same project (MIT).

The OLED pins, start-up bytes and column offset, and the use of interrupt 57 for
audio, also come from `firmware/brains/main.c` and `start.S` (MIT).

Converter set-up, input channels, jack selector, default scaling, trigger
thresholds and the calibration layout come from `docs/wiring.md` and
`firmware/brains/main.c` (MIT); the controls layer is our own.

GUIDE-0.7: placing the working state in tightly coupled data memory and the large
buffers in AXI RAM, and enabling and clearing that memory at start-up, follow the
same project (MIT).
