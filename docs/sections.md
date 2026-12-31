# Seven sections on the live panel

| Display | Section | Players including the lead |
| --- | --- | --- |
| Jellyfish | Brass Choir | Three close pitches, slow lip drift |
| Xylem | Air Choir | Three nearby pipes and a fourth near the octave |
| Moth | Chamber Strings | Four bows with independent vibrato and staggered swells |
| Mitosis | Resonant Cluster | A bowl with companions near 1.005, 1.497 and 2.67 times its frequency |
| Roots | Bass Section | A second low bow with slow pitch drift |
| Feather | Plucked Ensemble | The original two strings plus three virtual pairs |
| Manta | Metal Orchestra | The steel sheet plus three inharmonic plate modes |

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

* Roots uses a slower, darker bow beside the main string. Both hear the
  shared lead output. The low companion oscillator inside the lead still
  tracks half the fundamental.
* Feather staggers three additional pairs in stroke order. TIMBRE changes
  the time between pairs. HARMONICS adjusts each beat rate. Multiplying
  one ringing mode by a slow cosine produces two sidebands equidistant
  from the centre of each pair. The pairs exchange energy through a common
  junction driven by the measured response and attack. For repeated attacks
  hold a gate and move BITE near its positive limit.
* Manta uses three coupled plate modes near 0.874, 1.351 and 2.357 times
  the note. For the strongest comparison set MORPH before striking.

The four sustained sections follow the measured lead level. The stereo sum
enters the existing space processor. Thrift mode drops the section before
the main model. The reference engine with the live panel disabled keeps
the solo models.

Run `make section-test` to check selection, independent voices, slide lag,
stroke reversal, modal exchange, decay, overload fallback and reset.

## Coupling across the thirteen models

At each control tick the live engine reads the preceding block's energy,
phase error or contact state. The resulting changes leave the lead pitch
increment alone. The following paths are additional to the seven sections.

| Models | Interaction |
| --- | --- |
| Stentor, Jellyfish | Pressure pulls a slightly detuned companion towards twice or four times the lip frequency. |
| Anemone, Roots | The lead phase is compared with twice the throat or low string phase for subharmonic locking. |
| Neuron, Moth | The bow companion runs just above or below the octave. Contact movement changes the beat rate. |
| Diatom, Xylem | Pressure scales a separate turbulent noise envelope. Diatom responds faster. |
| Mitosis, Sunflower | Mitosis exchanges velocity between quadrature modes. Sunflower mixes two grid velocities according to measured vibration and hand motion. |
| Cochlea | Above the bridge threshold the square of excess vibration increases jawari buzz. |
| Feather, Mycelium | Contact opens Feather's junction. A slower response to vibration and residual energy narrows Mycelium's junction. |

At thrift 1 the extra interactions stop. The original model and its tuning
continue. The section test exercises all thirteen paths, checks constant lead
pitch and resets the coupling state on model changes.
