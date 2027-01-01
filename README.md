# BrainGuide

**Behringer BRAINS as a digital-waveguide physical-modelling instrument.**

Development milestone: **GUIDE-0.31-96K — acoustic voices on modular feedback waveguides** (separate development branch; main remains GUIDE-0.3), targeting the
community-documented STM32H750 BRAINS Reloaded hardware (stock 1.0.3). The active engine uses one shared fixed-point vector-feedback mesh (3–5 internal resonators) for exactly one of twenty selectable models, preserving the direct/all-pass stereo concept. The minimal SINE-0.1 baseline remains separately buildable. An offline ARM update-record build is now defined; it is not device-tested
and must not be installed until stock recovery is confirmed.

## Browser installer

[Open BrainGuide installation](https://plieuw.github.io/brainguide/). The GitHub Pages
public main workflow builds GUIDE-0.3, fingerprints both update records, and publishes twenty original model auditions. The installer remains
locked until the stock 1.0.3 recovery pair and board compatibility are verified.
Official recovery is linked to SynthTribe; original files are never uploaded or
redistributed. See [installer policy and protocol notes](docs/installer/README.md).

The [field guide](docs/manual.pdf) introduces all thirty models and their knobs in pictures.

## Bank 1 — wind models (WIND-0.2 retained)

Stentor (trumpet), Earthworm (trombone), Jellyfish (flugelhorn), Anemone (didgeridoo), Diatom (recorder), Xylem (panflute), Paramecium (clarinet), Tadpoles (transverse flute), Lamprey (lip and reed) and Vocal Folds (jet and reed). The last two combine nonlinear exciters and coupled bores. One model runs at a time: BANK selects the group and MODEL advances among its ten slots in the untested hardware preview. Panel knobs, CV, V/OCT and TRIG are connected on the development branch. See [model design and validation](docs/wind-models.md).

## Bank 2 — string models

Fern (guitar), Neuron (violin), Tree Rings (cello), Roots (contrabass), Cochlea (sitar), Feather (mandolin), Moth (viola), Amoeba (boombass), Mitosis (singing bowl) and Mycelium (gravity harp). Separate plucked, bowed and struck excitation, pitch-dependent loop loss, body radiation, optional coupled sympathetic courses and the same all-pass output. Both buttons together retrigger the active model; the second indicator bit denotes the string bank (physical colors unverified). See [string design and measurements](docs/string-models.md).

- About 97 kB in tightly coupled memory and 79 kB in AXI RAM, reverb included; 1024 B double-half DMA buffer.
- 96 kHz nominal model DSP (95,982 Hz on the module) without interpolation at the output, all-pass on OUT 2. Slow or dark parts run at half or quarter rate inside.
- Twenty standalone models with no external resources.
- `make wind-test string-test voice-test expressive-test wind-target-test model-vector-test wind-demos firmware` builds/tests the active version.

## Expressive development (GUIDE-0.4-dev)

Phase-continuous pitch glide, coordinated waveguide tuning, smoothed tone and attack-latched pluck position. See [expressive design and measurements](docs/expressive-waveguides.md). `make expressive-demos` renders twenty original control-trajectory auditions; no panel CV changes or public deployment.

## Acoustic voices (GUIDE-0.31-96K)

All wind and string models have their own voice: phase-distorted excitation for winds, a feed-forward comb, fixed body resonances and an onset. Singing Bowl replaces Glass Bow. See [acoustic voices](docs/acoustic-voices.md); run `make voice-test`.

Three banks of ten: winds, strings and struck solids (FDTD): Heart (kick), Fishbone (snare), Tortoise (tom), Flytrap (tabla), Dandelion (crash), Toadstool (ride), Sunflower (tam tam), Manta (steel sheet), Beetle (anvil) and Tendril (coil). Materials, up to five overlapping string notes, force-sensitive TRIG and LEVEL, an all-pass and delay feedback network inside each model, coupled parameters, a 16-line feedback reverb, per-model knobs and thirty animated display scenes are described in [front panel](docs/front-panel.md). `sh sim/build.sh` builds a playable browser simulator from the same code.

## Modular vector waveguide integration

The integrated 1–8 path vector coupler uses a caller-owned sample arena, sparse energy-contracting pair rotations, smoothly adjustable signed feedback/damping vectors, master return and independent fractional-delay morphs. The same 4096-sample pool can be distributed asymmetrically instead of dedicating 2048 samples per path. An offline FFT validates geometric frequency shifting. See [vector network design](docs/vector-waveguide-network.md); run `make vector-test vector-spectrum vector-feedback-demo`. All twenty models now use the same vector-feedback implementation; at most one model is active. The [Eurorack interface research](docs/eurorack-interface.md) specifies proposed CV and trigger mapping.

## Retained SINE-0.1 all-pass stereo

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
make firmware        # ARM cross-build of the GUIDE-0.31-96K experimental pair
make firmware-sine   # separate SINE-0.1 baseline
make sine-page       # one HTML file that installs SINE-0.1 from Chrome or Edge
make guide-page      # the same for the full firmware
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
| STM32H750 target adapter | Host register-model tests pass; ARM cross-build passes |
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

## Continuing this work

[AGENTS.md](AGENTS.md) is the hand-over: state, architecture, rules, measurements and open points.
