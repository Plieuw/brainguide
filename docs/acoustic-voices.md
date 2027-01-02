# Acoustic voices (GUIDE-0.43-96K)

Names below are the instruments the models take their physics from. On the
module each has the name of what the display draws; [front panel](front-panel.md)
lists both.

Goal: models that differ clearly yet sound acoustic. At 220 Hz the twenty
GUIDE-0.5 models were measurably close: Violin and Glass Bow differed by only
1.3 dB RMS over 16 harmonics, and open flutes had almost no even harmonics.

Every model now has its own voice, one `BODY` line in `core/models.h`.

| Stage | Purpose |
| --- | --- |
| Phase distortion | Bends the phase of the wind exciter sine. Depth follows breath, so louder is brighter; the bore still filters it. The knee never gets shorter than three samples. |
| Odd-only PD | Closed pipes (Panflute, Clarinet, Brass Reed) bend both half cycles alike, which leaves only odd harmonics. |
| Feed-forward comb | Subtracts a second position on the same travelling wave: bow or pluck point, mouthpiece or tone hole. No extra memory. |
| Body | Up to four fixed two-pole resonances that do not follow pitch. |
| Onset | Decaying chiff, lip noise or bow scrape. Plucked models get a pick or finger knock on the body. |
| Level | Make-up gain after the body with a soft ceiling, so a note that lands on a formant does not clip. |

| Family | What separates the members |
| --- | --- |
| Brass | Bell formants move down from Trumpet to Trombone; Flugelhorn has shallow PD and a breathy, slower start |
| Flutes | Recorder has a hard chiff; Transverse flute a stronger octave and air; Panflute is stopped and very breathy |
| Reeds | Clarinet is hollow; Brass Reed has the nasal 1 and 2.9 kHz peaks of a shawm |
| Breath Prism | Vowel-like formants (0.69, 1.18, 2.6, 3.4 kHz) instead of a second flute |
| Bowed | Air and wood modes scale with body size: Violin, Viola, Cello, Contrabass |
| Plucked | Guitar is brighter with a box thump; Sitar rings longer with high jawari formants; Mandolin, Boombass and Gravity Harp have their own bodies |

`make voice-test` checks that closed pipes stay odd, open pipes keep their
octave, normal playing does not clip, and no two models come within 3 dB RMS of
each other over 16 harmonics at 200 Hz.

## Singing Bowl

A felt mallet pulse drives six decaying modes near 1 : 2.76 : 5.2 : 8.3. The
two lowest are split pairs, so they beat slowly. They are resonators, not
waveguides; a closed waveguide adds a little air cavity. PRESSURE sets the
strike, tone and pressure the mallet hardness. The bowl keeps ringing after
the gate closes. Rubbing the rim is not modelled.

## The creature moves the sound

`core/critter.c` gives every model up to three movements, at the rates its
drawing uses and on the same clock: slow at rest, about four times as fast when
it plays loud. The jellyfish swells and darkens with its bell, the neuron gets a
bright spark that runs past, the fern opens after each pluck. A touch counts as
well: the heart answers with a second, softer beat (sooner when played faster)
and the beetle runs off after a knock. Movements change timbre and loudness,
not pitch. They are worked out about 1500 times a second, not per sample.

## Limits

Values are hand-voiced starting points, not measurements of real instruments,
and need listening. The heaviest
audio block, reverb included, takes about 237,000 emulated instructions against
266,700 cycles, which is close. Real cycles are unmeasured.

Overblowing is not modelled. Materials, stiffness, overlap and knobs are in
[front-panel.md](front-panel.md).

## Folds inside one cycle

Fifteen models fold their wave (`dsp/fold.c`). The shaper keeps track of how high the last
cycle came and how long it lasted, and only works within that. A held note therefore
stays exactly periodic: its own partials change, nothing else is added, soft and loud
fold alike, and it does not get higher than it was.

| Model | Fold | Where | Knob |
| --- | --- | --- | --- |
| Earthworm | turns back at its own height | in the feedback | FM |
| Jellyfish | the wave points out which part of its own cycle is heard | in front | FM |
| Anemone | turns back at its own height | in the feedback | FM |
| Diatom | turns back at its own height | in front | HARMONICS |
| Paramecium | turns back at its own height | in the feedback | MORPH |
| Lamprey | turns back at its own height | in front | FM |
| Vocal Folds | turns back at its own height | in front | FM |
| Fern | the cycle is read forward and back, three times | in front | FM |
| Neuron | turns back at its own height | in front | HARMONICS |
| Amoeba | the wave points out which part of its own cycle is heard | in front | MORPH |
| Flytrap | the cycle is read forward and back, twice | in front | MORPH |
| Dandelion | turns back at its own height | in front | TIMBRE |
| Toadstool | the wave points out which part of its own cycle is heard | in front | MORPH |
| Manta | turns back at its own height | in front | HARMONICS |
| Tendril | the cycle is read forward and back, three times | in the feedback | FM |

All are closed with the knob at noon. Under heavy load they close
together with the feedback points.
