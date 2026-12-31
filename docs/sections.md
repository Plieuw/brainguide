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

HARMONICS spreads the nearby pitches. TIMBRE shapes the harmonic content
of the extra voices. BITE increases phase modulation between neighbours
when the jack is available for that function. LEVEL and articulation reach
all players through the lead's measured output.

One physical model drives a chain of lightweight phase-modulated voices
at half the audio rate. They have separate phases, pitch trajectories and
envelopes, sharing the lead's excitation level. The chain is feed-forward,
with no return into the main waveguide. The stereo sum enters the existing
space processor. Thrift mode drops the section before the main model.
The reference engine with the live panel disabled keeps the solo models.

Run `make section-test` to check model selection, independent voices,
glide lag, overload fallback and reset.
