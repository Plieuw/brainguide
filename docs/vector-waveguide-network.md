# Vector Waveguide Network — modular geometry experiment

Development integration for GUIDE-0.5-vector-dev on
`feature/expressive-waveguides`. All twenty models now use this shared feedback
core, but only one instrument is active. The all-pass outputs, recovery gate
and main branch remain unchanged. No verified real-time MCU performance.

## 1. Memory is an arena, not one fixed 2048-sample ring per resonator

The caller supplies a single arena of signed Q15 samples. A layout consists
of 1–8 round-trip paths with individually bounded, variable fractional
lengths. The same 4096-sample (8192-byte) arena can be split into two large
paths, eight smaller paths or an asymmetric mixture. The experimental
metadata is now 832 bytes on our 64-bit host (including feedback/angle ramps); the arena is external, so the existing
memory is reused by the integrated engine rather than duplicated. The prototype also accepts larger caller-owned arenas up to 16384
samples. There is no allocation in an audio tick.

At 48 kHz, one possible layout is:

| Path | Capacity (samples) | Example nominal frequency |
| --- | ---: | ---: |
| Main bass | 876 | 55 Hz |
| Sub | 1748 | 27.5 Hz |
| Sympathetic paths 3–8 | 6 × 244 | approximately 255–407 Hz |
| Total | 4088 | 8 samples spare |

These capacities leave little downward pitch travel for the bass paths;
reserve extra space or reduce other paths if downward bends are needed.
The layout itself changes only during reconfiguration, which clears the used
arena. For a live expansion, preallocate the extra paths and introduce their
couplings, rather than reallocating during a note.

## 2. A vector of travelling waves

Each sample reads all incoming waves into a vector. Each edge applies an
orthogonal two-coordinate Givens rotation (the floating-point mathematical
ideal):

    y[a] = cos(theta) * x[a] - sin(theta) * x[b]
    y[b] = sin(theta) * x[a] + cos(theta) * x[b]

The edges are composed, so the cost scales with chosen connections rather
than a dense N×N matrix. Angles can be positive/negative, and zero means
exactly disconnected. The Q15 coefficients are constrained within the unit
circle, and truncation toward zero makes the integer transform contractive
for the tested sample vector range. This is a general energy-safe vector
coupler, not a fully calibrated reciprocal acoustic junction or spatial mesh.
The per-path damping and feedback loss precede the rotations. Headroom
is still required when excitation is added; saturation limits extreme values.

The existing output all-pass can be placed after a weighted radiation mix of
the returning vector. Later, different wave impedances and internal all-pass
dispersion can be evaluated without changing the pool topology.

See Julius O. Smith, [Digital Waveguide Networks](https://dsprelated.com/freebooks/pasp/Digital_Waveguide_Networks.html)
and [Lossless Scattering](https://www.dsprelated.com/freebooks/pasp/Lossless_Scattering.html)
for the general connection between travelling-wave vectors and lossless
scattering matrices. This prototype is original code using pair rotations.

## 3. Shift the geometry, not the live FFT

For a uniform frequency ratio r the new round-trip delay is approximately
D' = D/r. A 3:2 upward frequency shift shortens each base delay to 2/3.
For a true geometry morph pass an independent vector of destination delays,
e.g. move only the sympathetic resonators and leave the main fundamental.
The whole request is validated against all capacities before altering
state. Retargeting starts from the actual current delays. A quotient/remainder
ramp reaches exact Q16 endpoints without per-sample division or resetting a
ring. Rotations can be changed independently or morphed samplewise in angle space.
The ramp uses quotient/remainder steps and sine-table coefficients, not a
linear blend that may momentarily cancel the vector. Exact zero angle is an
identity; all updated coefficient pairs stay within the unit circle.
Topology changes still require explicit control-rate reconfiguration.

An offline FFT measures what happened. It can identify modal peaks and guide
control-rate fitting of length, damping and coupling vectors. The audio-rate
feedback remains a time-domain sample loop; unlike a block spectral
processor it needs no FFT window or overlap-add latency. Spectral bin shifting
can be a separate future effect, not a compulsory round trip through every
resonator. Changing delays in real time can cause Doppler-like transients and
energy changes, so the static rotation bound is not a proof of passivity for
every time-varying geometry.

## 4. Explicit feedback vector

There is one closed return loop (not a second parallel feedback effect):

    returned vector -> convex damping -> signed diagonal return gains
       -> sparse vector rotation -> master feedback -> add excitation -> delays

Each path has a signed return gain (-32767..32767 Q15) and a damping control.
The master feedback is 0..32768 Q15, with exact unity as a bypass of the
master multiplication. At zero, the input still goes into the delay but
there are no further returns. A negative gain reverses reflection polarity,
shifting the resonant series by half the original round-trip frequency.
Feedback gain is constrained below unity per path; the vector transform
does not amplify the instantaneous norm. The dynamic delay path and input
addition still require headroom, as described above.

The `bg_vector_feedback` control changes per-path signed reflection, damping
and master gain together, on a ramp of up to 65535 samples.
`bg_vector_morph_angles` changes the current edge-angle vector over a separate
ramp. Both can run alongside delay-geometry shifts without a buffer reset;
invalid requests leave all previous movements intact. Retargeting starts
from the actual live state and exact integer ramp endpoints are retained.

The additional ramp state raises metadata by 408 bytes, but does not expand
the 8192-byte sample arena. Angle lookups and coefficient correction are
only needed while edge angles change; static coupling uses the existing
sparse rotations. A real-time Cortex-M7 deadline has not yet been measured.

## 5. Verified host results

- 1–8 ports, fractional reads, arena guards, unequal allocation, invalid
  request rejection, independent delay vectors, retargeting and exact ramp
  endpoints.
- 10,000 random full-range eight-component vectors with up to 14 rotations:
  squared output norm never exceeds squared input norm.
- A single-path impulse FFT (16384 points at 48 kHz, offline): 219.81 Hz before
  and 330.41 Hz after a 3:2 geometric shift (measured ratio 1.50314).
  Fractional interpolation/damping mean the measured ratio is approximate.
- Alternating (negative) feedback yields 110.25 Hz without changing the
  220 Hz round-trip length. An impulse at half master feedback produces
  -5999 / +5999 Q15 on the next return for negative/positive reflection,
  versus zero when master feedback is zero.
- At a 90-degree coupling angle a return travels A -> B -> -A, with
  no duplicate feedback path. Concurrent angle, feedback and delay morphs
  pass norm, retarget, exact endpoint and arena guard tests.
- Eight paths can use the same arena, provided their allocated lengths fit.
  This is not a claim that eight arbitrary low-frequency paths fit or can meet
  the BRAINS audio deadline.

Run `make vector-test vector-spectrum model-vector-test`. The same C vector
core now links into `make firmware` on this branch. All 20 models use 3–5
resonators internally (two or three auxiliary paths plus the principal paths).
Host state is 9248 bytes, including one 8192-byte sample arena; no second
model state or duplicated delay memory is used. Each auxiliary path is tested
for nonzero excitation through feedback, zero return when master feedback
is disabled, and simultaneous pitch/feedback/angle ramps. Target deadline
margin and acoustic realism still require physical validation. See
[the panel control contract](eurorack-interface.md).

Use `make vector-feedback-demo` to generate a five-second original test tone
that expands the resonator network, morphs reflection polarity and geometry,
and then fades the master return to zero. OUT 2 uses the existing all-pass.
