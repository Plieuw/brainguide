# GUIDE-0.29 audio path review

Baseline [98ff219](https://github.com/Plieuw/brainguide/commit/98ff219) includes Lamprey's Sallen-Key filter and Anemone's four-pole filter. The earlier [oscillator handoff](oscillator-handoff.md) describes a historical baseline. See [parts that move by themselves](lively.md) for the work already integrated after that review.

## Timing and state

- Jellyfish updates each lip's coefficients in `conduct()` when its breath and phase increment change. The oscillator position and velocity still advance at 48 kHz. Xylem calculates its octave gain once the shared air supply is known. Silent upper harmonics skip the extra sine lookup.
- Lamprey refreshes its filter gain on **both** changes to the FM control and changes to cutoff. The nonlinear feedback still runs for every filter sample.
- The flutter increment uses the rate set in `bg_wind_init()`. The half-rate clock decrements the countdown directly and calls `panel_tick()` only for a control update.
- `bg_wind_run()` splits at the next control update. With the previous parity in `odd`, there are `2 * panel_count + odd` frames before that boundary. Zero means the first frame updates controls. The following update is then 64 frames away. Revisit this invariant if changing the control rate or maximum run size.
- Reverb processes aligned groups of 16 frames. The single-frame path for partial groups is built for computers, where `make run-test` uses it. It takes 868 bytes that the module does not have since GUIDE-0.31, so there a remainder below 16 frames is left dry. Previously a short request with reverb active could process 16 frames and wrap the unsigned remaining count. The normal DMA path requests 64 frames.

## Measurements

Run `sh tools/bench/run.sh load`. These results use Arm GCC 14.2.1 and QEMU 10.0.13. Each entry is the maximum average instruction count per 64-frame block over adjacent pairs. The device processes two blocks at a time. Hardware cycles and sustained thermal behaviour remain unmeasured.

| Model | Baseline | Updated |
| --- | ---: | ---: |
| Dandelion | 237,160 | 236,760 |
| Jellyfish | 209,480 | 205,760 |
| Xylem | 198,000 | 196,560 |
| Lamprey | 219,320 | 218,120 |
| Anemone | 205,120 | 204,400 |
| Mycelium | 222,240 | 221,840 |
| Roots | 224,360 | 223,160 |

Across the 30 models, 29 pair peaks fell and Manta stayed level. The mean of those peaks fell from 205,703 to 204,999. Manta's single-block maximum increased by 40 instructions. Firmware text grew from 179,548 to 180,628 bytes and BSS grew by 64 bytes. Recheck the linker map when changing compiler versions.

## Reproduction

Run `make run-test` to compare single frames and uneven blocks across all 30 models with the live panel and reverb active. It covers retrigger, pressure, release, overload fallback and recovery. The test builds with `BRAIN_WIND` to exercise the firmware path.

To compare versions, copy the same [test source](../tests/run_test.c) into each checkout. Build the baseline without `-DBRAIN_WIND` so its old short-block path is safe. Add `-DBRAIN_WIND` for the updated checkout. Run these commands in each checkout and compare the two captures with `cmp`.

```sh
cc -O2 -std=c99 -DBG_CAPTURE core/*.c dsp/*.c tests/run_test.c -o /tmp/capture
/tmp/capture > capture.raw
cc -O2 -I. tools/bench/live.c core/*.c dsp/*.c -o /tmp/live
/tmp/live 0 30 > live.raw
```

The stereo block comparison matched exactly across 578,400 frames. The 48 kHz mono captures also matched byte for byte across seven gestures per model (210 cases, 14,112,000 samples).
