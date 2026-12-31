# Playing with motion

With the live panel enabled, the 30 models respond to the speed and direction
of the controls. Try a slow sweep followed by a quick reversal over the same
range. Park the controls to let the extra motion decay.

* TIMBRE and BITE move the fast contact response. With a sync cable on a
  hard-sync model, FM keeps its original sync function.
* HARMONICS and MORPH move the slower body response and temporarily change
  waveguide scattering. On uniform grids they also exchange velocity between
  two pickups. The loaded tabla skips that exchange.
* A quick LEVEL swell during a held wind or bowed note renews the onset.
  Struck notes keep ringing without a second strike. High pressure adds a
  contact offset that persists until LEVEL drops through a lower threshold.
* Pitch movement leaves a signed trace in the body response. The existing
  pitch and glide paths still set the frequency.

The two responses use the destinations, signs and time constants in
`gestures[]`. For example, violin moves bridge buzz and comb colour, while
cello moves colour and focus. Pressure affects the existing contact destination.
The bow friction solver and wind register thresholds are unchanged.

At 1500 Hz a one-eighth follower tracks each manual input. The first 160
counts of tracking error are ignored. Internal sources on empty TIMBRE and
MORPH jacks do not trigger gestures. Gate closure clears motion on the next
control tick. At thrift 1 the extra junction and pickup exchange stops.
At higher thrift settings the whole motion pass stops.

Run `make gesture-test` for the control regression and
`sh tools/bench/run.sh load` for the emulated instruction budget.

## Playing direction and response

On Feather and the bowed models, repeated note attacks alternate direction.
A pronounced signed contact gesture at the attack overrides the alternation.
Feather swaps which member of its string pair speaks first. Bows reverse
the velocity applied to the friction law. On Anemone, sweep Mouth to move
the first two formants in opposite directions. A throat oscillator near
half the playing frequency modulates the lips and hears the bore return.

Live controls use individual slew rates and smoothing times. At 1500 Hz
the initial smoothing divisors are 4 ticks for pick position, 5 for lip
distortion, 9 for bridge buzz, 35 for Anemone's mouth size and 96 for
body focus. Larger changes also encounter slew limits. MORPH retains its
model mappings without slowing down the entire panel.

## Additional gestures

* On Feather hold a gate and take positive BITE past 75% of its positive
  range. Tremolo accelerates from 6 to about 17 strokes per second. The
  pair stays in place, alternating softer and stronger strokes. Pick position
  and tone shape how quickly the flexible pick follows and releases the string.
* On Anemone, the extremes of Breath close the tongue briefly at the crest
  of the flutter cycle. External hard sync progressively attenuates the
  throat voice to preserve the harmonic ridge.
* Hand movement uses the 5 ms follower. External CV uses the change since
  the preceding control tick with a 96-count dead band. Both feed the
  signed gesture before the macro position saturates. A patched FM jack
  retains its existing attenuverter or hard-sync assignment.
