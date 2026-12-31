# Parts that move by themselves

GUIDE-0.22 carries out the seven steps of the [oscillator handoff](oscillator-handoff.md).
Everything here belongs to the live panel. With `bg_panel.alive=0`, or once the
module runs short of time (`thrift`), it fades out within a few milliseconds and
the plain instrument is left, bit for bit in the first case. `w->woken` says how
much is heard. The small parts are in `dsp/lively.h`, tested apart from the models.

| Step | What | Where |
|---|---|---|
| 1 | Van der Pol lips on Stentor, bow hair that sticks and slips on Neuron, a jet with a travel time on Diatom. Plates on Manta and bowls on Mitosis change pitch while they swing far (Duffing). Sunflower spreads large swings over its nodes. | `bg_lip`, `bg_grip`, `bg_jet`, `conduct()`, `respond()` |
| 2 | Three energy bands. Louder is brighter or duller, by model; what is shrill gets damped. | `overtone()` |
| 3 | Feather: one light bridge under both courses, and a pick that catches what still rings. Cochlea: a bridge that is touched and gives back less than it takes. Neuron: a bow that turns through standstill. | `string_run()`, `bg_touch` |
| 4 | Players of Jellyfish, Xylem, Moth and Roots come in, press and stop on their own. Lips lock harder the harder they blow. Pipes share their air and jump up one by one. | `conduct()`, `section_tick()` |
| 5 | A jerk is an accent, a steady sweep is not. Hand and cable are measured apart. Noise and plugging in do nothing. | `respond()` |
| 6 | `tools/bench/run.sh live`: seven played gestures per model. Tadpoles got a restless jet of a quarter period, which moved it away from Earthworm. | `tools/bench/live.c`, `live.py` |
| 7 | Load per step, room in memory. | below |

## Measured

On the host at 96 kHz, noon unless stated. "Before" is commit 17c22fc.

- Lips alone swing at 0.89 of full scale. Pushed with 3, 6, 9 and 12 percent they hold
  on to a note within 2.3, 3.7, 5.3 and 6.9 percent; Adler's formula gives 1.4, 2.7,
  4.1 and 5.4. The formula is for weak, sinusoidal swings, and these are neither.
- Hair lets go at its limit and takes hold again at a third of it.
- The bridge of Cochlea returns two thirds of what it took.
- Without the live panel 30 models at 14 settings give the same samples as before.
- Pitch of the fourteen blown and bowed models over four pressures: 0 cents, and
  Paramecium -4 at the hardest (-2 before).
- Settings whose nearest neighbour is their own model, live panel: 90.3 percent
  (89.0 before). Closest pair while played: 8.1 dB (7.5 before),
  mean distance to the nearest model 11.6 dB (11.3).
- FM sync comes first: whatever moves by itself steps back as sync goes up.

| Worst pair of blocks, emulated instructions | Before | Now |
|---|---:|---:|
| Dandelion | 228,440 | 230,200 |
| Mitosis | 227,160 | 229,360 |
| Moth | 229,760 | 229,280 |
| Manta | 225,800 | 228,040 |
| Neuron | 217,400 | 225,680 |
| Stentor | 179,400 | 185,360 |

The budget is 266,722 cycles; instructions are not cycles. ITCM has 224 bytes left:
new audio code has to replace something, and its name must be in
`target/brains/link_wind.ld`. `tools/bench/boot.py` lists what still runs from AXI; that
is how the row loop of the plates (`pull_row`) was found there. Settings, start-up and visitors are
compiled for size, which made the room.

## Not done

- Roots has no shared body for its two bows: the second one sounds beside the
  body, not through it.
- The virtual courses of Feather are still ringing modes, not strings of their own.
- Anemone keeps its two formant pairs instead of a tract of variable width.
- Mycelium was left as it is, because it was the heaviest on the module.
- None of this has been heard or measured on a module.
