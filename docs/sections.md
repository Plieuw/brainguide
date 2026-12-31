# Four sections on the live panel

| Display | Section | Players including the lead |
| --- | --- | --- |
| Jellyfish | Brass Choir | Three close pitches, slow lip drift |
| Xylem | Air Choir | Two nearby pipes and a fourth near the octave |
| Moth | Chamber Strings | Four bows with independent vibrato and staggered swells |
| Mitosis | Resonant Cluster | A bowl with companions near 1.005, 1.497 and 2.67 times its frequency |

With MORPH CV and the internal modulator at zero, turn MORPH fully left
for the original solo sound. Sweep clockwise to introduce the other players
and widen the tuning. The original MORPH mappings still run. Try a slow
glissando on Moth, then change direction abruptly. The outer voices take
longer to catch the lead. On Mitosis, listen for beating after a single hit.

HARMONICS spreads nearby pitches. BITE increases phase modulation between
neighbours where available. The auxiliary voices run at half the audio rate.
Each section has a different excitation path.

* Jellyfish uses asymmetric lip closure. Pressure pulls each player's phase
  towards the incoming signal. TIMBRE controls the asymmetry.
* Xylem mixes independent filtered air noise into each pipe. Above 24500
  pressure the second harmonic grows. TIMBRE controls turbulence.
* Moth adds a band-limited ramp and a smoothed release to each oscillator.
  Bow direction reverses this component. TIMBRE controls its strength.
* Mitosis stores two quadrature states per mode. Each strike adds a velocity
  impulse. Opening MORPH over a solo tail samples the level once. After
  excitation the modes rotate and decay independently. BITE increases
  transfer between adjacent velocity states. With transfer fraction k,
  the pair sum stays fixed and the difference shrinks by a factor 1 - 2k
  before rounding. Energy cannot grow from this exchange.

The three sustained sections follow the measured lead level. The stereo sum
enters the existing space processor. Thrift mode drops the section before
the main model. The reference engine with the live panel disabled keeps
the solo models.

Run `make section-test` to check selection, independent voices, slide lag,
stroke reversal, modal exchange, decay, overload fallback and reset.
