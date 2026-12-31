# BrainGuide oscillator and control handoff

> Carried out in GUIDE-0.22: see [lively.md](lively.md) for what was made, what was measured and what was left. The text below is the plan as it was written.

Reviewed baseline [7c9b8ff](https://github.com/Plieuw/brainguide/commit/7c9b8ff) on `feature/gesture-response`, based on GUIDE-0.19. Other agents are developing a separate version. Compare the destination branch before porting changes, especially around Mycelium. The roadmap below describes proposals. The baseline has 30 model positions, seven sections and thirteen models in the original coupling study. Manta is the additional section.

**Design goal.** Keep each model recognisable as controls move, preserve the experimental extremes and retain playable solo sounds. Instrument names describe starting points for the physics. Prioritise different playing behaviour over adding model slots.

## Where to start

Read [gesture response](gesture-response.md), [sections](sections.md) and the [repository instructions](../AGENTS.md). In [core/wind.c](../core/wind.c), follow `panel_tick()` through `interact()`, `conduct()`, `live()` and `respond()`. Follow the audio path through `model_tick()` and `section_tick()`. State lives in [core/wind.h](../core/wind.h). Reset new state in `fresh()`. Check [ui/controls.c](../ui/controls.c) before changing physical jack assignments.

The module runs at 96 kHz with 1,500 control ticks per second. Auxiliary section voices run at 48 kHz. With internal modulation and CV at zero, fully left MORPH selects solo. The four sustained sections use measured lead amplitude. Their extra players have separate phases and envelopes but share excitation information. The other three sections use decaying modes. Thrift level 1 drops the added section and interaction paths.

## Model audit

| Model | Implemented at the baseline | Remaining limitation and next experiment |
| --- | --- | --- |
| Stentor | Pressure pulls an octave companion towards lock. | Test a self-excited lip oscillator with pressure-dependent saturation and measure the locking range. |
| Jellyfish · Brass Choir | Asymmetric lip closure, phase pulling and two extra voices. | Give each player separate pressure, lip resonance and recovery. Compare synchronisation during a crescendo. |
| Anemone | Four formants, throat oscillator, pressure-dependent subharmonic locking and rhythmic tongue closure. | The formants share controls. Model a variable vocal tract and test two-way impedance coupling. |
| Roots · Bass Section | Half-frequency companion and one slowly drifting low bow. | Add shared body modes with independently driven string forces. |
| Neuron | Directional bow friction and a companion near the octave. | Test velocity-dependent stick-slip with a transition between static and sliding friction. |
| Moth · Chamber Strings | Three auxiliary oscillators with vibrato, staggered envelopes and smoothed bow ramps. | Give each bow an independent friction state and test reversal during a glide. |
| Diatom | Pressure scales a fast turbulent noise envelope. | Couple delayed jet motion to bore return and measure register transitions. |
| Xylem · Air Choir | Independent filtered noise, a higher pipe and pressure-driven second harmonic. | Let the pipes share airflow and test overblowing at different thresholds. |
| Mitosis · Resonant Cluster | Three freely decaying quadrature modes exchange velocity. | Make exchange depend on frequency separation and measure partial decay after one strike. |
| Sunflower | Measured vibration and movement mix velocities at two grid nodes. | Test nonlinear transfer between identifiable plate modes and check decay stability. |
| Manta · Metal Orchestra | Three inharmonic plate modes supplement the steel sheet. | Model different geometries and dispersion for the plates. |
| Cochlea | A quadratic contact threshold increases asymmetric bridge buzz. | Feed bridge displacement back into the string and test contact hysteresis. |
| Feather · Plucked Ensemble | Physical lead pair, virtual pairs, stroke reversal, flexible pick and tremolo. | Replace selected virtual pairs with waveguides and give the bridge and pick reciprocal forces. |
| Mycelium | Residual energy and measured vibration slowly change junction scattering. | Coordinate with the parallel agent before changing the harp. Test string-to-string transfer with an isolated pluck. |

For Earthworm, retain continuously changing tube length as its distinct playing behaviour. Compare slides against the lip-driven instruments when measuring overlap.

## Three important implementation boundaries

### Anemone

`body_tune()` moves the two lowest formants in opposite directions. The upper pair responds more weakly. The throat hears the bore return and modulates the lips. External hard sync reduces throat depth. The result supports drone and throat-like colours. A multi-section vocal waveguide, independently controlled tract geometry and stable multiphonic regions remain research tasks. Sweep Mouth and pressure both ways. Track formant peaks, pitch, hysteresis and energy between harmonics with sync connected.

### Feather

`begin_pluck()` and `pluck_tick()` implement pressure-dependent string lag, direction and a filtered pick force. Positive BITE above roughly 75% of its positive range enables alternating tremolo at about 6–17 strokes per second while held. Each of the three extra pairs uses a ringing carrier multiplied by a slow cosine, producing symmetric sidebands. The pairs exchange velocity. A mechanical bridge with mass, stiffness and damping, independent string delays and pick recoil remain open. Compare isolated strokes, fast repeats and gate release with identical control traces.

### Real-time control

Hand travel uses a roughly 5 ms follower. External CV uses successive control samples. The two signals have separate histories and converge into shared gesture destinations. LEVEL can renew sustained excitation. Pressure thresholds, contact and body memory, pitch lag and parameter-specific smoothing are active. Glide history is partial. Fully independent modulation paths, acceleration sensing and audio-rate parameter modulation remain open.

Candidate response windows for listening tests, in milliseconds, are 1–5 for lips, 0.5–3 for pick contact, 5–30 for airflow, 8–45 for bow pressure, 15–80 for mouth shape, 20–150 for ensemble intonation and 50–400 for body response. These are design targets. Measure actual step response including slew limits. One control tick is about 0.67 ms, so a 0.5 ms process needs a faster path.

## Suggested development order

1. **Nonlinear interactions.** Prototype one family at a time. Compare Van der Pol lip excitation, Duffing plate modes, Adler phase locking, Stribeck bow friction and delayed jet feedback against the existing approximations. The named full models are candidates.
2. **Energy-dependent overtones.** Measure low, middle and high band energy separately. Start with bounded changes to damping and excitation. Check for self-amplification and unintended pitch drift before considering tension changes.
3. **Mechanical contact.** Prototype a damped bridge and pick recoil on Feather, then compare unilateral contact on Cochlea and bow reversal on Neuron.
4. **Independent ensemble dynamics.** Give one auxiliary voice independent excitation and release. Measure the extra block cost before extending to all players.
5. **Expressive control.** Derive filtered acceleration separately for hand and CV. Test stationary noise, rapid reversals, opposing inputs and disconnected jacks. Preserve calibration and sync behaviour.
6. **Distinctness across all 30 models.** Repeat the overlap benchmark and add matched moving-control traces. Compare spectral distance, attack, decay, pitch error and each model's similarity to its own solo baseline. Include long notes, glissandi, pressure ramps and reversals. The existing overlap run alone cannot establish live distinctness.
7. **Optimisation and hardware.** Replace expensive work where possible. Measure at each step. Evaluate reduced internal rates only with aliasing and stability checks. Run sustained hardware stress tests before release.

## Validation and release risks

At the reviewed commit the firmware built, regular tests passed and the DSP sanitizer run reported no DSP errors. The full sanitizer log did report invalid shifts in `dark()` in `ui/vector_display.c` around lines 1026–1027. A page-relative mask correction passed a separate UI test in a temporary copy. It is outside this branch. Recheck the destination version before applying a fix.

| Emulated peak | Instructions per 64-frame block |
| --- | ---: |
| Moth | 255,080 |
| Mycelium | 254,600 |
| Feather | 253,520 |

The nominal budget is 266,722 cycles. The highest instruction count is numerically 4.4% below that figure. Instruction count and hardware cycles differ. Actual CPU headroom, real-time stability and listening quality on the module remain unverified. A temporary GUIDE-0.20 integration built successfully. That check did not publish or merge the other version.

Run the following from the repository root. Consult [DSP CI](../.github/workflows/dsp-tests.yml) for the complete normal and sanitizer commands. Run the sanitizer suite before pushing DSP changes and inspect its output even when it exits successfully.

```sh
make gesture-test section-test sync-test panel-test overlap-test
make firmware
sh tools/bench/run.sh load
sh tools/bench/run.sh overlap
```

Preserve the reference path with the live panel disabled. Exercise the live path with `bg_panel.alive=1`. Verify lead pitch, model switches, gate release, decay to silence, overload fallback and recovery. Follow the generated loudness procedure in AGENTS.md after sound changes. Keep the existing integer-only, allocation-free DSP constraints. Record the commit, model, input trace and measurements with each comparison.
