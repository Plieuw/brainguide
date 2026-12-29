# GUIDE-0.4-dev — expressive waveguides (historical milestone)

Superseded on the development branch by [GUIDE-0.5-vector-dev](vector-waveguide-network.md).
Development branch: `feature/expressive-waveguides`. Do not deploy from this branch
to the existing public installer. The stable main snapshot remains GUIDE-0.3.

## Continuous control

- `bg_wind_glide(w, pitch_millihz, duration_ms)` is an explicit legato
  transition (1–2000 ms; zero requests immediate tuning). Pitch is linear in
  Hz, not semitones. The phase accumulator and both resonators remain intact.
- Every 32 samples the reciprocal delay lengths, phase increment, pickup
  delay and string loop gain targets are computed from the same pitch.
  Samplewise interpolation between these endpoints avoids block-sized jumps.
  No per-sample division for the ramp; no new delay buffers.
- Mid-ramp requests begin at the running phase increment. Immediate pitch
  updates and model changes cancel the active glide. Invalid pitches are
  rejected without changing state, including impossible secondary lengths.
- Continuous color now smooths on a ~2.7 ms time constant at 48 kHz. A
  first-order phase-delay correction tracks the return smoothing coefficient
  so changes in damping do not introduce unnecessary detuning.
- For plucked strings, color chooses pluck location at the attack. Pressure
  still controls attack strength; a held gate does not retrigger due to
  changes in pitch or color. Modulation continues on the existing resonator.
- Output 2 retains the fixed-frequency-corner all-pass; no Haas delay,
  independent detuned stereo voice or HRTF is added.

## Validation

At 32 and 48 kHz, exercise every model with a 110→440 Hz, 240 ms glide;
mid-block retargeting, immediate cancellation, 1 ms transitions, finite memory
limits and warm/bright plucks. The tests compare the computed phase increment
with the intended Hz ramp and the delay states with the independently
calculated static tuning. These are control trajectory measurements, **not**
claims of measured acoustic frequency during a moving-delay transient.
Natural Doppler-like behavior can still occur during a fast pitch bend.

The shared model state increases from 8316 to 8388 bytes (+72 B). No extra
delay lines, no heap, no new user controls or physical target deadline
measurements. The firmware remains a fixed-note preview: CV calibration,
analog behavior and stock recovery are still open. The installer remains
locked; the separate GitHub Actions artifact is an offline engineering build.

Run `make expressive-test` for the targeted tests; the existing wind/string,
target simulation and installer regressions are retained.

Use `make expressive-demos` to render twenty stereo auditions with a rising
and falling pitch bend, pressure/tone changes and an explicit retrigger. They
are uploaded as a separate CI artifact; published GUIDE-0.3 demos are unchanged.
