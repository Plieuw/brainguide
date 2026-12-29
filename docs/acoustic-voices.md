# Acoustic voices (GUIDE-0.6-acoustic-dev)

Goal: models that differ clearly yet sound acoustic. At 220 Hz the twenty
GUIDE-0.5 models were measurably close: Violin and Glass Bow differed by only
1.3 dB RMS over 16 harmonics, and open flutes had almost no even harmonics.

A voice is an optional layer. Sixteen models have none and render
sample-identical output to GUIDE-0.5.

| Stage | Purpose |
| --- | --- |
| Phase distortion | Bends the phase of the exciter sine only. Depth follows breath, so louder is brighter; the bore still filters it. The knee never gets shorter than three samples. |
| Feed-forward comb | Subtracts a second position on the same travelling wave: bow point, mouthpiece or tone-hole position. No extra memory. |
| Body | Up to four fixed two-pole resonances that do not follow pitch. |
| Onset | Decaying noise and PD offset: chiff, lip or bow scrape. |

| Voice | Settings |
| --- | --- |
| Trumpet | Deep PD, bell formants near 0.5, 1.2, 2.3 and 3.6 kHz |
| Recorder | Mild PD restores the octave of an open pipe, noisy chiff |
| Violin | Strong comb near the bow point; 280, 460, 560 Hz and a broad 2.6 kHz hill |
| Singing Bowl | Replaces Glass Bow; see below |

## Singing Bowl

A felt mallet pulse drives six decaying modes near 1 : 2.76 : 5.2 : 8.3. The
two lowest are split pairs, so they beat slowly. They are resonators, not
waveguides; a closed waveguide adds a little air cavity. PRESSURE sets the
strike, tone and pressure the mallet hardness. The bowl keeps ringing after
the gate closes. Rubbing the rim is not modelled.

## Limits

Values are hand-voiced starting points, not measurements of real instruments,
and need listening. The planned FM input could control PD depth, but no panel
CV is connected yet. The heaviest model takes about 1540 emulated instructions
per sample; the budget is 8333 cycles at 400 MHz. Real cycles are unmeasured.
