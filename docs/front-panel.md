# Front panel, materials and display

**FREQ and V/OCT always set pitch and nothing else.** No other control moves the
note; `make panel-test` allows at most 12 cents at the end of any knob. Struck solids may bend while
they ring, as real drums and gongs do; they settle on the asked pitch.

| Control | Role |
| --- | --- |
| FREQ, V/OCT | Tune |
| HARMONICS + CV | What the object is: body, bore, stiffness, coupling |
| TIMBRE | How it is played: lip, reed, bow or pluck point |
| MORPH | How it behaves over time: growl, bloom, ring, sustain |
| FM knob (BITE) | An extreme colour: blare, grit, jawari, beat. With a cable it scales the FM input instead |
| TIMBRE / MORPH attenuverter | With a cable: CV depth. Without: how much of the internal source of this model comes in, see below |
| LEVEL | Breath, bow force or stroke strength |
| TRIG | New note; earlier strings keep ringing |

Noon is exactly the plain instrument. Both ends go well past it.

| Model | HARMONICS | TIMBRE | MORPH | BITE | String or bore | Body |
| --- | --- | --- | --- | --- | --- | --- |
| Trumpet | Mute | Lip | Growl | Blare | yellow brass | yellow brass |
| Trombone | Bell | Lip | Plunger | Rasp | nickel silver | yellow brass |
| Flugelhorn | Velvet | Air | Bloom | Duet | gold brass | gold brass |
| Tuba | Bore | Lip | Pedal | Blat | nickel silver | nickel silver |
| Recorder flute | Window | Breath | Chiff | Split | pearwood | pearwood |
| Panflute | Pipe | Air | Puff | Hollow | bamboo | bamboo |
| Clarinet | Register | Reed | Flutter | Squawk | grenadilla | grenadilla |
| Transverse flute | Embouchure | Air | Tongue | Sing | silver | silver |
| Brass Reed | Throat | Reed | Drone | Snarl | yellow brass | yellow brass |
| Breath Prism | Vowel | Whisper | Choir | Voice | glass | glass |
| Guitar | Wire | Pluck | Sustain | Fret | nylon | cedar |
| Violin | Body | Bow point | Rosin | Grit | steel | spruce |
| Cello | Body | Ponticello | Swell | Grit | steel | maple |
| Contrabass | Body | Bow point | Growl | Rattle | gut | spruce |
| Sitar | Sympathy | Mizrab | Sustain | Jawari | steel | gourd |
| Mandolin | Courses | Pick | Sustain | Metal | phosphor bronze | maple |
| Viola | Wood | Bow point | Halo | Husk | gut | cedar |
| Hollywood Boombass | Mass | Hammer | Decay | Rumble | wound bronze | birch |
| Singing Bowl | Alloy | Mallet | Ring | Beat | bell bronze | bell bronze |
| Gravity Harp | Gravity | Pluck | Sustain | Shimmer | piano wire | aluminium |
| Kick | Depth | Beater | Decay | Punch | felt on skin | poplar |
| Snare | Drum | Stick | Ring | Wires | coated skin | steel |
| Tom | Shell | Mallet | Ring | Bend | skin | maple |
| Tabla | Paste | Finger | Ring | Palm | loaded skin | copper |
| Crash | Alloy | Stick | Swell | Sizzle | thin bronze | air |
| Ride | Bell | Stick | Ring | Rivets | thick bronze | air |
| Tam tam | Bronze | Mallet | Swell | Crawl | hammered bronze | air |
| Steel Sheet | Flex | Hand | Thunder | Rattle | sheet steel | air |
| Anvil | Block | Hammer | Ring | Chain | forged iron | oak |
| Coil | Winding | Pluck | Sway | Slap | spring steel | tin |

Each knob reaches up to three of sixteen engine targets; see `macros[]` in
`core/wind.c`. Values are smoothed every 32 samples.

## What the attenuverters let in without a cable

Each model has two sources of its own. A cable in the TIMBRE or MORPH input
replaces them. At noon nothing comes in; left and right differ.

| Model | TIMBRE lets in | MORPH lets in |
| --- | --- | --- |
| Trumpet | Env | LFO |
| Trombone | Phase | LFO |
| Flugelhorn | Drift | Shift |
| Tuba | Env | Shift |
| Recorder flute | LFO | Ring mod |
| Panflute | Noise | Env |
| Clarinet | LFO | Phase |
| Transverse flute | Drift | Shift |
| Brass Reed | Env | Ring mod |
| Breath Prism | Drift | Shift |
| Guitar | Dice | Shift |
| Violin | LFO | Noise |
| Cello | Drift | Env |
| Contrabass | Env | Osc |
| Sitar | Env | Phase |
| Mandolin | LFO | Ring mod |
| Viola | Drift | Shift |
| Hollywood Boombass | Osc | Env |
| Singing Bowl | Dice | Ring mod |
| Gravity Harp | LFO | Drift |
| Kick | Dice | Phase |
| Snare | Dice | Noise |
| Tom | Dice | Shift |
| Tabla | Dice | Env |
| Crash | Dice | Ring mod |
| Ride | Dice | Shift |
| Tam tam | Dice | LFO |
| Steel Sheet | Drift | Noise |
| Anvil | Dice | Env |
| Coil | Dice | LFO |

Env falls after each note. LFO swings, for some models only after a while. Drift
wanders slowly. Dice takes a new value at every stroke. These four move the knob
itself, so the feedback network and the organism follow. Noise, ring modulator,
pitch shifter, phase modulator and oscillator (`dsp/twist.c`) are tuned to the
note and sit before the feedback network; what they make goes round there and
back into the instrument, and turning them up opens that way further. Left and
right choose other ratios. Models that sounded alike got different partners.
The saw and square, and the saw that seeds the bowed strings, are band-limited
with BLEP (`dsp/blep.h`): about 35 dB less aliasing. `make source-test` checks all sixty.

## Three feedback points inside

Between the places below run three more feedback loops, each through two all-pass
filters (`dsp/knots.c`). A loop opens only when **both** its knobs leave noon, by
their product: turned the same way the sound comes back as it is, opposite ways
inverted. The two other knobs bend its filters. The sound of each loop turns the
filters of the next one, in a ring, so the three act as one nonlinear whole.
One knob alone never opens them. In struck models they die out within seconds,
or no note would ever end.

| Model | First | Second | Third |
| --- | --- | --- | --- |
| Trumpet | HARM + TIMBRE: body to breath | HARM + MORPH: side to main | TIMBRE + BITE: main to far |
| Trombone | HARM + BITE: main to breath | TIMBRE + MORPH: body to side | HARM + MORPH: far to main |
| Flugelhorn | HARM + MORPH: body to main | TIMBRE + BITE: far to breath | HARM + TIMBRE: main to side |
| Tuba | HARM + BITE: body to breath | TIMBRE + MORPH: main to far | HARM + TIMBRE: side to main |
| Recorder flute | HARM + TIMBRE: main to breath | MORPH + BITE: body to far | TIMBRE + MORPH: side to main |
| Panflute | TIMBRE + BITE: body to main | HARM + MORPH: main to breath | HARM + TIMBRE: far to side |
| Clarinet | HARM + BITE: main to breath | HARM + TIMBRE: far to main | TIMBRE + MORPH: body to side |
| Transverse flute | HARM + MORPH: body to breath | TIMBRE + BITE: main to side | MORPH + BITE: far to main |
| Brass Reed | HARM + TIMBRE: main to breath | MORPH + BITE: side to main | HARM + MORPH: body to far |
| Breath Prism | TIMBRE + MORPH: body to main | HARM + BITE: far to breath | HARM + TIMBRE: main to side |
| Guitar | HARM + TIMBRE: body to main | TIMBRE + BITE: side to far | HARM + MORPH: main to side |
| Violin | TIMBRE + BITE: main to bow | HARM + MORPH: body to side | HARM + TIMBRE: far to main |
| Cello | HARM + MORPH: main to bow | HARM + BITE: side to main | TIMBRE + MORPH: body to far |
| Contrabass | HARM + BITE: body to bow | HARM + TIMBRE: main to far | MORPH + BITE: side to main |
| Sitar | HARM + BITE: main to side | TIMBRE + MORPH: body to main | HARM + TIMBRE: far to side |
| Mandolin | HARM + MORPH: body to main | HARM + TIMBRE: main to far | TIMBRE + BITE: side to main |
| Viola | HARM + TIMBRE: body to bow | TIMBRE + MORPH: far to main | HARM + BITE: main to side |
| Hollywood Boombass | MORPH + BITE: body to main | HARM + TIMBRE: side to main | HARM + BITE: main to far |
| Singing Bowl | HARM + MORPH: body to main | HARM + TIMBRE: main to side | TIMBRE + BITE: far to main |
| Gravity Harp | HARM + BITE: side to main | HARM + MORPH: body to far | TIMBRE + MORPH: main to side |
| Kick | HARM + MORPH: body to main | TIMBRE + BITE: side to far | HARM + BITE: main to side |
| Snare | HARM + BITE: main to side | HARM + TIMBRE: body to far | TIMBRE + MORPH: far to main |
| Tom | HARM + TIMBRE: side to main | MORPH + BITE: body to side | HARM + MORPH: main to far |
| Tabla | TIMBRE + BITE: main to far | HARM + MORPH: side to main | HARM + TIMBRE: body to side |
| Crash | HARM + BITE: body to main | TIMBRE + MORPH: main to side | HARM + TIMBRE: far to main |
| Ride | HARM + MORPH: main to far | TIMBRE + BITE: body to main | MORPH + BITE: side to far |
| Tam tam | MORPH + BITE: body to main | HARM + TIMBRE: main to side | HARM + MORPH: far to main |
| Steel Sheet | TIMBRE + MORPH: side to far | HARM + BITE: body to side | HARM + TIMBRE: main to far |
| Anvil | HARM + TIMBRE: main to side | HARM + BITE: far to main | TIMBRE + MORPH: body to far |
| Coil | HARM + MORPH: body to main | TIMBRE + BITE: main to far | HARM + BITE: side to main |

Main is the string, bore or strike point, side and far two side resonators or
pickup points, body what leaves the instrument. `make knots-test` measures every
pair in every model.

## Materials

`materials[]` sets high-frequency loop loss, string ring time, string stiffness,
body bandwidth and surface noise. Stiffness uses two all-pass sections in the
string loop: at 220 Hz the sixth partial of the piano-wire harp is about 35
cents sharp, nylon about 1. In real wind instruments the wall material matters
far less than the bore; here it is an exaggerated artistic control. Values
follow the usual order between materials and are not measurements.

## Five overlapping notes

`bg_wind_note()` hands the ringing string to an extended Karplus-Strong loop
(`dsp/string_tail.c`) and starts a clean one. Four tails and the played note
share one bridge and body. The quietest tail gives way to a sixth note. The bowl
keeps five sets of modes instead. Winds stay monophonic.

## Force: TRIG and LEVEL

TRIG is not only a gate. Its height is the force of the stroke, taken over the
first 1.3 ms, or up to 4 ms while it still rises. An ordinary gate near 5 V is an
ordinary stroke, lower is softer, higher goes past what the instrument can take.
A slow rise is a soft stroke. A sudden step up on top of a held gate strikes
again. Blown and bowed models follow the voltage for as long as it is held;
struck models keep the force of their stroke. LEVEL sets how hard the player
leans and multiplies with TRIG. It reaches natural playing near 3.6 V and the
end near 8 V. These voltages assume an input full scale of 8 V, not measured.

Past natural the instrument does not get much louder (about 1 to 2 dB), it
changes:

| Family | On the way | At the end |
|---|---|---|
| Winds | two notes fight, then the pipe breaks to a higher partial | the next partial; falls back later than it broke |
| Bowed | a whistling harmonic | the string skips periods and growls below its note |
| Plucked | starts sharp and falls into tune | one partial sings on by feedback while the gate is held |
| Bowl | the mallet stays on the rim | the bowl is rubbed and keeps singing |
| Solids | the stick rebounds | skins, plates and coil feed back while the gate is held |

`make force-test` measures all of this.

## Another world

Noon is exactly the plain instrument. From there each knob also pulls the sound
into `dsp/warp.c`: two delay lines and up to six all-pass filters in one strong
feedback loop, tuned to the note. What comes out also goes back into the bore,
string or grid. Four wirings are divided over the models; two use plain delay
lines instead of all-pass filters. The coefficients can follow the sound itself,
and every round trip can come back higher or lower. The side resonators of the
vector waveguide now change length by an octave and a half either way, and their
coupling runs from inverted to several times the original. The amount grows with
the square of the knob: up to halfway the pitch stays within 20 cents, and beyond
that it may go anywhere. Each knob has its own destination: HARMONICS bends the
partials and the geometry, TIMBRE adds very short loops, MORPH the longest loops
that climb or sink, FM drives the instrument from inside.

## One organism

The knobs have the same roles in every model: HARMONICS is the body, TIMBRE the
touch, MORPH time and FM tension. Each pair of knobs opens something neither
does alone. Behind them `core/organism.c` runs eight coupled organs: those four
plus breath, loudness, brightness and space. They listen to the knobs, to the
force of playing, to the sound that comes out and to all 23 parameters, and all
parameters listen to them. Every model has its own fixed wiring. Mostly the network
stretches and shrinks what the knobs already do, so each knob keeps its own
direction. At noon it is silent. The further the knobs go, the more it moves by itself, slower
with MORPH to the right.

## Third bank: struck solids

`dsp/solid.c` simulates grids of masses and springs in time steps (FDTD): 256
nodes for a skin, 143 to 154 for a plate, 6 to 40 for a bar and 60 for a coil.
Nothing sets the partials; they follow from the grid. The tests find 1 : 1.59 :
2.1 : 2.3 for a skin and 1 : 2.75 : 5.2 for a free bar, as theory says. Louder
strokes stretch the object, so drums bend down and gongs crawl. Snare wires and
rivets are loose masses that collide with it. Notes above a grid's range fold
down by octaves. OUT 1 and OUT 2 listen at different points.

## Reverb

`dsp/space.c`: sixteen delay lines of 42 to 151 ms that all feed each other
through a 16 x 16 matrix, at half rate. From 0.12 s in a box of a few
milliseconds to about 28 s in a huge hall; the last tenth of DECAY goes past
unity and sustains itself without running away. `make space-test` measures it.
If the processor load passes 90 percent the reverb switches off and says so.

## Loudness

`tools/level_models.py` measures every model at seven octaves (BS.1770 weighting,
loudest 200 ms) and writes one correction table. Model means differ by about 4 dB
at most, mainly at the ends of the range. One soft ceiling follows, after the
reverb. The converter then gets 27000 of 32767: about 5 V peak if full scale is
the published 6.2 V. Not measured on a module.

## Display

`ui/vector_display.c` draws one moving vector scene per model on the 128 x 64
display. All four knobs, loudness, attacks and the number of notes shape it. A
turned knob shows its name and position for a moment. Audio runs in the DMA
interrupt and the display in the foreground, so drawing cannot delay sound.

## Inputs

`ui/controls.c` turns readings into playing; `target/brains/main.c` takes them.
All fifteen inputs are read before every audio block, 1500 times a second.

| Input | Behaviour |
| --- | --- |
| FREQ | One octave down to one octave up, with a resting place at noon |
| V/OCT | One volt an octave; 0 V is C3, or for the struck bank its natural note. A note too low for a model plays an octave higher |
| TRIG, cable in | Winds and bows sound while it is high, at least 80 ms. Strings and bowl strike |
| TRIG, no cable | Winds and bows sound continuously. A pitch step of over half a semitone strikes strings and bowl |
| V/OCT with TRIG on strings | A step waits for the trigger, so the ringing note does not jump. Bends under 0.8 semitone are followed |
| LEVEL | With a cable: breath, bow force or stroke. Without: a steady middle |
| MODEL CV | Shifts up or down from the button's choice. With TRIG in use it changes only on a trigger |
| BANK / MODEL | Next bank, same slot / next slot, on letting go. Both: strike |
| MODEL held | HARMONICS, TIMBRE, MORPH and FM set reverb size, tone, decay and mix. Afterwards a knob waits until it is turned back to its old position |
| BANK held | Shows the processor load |

Plug detection exists for TRIG, LEVEL, TIMBRE, FM and MORPH. The module's own
calibration is read from its settings memory and never written; implausible
values are refused and stock defaults used, with NO CAL on the display. If the
converters fail, NO KNOBS shows and everything stays at noon.

## Status

Everything on the panel is connected in the firmware and tested against a
register model. **Nothing has run on a module.** Pins, scaling and the jack
selector come from BRAINIAC. The MODEL CV scale is our own guess.

## Simulator

`sh sim/build.sh` compiles the same engine and display to WebAssembly and writes
one page, `build/sim/index.html`. It needs clang and lld.
