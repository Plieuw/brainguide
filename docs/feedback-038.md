# GUIDE 0.38 feedback return

Base commit 14c6a1a. The shaper runs once per Warp network step (48 kHz).
It sits between the existing energy guard and the physical model. The same
return feeds bore pressure, string injection or grid force. The stereo
output and the internal delay feedback coefficient are unchanged in code.
There is one curve per model instance, shared by its resonators.

For the signed, guarded return x, the result approximates

    A tanh(x (1 + D |back| room / 64) / A)

Here back and room are normalized to unity. D is the model's Q6 increment
in core/wind.c. Pressure increases it for Roots, Anemone and Moth. Energy
exchange reduces it for Mycelium, Feather and Cochlea. An active section
reduces the increment in proportion to its mix. Stentor starts at 4/64.
At release the existing gate logic still withdraws the return from struck
models. A closed network stays silent.

A is 8192 for Lamprey, Mitosis, Manta, Mycelium and Tendril, 16384 elsewhere.
The odd lookup uses 65 Q14 samples with linear interpolation. Neither a
bounded return nor a gain below one in an individual delay proves that the
whole coupled system decays. Some patches sustain after release.

## Repeat the comparison

Run from the root of each checkout using the same benchmark source.
For the original revision, substitute the absolute path to the new
tools/bench/return.c while keeping the original core and dsp files.

    mkdir -p build
    cc -O2 -I. tools/bench/return.c core/*.c dsp/*.c -lm -o build/return
    build/return > build/return.csv
    make gill-test

Each model plays its reference pitch with two opposite settings of
HARMONICS and BITE, high TIMBRE and MORPH, and the live panel enabled.
The first second measures return and left output. The last 100 ms of the
following second measure the left tail with the gate off and controls
still up. Values are sample units. Compare RMS with 20 log10(new/old).

In this pair of settings the median change in return RMS across 30 models
was +0.84 dB. Manta's return peak fell from 9929 to 7129 and its RMS rose
0.34 dB. Beetle was an outlier at +6.66 dB return RMS and -1.35 dB output
RMS. Check that patch on hardware before treating the change as a release.
The measured return includes the response of the entire loop.

For Beetle, repeating the two gestures on a 3 by 4 TIMBRE and MORPH grid
(8000, 19000, 30000 by 4000, 13000, 22000, 31000) put the largest return
change at the upper corner. Ten of twelve pairs stayed below +1 dB.
The last 100 ms of the decay varied substantially at some positions.

The Cortex-M7 instruction benchmark (sh tools/bench/run.sh load) measured
a median increase of 0.67% in worst-pair counts across models. Dandelion
had the largest count in both builds, from 236320 to 238000. These are
emulated instructions, not hardware timing measurements.
