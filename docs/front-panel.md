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

Noon is exactly the plain instrument. Both ends go far past it: ring time,
body size and width, playing point, geometry, stiffness and hardness move twice
as many octaves as before GUIDE-0.7, and every other amount covers twice the
way, up to its own end. FREQ keeps its range, and so does the reverb.

Each model has the name of what the display draws. The second column says which
instrument its physics comes from.

| Model | Sound of | HARMONICS | TIMBRE | MORPH | BITE | String or bore | Body |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Stentor | trumpet | Mute | Lip | Growl | Blare | yellow brass | yellow brass |
| Earthworm | trombone | Bell | Lip | Plunger | Rasp | nickel silver | yellow brass |
| Jellyfish | flugelhorn | Velvet | Air | Bloom | Duet | gold brass | gold brass |
| Anemone | didgeridoo | Tree | Mouth | Stream | Voice | eucalyptus | eucalyptus |
| Diatom | recorder flute | Window | Drift | Chiff | Split | pearwood | pearwood |
| Xylem | panflute | Pipe | Air | Puff | Hollow | bamboo | bamboo |
| Paramecium | clarinet | Register | Reed | Flutter | Squawk | grenadilla | grenadilla |
| Tadpoles | transverse flute | Embouchure | Air | Tongue | Sing | silver | silver |
| Lamprey | lip and reed | Throat | Reed | Drone | Snarl | yellow brass | yellow brass |
| Vocal Folds | jet and reed | Vowel | Whisper | Choir | Voice | glass | glass |
| Fern | guitar | Wire | Pluck | Sustain | Fret | nylon | cedar |
| Neuron | violin | Body | Bow point | Rosin | Grit | steel | spruce |
| Tree Rings | cello | Body | Ponticello | Swell | Grit | steel | maple |
| Roots | contrabass | Body | Bow point | Growl | Rattle | gut | spruce |
| Cochlea | sitar | Sympathy | Mizrab | Sustain | Jawari | steel | gourd |
| Feather | mandolin | Courses | Pick | Sustain | Metal | phosphor bronze | maple |
| Moth | viola | Wood | Bow point | Halo | Husk | gut | cedar |
| Amoeba | hollywood boombass | Mass | Hammer | Decay | Rumble | wound bronze | birch |
| Mitosis | singing bowl | Alloy | Mallet | Ring | Beat | bell bronze | bell bronze |
| Mycelium | gravity harp | Gravity | Pluck | Sustain | Shimmer | piano wire | aluminium |
| Heart | kick | Depth | Beater | Decay | Punch | felt on skin | poplar |
| Fishbone | snare | Drum | Stick | Ring | Wires | coated skin | steel |
| Tortoise | tom | Shell | Mallet | Ring | Bend | skin | maple |
| Flytrap | tabla | Paste | Finger | Ring | Palm | loaded skin | copper |
| Dandelion | crash | Petals | Fold | Seed | Wind | thin bronze | air |
| Toadstool | rubber mallet on soft wood: boing | Hat | Boing | Trip | Hop | soft wood | cap |
| Sunflower | tam tam | Bronze | Mallet | Swell | Crawl | hammered bronze | air |
| Manta | steel sheet | Flex | Hand | Thunder | Rattle | sheet steel | air |
| Beetle | anvil | Block | Hammer | Ring | Chain | forged iron | oak |
| Tendril | coil | Winding | Pluck | Sway | Slap | spring steel | tin |

Each knob reaches up to three of sixteen engine targets; see `macros[]` in
`core/wind.c`. Values are smoothed every 32 samples.

## The attenuverters HARMONICS does not have

HARMONICS has a CV input and no attenuverter, and the module cannot tell whether there is a
cable in it. Hold MODEL and it has two:

| With MODEL held | Sets | Starts at |
| --- | --- | --- |
| TIMBRE attenuverter | how far the HARMONICS cable reaches, either way round | half |
| MORPH attenuverter | how much of a third source inside moves HARMONICS | nothing |

Let go of MODEL and both knobs do what they did, without a jump. Both settings belong to the whole
module, not to one model, and are remembered when it is switched off.

A cable, and the source inside, move HARMONICS a share of the way that is *left* to the end
they move to. With the knob at noon they reach as far up as down; with the knob near one end they
mostly reach the other way, and they never run into the end and stay there. 5 V is all of it; up to GUIDE-0.40
4 V went all the way and was added to the knob, so half of it was often lost. Below about 0.25 V is nothing,
and from there it starts without a step.

## What the attenuverters let in without a cable

Each model has two sources of its own. A cable in the TIMBRE or MORPH input
replaces them. Left and right differ. The three attenuverters snap to nothing over
a wide middle, 15 percent of the way from noon to either end. From there the
knob is gentle and then goes all the way, for a cable, for the FM knob and for the sources
inside (0.11 to 0.15 stopped at half, and at a quarter inside). Where a source would only make noise or
silence it stops earlier: TIMBRE at half in Xylem, Neuron, Amoeba, Fishbone and Beetle; MORPH at
half in Neuron, Heart and Fishbone and at three eighths in Amoeba, Flytrap, Manta and Beetle. The display shows the turn of the knob itself.

| Model | TIMBRE lets in | MORPH lets in | HARMONICS lets in, with MODEL held |
| --- | --- | --- | --- |
| Stentor | Env | LFO | Drift |
| Earthworm | Phase | LFO | Env |
| Jellyfish | Drift | Shift | LFO |
| Anemone | LFO | Osc | Drift |
| Diatom | LFO | Ring mod | Drift |
| Xylem | Noise | Env | LFO |
| Paramecium | LFO | Phase | Drift |
| Tadpoles | Drift | Shift | Env |
| Lamprey | Env | Ring mod | LFO |
| Vocal Folds | Drift | Shift | LFO |
| Fern | Dice | Shift | Env |
| Neuron | LFO | Noise | Dice |
| Tree Rings | Drift | Env | LFO |
| Roots | Env | Osc | Drift |
| Cochlea | Env | Phase | Drift |
| Feather | LFO | Pitch shift | Dice |
| Moth | Drift | Shift | LFO |
| Amoeba | Osc | Env | Drift |
| Mitosis | Dice | Ring mod | LFO |
| Mycelium | LFO | Drift | Dice |
| Heart | Dice | Phase | Env |
| Fishbone | Dice | Noise | Env |
| Tortoise | Dice | Shift | Env |
| Flytrap | Dice | Env | Drift |
| Dandelion | Dice | Env | Drift |
| Toadstool | Dice | Ring mod | LFO |
| Sunflower | Dice | LFO | Env |
| Manta | Drift | Noise | LFO |
| Beetle | Dice | Env | LFO |
| Tendril | Dice | Ring mod | Drift |

Env falls after each note. LFO swings, for some models only after a while. Drift
wanders slowly. Dice takes a new value at every stroke. These four move the knob
itself, so the feedback network and the organism follow. Noise, ring modulator,
pitch shifter, phase modulator and oscillator (`dsp/twist.c`) are tuned to the
note and sit before the feedback network; what they make goes round there and
back into the instrument, and turning them up opens that way further. Left and
right choose other ratios. Models that sounded alike got different partners.
The saw and square, and the saw that seeds the bowed strings, are band-limited
with BLEP (`dsp/blep.h`): about 35 dB less aliasing. `make source-test` checks all sixty.

## A second oscillator that bends the first

Blown and bowed models have a second oscillator that modulates the phase of the
one behind lip, reed, jet or bow (`SECOND` in `core/models.h`). It listens to
the bore or string, to the feedback points below and in Vocal Folds also to
itself. Each model has its own ratio, depth and amount of listening. It grows
with the breath and with the phase distortion, so a soft note stays plain.
It is there to keep models of the same kind apart.

### Cross modulation

Of two models that lay close together, one has two sources that bend each other.
In Jellyfish, Tadpoles, Lamprey and Tree Rings the second oscillator also listens
to the first (`cross` in `seconds[]`). It is phase modulation both ways at
whole ratios to the note, so the note stays put.
Mitosis and Tortoise have no oscillator: there the object itself is one
of the two and a sine the other (`dsp/cross.c`, `crosses[]`). The sine listens to
the object, and the object is read through a short delay that follows the sine.
Loud it clangs, dying it turns plain. All ringing notes share that one sine, which
is tuned to the newest. FM to the right opens the cross modulation further.

In thirteen models a sine at a ratio to the note also modulates the loudness of what
sounds, by how hard it was hit, how loud and how bright it is; see
[articulation.md](articulation.md).

### Playing together, and playing with movement

MORPH brings in other players in four models: more horns at Jellyfish, pipes at Xylem, bows
at Moth and bowls at Mitosis. Fully left it plays alone; see [sections](sections.md). In all
models a knob that moves does more than a knob that stands: see
[playing with motion](gesture-response.md).

### Anemone as a didgeridoo, and as an acid one

A tube closed at the lips, so mostly odd partials over a low drone, with the four formants of
a mouth and a voice sung along in the throat. Tree is how hollow the trunk is, Mouth the vowel,
Stream a slow swell or a flutter, Voice a second voice sung into the tube.

A cable in TRIG turns on a silver box behind it (`dsp/acid.h`): a saw as deep as the drone, a
soft four-pole low-pass that squelches, an envelope that every trigger throws open, and behind
that a wavefolder. The drone goes through all of it together with the saw. The filter comes
first, so the further it opens the more it folds, and the resonance folds along. Your
clock is the rhythm; a trigger well above 5 V is an accent, which opens the filter further,
falls twice as fast and squelches more. The drone lies under it, a quarter as loud, and goes on
between the triggers as if breathed in through the nose; two and a half seconds after the last
one it stops. Mouth then also sets where the filter stands, Stream how far and how long a
trigger opens it, Voice the resonance. With MODEL held, FREQ sets the slide between notes.

### Feather as a mandolin

The plectrum crosses two strings, so it leaves the second 2 to 5 milliseconds after the
first, sooner in a harder stroke. The pair stays within a few cents, also when hit hard.
Metal brightens and stiffens the string without turning it into a bar. The body has an air
resonance at 205 Hz, wood at 445 and 800 and a hill near 3 kHz. Nothing synthetic stands
between the strings and the network, and it does not howl like an electric guitar.

### Strings that ring along

Eight instruments have strings that nobody plays (`dsp/sympathy.c`, `open_strings()`).
They have a tuning of their own, at A = 440, and wake only when the note or one of its
partials is theirs; a note between stays dry. They ring on after the note has ended.
At noon they are modest. The knob mutes them to the left and opens them to the right.

| Model | Strings | Knob |
| --- | --- | --- |
| Fern | D3 E3 G3 A3 B3 | MORPH |
| Neuron | G3 D4 A4 E5 | HARMONICS |
| Tree Rings | C3 D3 G3 A3 | HARMONICS |
| Roots | D2 E2 G2 A2 | HARMONICS |
| Cochlea | C4 D4 E4 G4 A4, as the taraf of a sitar | HARMONICS |
| Feather | G3 D4 A4 E5 | MORPH |
| Moth | A3 D4 F#4 A4 D5, as a viola d'amore | MORPH |
| Mycelium | C4 D4 E4 G4 A4 | FM |

The display shows each of them, as far as it really swings (`bg_wind_string()`), slower for the
low ones. Something of the animal answers to every string, in the way its kind does:

| Model | What answers |
| --- | --- |
| Fern | Two of its ten fronds to each string, shaking and catching the light |
| Neuron | Its own dendrites: what comes in runs from their tips to the cell |
| Tree Rings | The wood of certain years, that waves and thickens as a soundboard does |
| Roots | A part of the roots, that turns to the sound and puts out root hairs |
| Cochlea | A place along the spiral, as in the ear: low near the top, high near the opening |
| Feather | A fold of the throat pouch, which a pelican flutters at its own resonance |
| Moth | A wing vein and some teeth of its feelers; before that an egg, the hairs of the caterpillar, or the pupa |
| Mycelium | Threads that swing as strings and carry pulses |

They stand outside every feedback path and are the first to stop when time runs short,
before the reverb.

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
| Stentor | HARM + TIMBRE: body to breath | HARM + MORPH: side to main | TIMBRE + BITE: main to far |
| Earthworm | HARM + BITE: main to breath | TIMBRE + MORPH: body to side | HARM + MORPH: far to main |
| Jellyfish | HARM + MORPH: body to main | TIMBRE + BITE: far to breath | HARM + TIMBRE: main to side |
| Anemone | HARM + BITE: body to breath | TIMBRE + MORPH: main to far | HARM + TIMBRE: side to main |
| Diatom | HARM + TIMBRE: main to breath | MORPH + BITE: body to far | TIMBRE + MORPH: side to main |
| Xylem | TIMBRE + BITE: body to main | HARM + MORPH: main to breath | HARM + TIMBRE: far to side |
| Paramecium | HARM + BITE: main to breath | HARM + TIMBRE: far to main | TIMBRE + MORPH: body to side |
| Tadpoles | HARM + MORPH: body to breath | TIMBRE + BITE: main to side | MORPH + BITE: far to main |
| Lamprey | HARM + TIMBRE: main to breath | MORPH + BITE: side to main | HARM + MORPH: body to far |
| Vocal Folds | TIMBRE + MORPH: body to main | HARM + BITE: far to breath | HARM + TIMBRE: main to side |
| Fern | HARM + TIMBRE: body to main | TIMBRE + BITE: side to far | HARM + MORPH: main to side |
| Neuron | TIMBRE + BITE: main to bow | HARM + MORPH: body to side | HARM + TIMBRE: far to main |
| Tree Rings | HARM + MORPH: main to bow | HARM + BITE: side to main | TIMBRE + MORPH: body to far |
| Roots | HARM + BITE: body to bow | HARM + TIMBRE: main to far | MORPH + BITE: side to main |
| Cochlea | HARM + BITE: main to side | TIMBRE + MORPH: body to main | HARM + TIMBRE: far to side |
| Feather | HARM + MORPH: body to main | HARM + TIMBRE: main to far | TIMBRE + BITE: side to main |
| Moth | HARM + TIMBRE: body to bow | TIMBRE + MORPH: far to main | HARM + BITE: main to side |
| Amoeba | MORPH + BITE: body to main | HARM + TIMBRE: side to main | HARM + BITE: main to far |
| Mitosis | HARM + MORPH: body to main | HARM + TIMBRE: main to side | TIMBRE + BITE: far to main |
| Mycelium | HARM + BITE: side to main | HARM + MORPH: body to far | TIMBRE + MORPH: main to side |
| Heart | HARM + MORPH: body to main | TIMBRE + BITE: side to far | HARM + BITE: main to side |
| Fishbone | HARM + BITE: main to side | HARM + TIMBRE: body to far | TIMBRE + MORPH: far to main |
| Tortoise | HARM + TIMBRE: side to main | MORPH + BITE: body to side | HARM + MORPH: main to far |
| Flytrap | TIMBRE + BITE: main to far | HARM + MORPH: side to main | HARM + TIMBRE: body to side |
| Dandelion | HARM + BITE: body to main | TIMBRE + MORPH: main to side | HARM + TIMBRE: far to main |
| Toadstool | HARM + MORPH: main to far | TIMBRE + BITE: body to main | MORPH + BITE: side to far |
| Sunflower | MORPH + BITE: body to main | HARM + TIMBRE: main to side | HARM + MORPH: far to main |
| Manta | TIMBRE + MORPH: side to far | HARM + BITE: body to side | HARM + TIMBRE: main to far |
| Beetle | HARM + TIMBRE: main to side | HARM + BITE: far to main | TIMBRE + MORPH: body to far |
| Tendril | HARM + MORPH: body to main | TIMBRE + BITE: main to far | HARM + BITE: side to main |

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
struck models keep the force of their stroke and ring out, however short the pulse. Those
sixteen carry a small pulse at the bottom right of the display, which fills up at every
trigger: without a cable they only speak when the pitch steps. LEVEL sets how hard the player
leans and multiplies with TRIG. It reaches natural playing near 3.6 V and the
end near 8 V. These voltages assume an input full scale of 8 V, not measured.

Past natural the instrument does not get much louder (about 1 to 2 dB), it
changes:

| Family | On the way | At the end |
|---|---|---|
| Winds | two notes fight, then the pipe breaks to a higher partial | the next partial; falls back later than it broke |
| Bowed | a whistling harmonic | the string skips periods and growls below its note |
| Plucked | starts sharp and falls into tune | one partial sings on by feedback while the gate is held |
| Mitosis | the mallet stays on the rim | the bowl is rubbed and keeps singing |
| Solids | the stick rebounds | skins, plates and coil feed back while the gate is held |

`make force-test` measures all of this.

## Another world

Noon is exactly the plain instrument. From there each knob also pulls the sound
into `dsp/warp.c`: two delay lines and up to six all-pass filters in one strong
feedback loop, tuned to the note. What comes out also goes back into the bore,
string or grid. Four wirings are divided over the models; two use plain delay
lines instead of all-pass filters. The coefficients can follow the sound itself,
and in the creatures that float or climb (Xylem, Amoeba, Mycelium, Dandelion,
Manta) every round trip can come back higher or lower. The lengths rest on octaves
and fifths and cross over from one to the next, so a quick turn does not smear. How
far the network may take over differs per creature (`tempers[]`). The side resonators of the
vector waveguide now change length by up to three octaves either way, and their
coupling runs from inverted to several times the original. The amount grows with
the square of the knob: up to halfway the pitch stays within 25 cents, and beyond
that it may go anywhere. Each knob has its own destination: HARMONICS bends the
partials and the geometry, TIMBRE adds very short loops, MORPH the longest loops
that climb or sink, FM drives the instrument from inside.

### Gills

Seventeen creatures that leave the processor time for it have one organ in the way
back of this network. Every round trip passes it. It moves with loudness, by itself
and with one knob, and gives nothing extra, so the loop stays as safe as it was. The
drawing of ten of them shows how far it is open.

| Model | Organ | Knob | In the drawing |
| --- | --- | --- | --- |
| Stentor | Low-pass that opens as it calls | HARMONICS | the funnel widens |
| Earthworm | Comb that creeps over the partials | MORPH | a swelling along the body |
| Jellyfish | Loop length sways, as under water | TIMBRE | the bell pumps |
| Anemone | Low-pass on a slow swell | MORPH | |
| Diatom | Low-pass gate that stays ajar, see below | MORPH | the light in the middle |
| Xylem | Bucket brigade, 310 ms, see below | MORPH | small drops follow each drop |
| Paramecium | Low-pass | TIMBRE | the groove to its mouth |
| Tadpoles | Quick, thin comb | TIMBRE | the tails |
| Lamprey | Sallen-Key low-pass that screams, see below | FM | the mouth opens |
| Heart | Echo, 235 ms | MORPH | the second beat |
| Fishbone | Comb, wider when loud | HARMONICS | |
| Tortoise | Hollow band-pass | HARMONICS | |
| Flytrap | Low-pass that closes when loud | TIMBRE | the trap |
| Toadstool | Loop length sways, and lingers | MORPH | |
| Sunflower | Low-pass gate, see below | MORPH | light on the seeds |
| Beetle | High-pass that lifts | MORPH | the wing cases |
| Tendril | Echo, 142 ms | HARMONICS | |

Lamprey has the circuit of Sallen and Key (`key()` in `dsp/warp.c`), known from a small
Japanese synthesizer: two resistors, two capacitors, and the first capacitor stands on the
output instead of on the ground. Two diodes clip what it gets back. So it rings hard on soft
sounds and growls on loud ones. FM (Snarl) opens it and turns up the resonance, from hardly
any to just below singing by itself; playing louder opens it too.

Xylem hands its echo on through 2048 buckets on a clock (`handed()`), as sap goes from cell to
cell. MORPH (Puff) sets the clock: slow is long and dark, fast is short and bright, and while
the clock changes the echo bends in pitch. A full bucket clips softly.

Sunflower has a low-pass gate: a lamp and a cell that sees it. A stroke lights the lamp, and
loudness and highs fall together as the cell forgets the light, fast at first and then slower.
The whole gong goes through it, not only the way back, and it resonates: 12 dB where it cuts
off, so every stroke sweeps down over the partials. MORPH (Swell) leaves the lamp glowing.

Diatom, which lives on light as well, has the same gate around a flute. Every breath lights the
lamp; while the note is held it dims to a glow, so a long note goes on, darker and softer. MORPH
(Chiff) sets that glow: left it is nearly out and the flute is plucked, right it stays bright.
It resonates less, 6 dB, and what rings does not go round again, or it would whistle for ever.

Twenty creatures also fold their wave (`CREASE` in `core/models.h`). Folding, the soft tanh curve,
an all-pass and feedback are not four effects in a row there but one curve inside one single cycle:
what comes out pushes the place where the very next sample is folded, and turns the all-pass it just
went through. So the knob that opens it changes all four at once, and a held note still repeats
exactly. In Stentor, Earthworm, Anemone, Xylem, Paramecium, Tadpoles, Heart, Fishbone and Tendril it
sits inside the network, so every echo is folded again; the others fold before it.

Each creature folds as it is built. Symmetry 0 folds up and down alike and keeps the odd partials
odd; the further from 0, the more one half folds before the other, which brings the even ones.

| Creature | Folds | Symmetry | Also in the curve | Why |
| --- | --- | --- | --- | --- |
| Stentor | 2 | 35 | | a funnel, open on one side |
| Earthworm | 4 | 0 | | many equal rings |
| Jellyfish | 1 | 0 | FM 2 | one bell, round |
| Anemone | pulse | | | a mouth that shuts and opens |
| Diatom | 1 | 0 | PD 2 | two equal shells |
| Xylem | 2 | -25 | sync 5 | sap goes one way |
| Paramecium | pulse | | PD 3 | cilia that beat |
| Tadpoles | 2 | 0 | sync 6 | a tail that swings both ways |
| Lamprey | 1 | 50 | | bites and holds |
| Vocal Folds | 1 | 60 | FM 3 | close faster than they open |
| Fern | 3 | 45 | PD 1 | rolled up to one side |
| Neuron | 3 | -50 | FM 4 | a spike goes one way |
| Amoeba | 1 | 70 | PD 1 | no symmetry at all |
| Heart | pulse | | FM 1 | the beat |
| Fishbone | 3 | 0 | FM 5 | ribs on both sides |
| Flytrap | 1 | 0 | sync 4 | two equal halves |
| Dandelion | 4 | 0 | | many florets in a ring |
| Toadstool | 3 | -35 | sync 7 | gills under one side |
| Manta | pulse | | PD 2 | two wings, up and down |
| Tendril | 2 | 40 | sync 8 | winds one way |

*Sync* is an oscillator up to so many times as fast that starts again with every cycle and is silent
when that ends, so nothing jumps. *FM* is a sine at a whole multiple of the note, *PD* the same with
its phase distorted. All three push the place of the fold and grow as its knob opens.

A **pulse** turns the wave into a block instead: knob to the left a narrow one, a quarter of the
cycle, to the right a wide one, three quarters. What comes out moves the next edge.

Where the way back has a strong tanh (Anemone, Lamprey, Roots, Cochlea, Moth, Mitosis, Mycelium,
Manta and Tendril) the FM knob moves that off its middle too, so what it squares off also comes back
narrower or wider.

**OUT 2** is OUT 1 through an all-pass. In these twenty the same wave also turns a second one, only
on OUT 2: within every cycle the sound goes round your head. It is a rotation, so OUT 2 stays as
loud, and OUT 1 stays as it is for who patches one cable.

The higher the note, the fewer folds: more would fold back as false tones. Everything that really
jumps (saw, sync, bow, the box behind the didgeridoo, the choir) has a BLEP; the fold and the pulse
have round edges and need none.

| Opened by | Creatures |
| --- | --- |
| HARMONICS | Diatom, Neuron, Manta |
| TIMBRE | Fishbone, Dandelion |
| MORPH | Stentor, Paramecium, Amoeba, Flytrap, Toadstool |
| FM | Earthworm, Jellyfish, Anemone, Xylem, Tadpoles, Lamprey, Vocal Folds, Fern, Heart, Tendril |

At noon the network is silent, and so is the gill. `make gill-test` measures each.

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

Hold MODEL to see the current home and its reverb profile. HARMONICS controls
size, TIMBRE controls tone, MORPH controls decay and FM sets mix. FREQ still
controls glissando. The four settings stay in place across model changes.

| Home | Profile | Sound |
| --- | --- | --- |
| Lungs, Colony | Air | Clear reflections and the most headroom |
| Tree | Wood | Stronger early reflections and a darker tail |
| Sea | Tide | Softer early reflections, deeper slow drift and earlier saturation |
| Dream | Choir | The tide, with six voices singing in it |

The home selects the profile automatically. The reverb keeps ringing while its
colour changes over about 43 ms between Air and either other profile, or
85 ms between Wood and Tide. Changes in playing level never move the controls.

At 24 kHz a 16 by 16 matrix connects sixteen delay lines. Each line stays
linear below a threshold, then bends smoothly along a tanh curve. Longer
decay lowers the threshold. The last tenth of MORPH lets the tail sustain
itself. Turn MORPH down to let it fade. Run `make space-test` to check all
the profiles, including transitions and decay after sustained feedback.

### The choir in the dream

Only the toadstools have it. `dsp/choir.c` puts six voices in the hall: four on the note
that is played, folded into the octave from 220 to 440 Hz, and two an octave below. They
breathe what is played: louder is fuller, they swell in and let go later. Each is a few cents
off and has its own vibrato. TIMBRE (tone) opens the mouth from ooh to aah, which also moves
slowly by itself; HARMONICS (size) spreads the voices, MORPH (decay) makes them hold on, FM
(mix) brings them in. It is no shimmer: the tail is never shifted in pitch. The voices sing
into the tank and do not hear it, so nothing climbs and nothing adds up.

If the processor load passes 90 percent the reverb switches off and says so.

## Loudness

`tools/level_models.py` measures every model at seven octaves (BS.1770 weighting,
loudest 200 ms) and writes one correction table. Then it plays them as the module does, with their own life, the
reverb, triggers and turned knobs (`tools/level_play.c`), and writes a second
table (`TRIM`): one last gain per octave, after all feedback, which changes how loud a model is and not how it
sounds. Of strings every ringing note keeps its own. Averaged over that, all models are within 0.2 dB of each other;
struck at noon or with the knobs in other places within about 5 dB. One soft ceiling follows, after the
reverb. The converter then gets 27000 of 32767: about 5 V peak if full scale is
the published 6.2 V. Not measured on a module.

## Display

`ui/vector_display.c` draws one living thing per model on the 128 x 64 display,
like the plates in an old book of natural history: firm outlines, dotted shade,
and bodies that hide what lies behind them. Stentor is a real single-celled animal shaped like
a trumpet, the Earthworm reaches and gathers like a slide, the Lamprey is a
mouth that is all reed. Each moves as it does in nature: cilia beat, sap rises, a
nerve fires, a cell divides. In the third bank the body is bent by the surface
of the simulated object itself. The reverb is a pair of lungs whose airways
branch further with DECAY; for the plants it is a tree, for who lives in water the sea, for microbes a colony in
a dish, and for the toadstools their own dream, in half the dots. With MODEL held the display says
which it is and names the knobs (size, tone, decay) after it: Chest, Tone, Breath; Crown, Light,
Leaves; Depth, Light, Current; Dish, Stain, Growth; World, Haze, Sleep.
The fourth is always Mix. All four knobs, loudness, attacks and the number of notes shape it. A
turned knob shows its name and position for a moment. Audio runs in the DMA
interrupt and the display in the foreground, so drawing cannot delay sound.

## Inputs

`ui/controls.c` turns readings into playing; `target/brains/main.c` takes them.
All fifteen inputs are read before every audio block, 1500 times a second.

| Input | Behaviour |
| --- | --- |
| FREQ | One octave down to one octave up in twelve equal steps of the turn, resting on pure intervals over 0 V: 1, 6/5, 5/4, 4/3, 3/2, 5/3, 2, and the same an octave lower. Between two of them it glides over a narrow strip, 15 percent of the step |
| V/OCT | One volt an octave; 0 V is C3, or for the struck bank its natural note. A note too low for a model plays an octave higher |
| TRIG, cable in | Winds and bows sound while it is high, at least 80 ms. Strings and bowl strike |
| TRIG, no cable | Winds and bows sound continuously. A pitch step of over half a semitone strikes strings and bowl |
| V/OCT with TRIG on strings | A step waits for the trigger, so the ringing note does not jump. Bends under 0.8 semitone are followed |
| FM, cable in | The FM knob sets how much of it goes to the FM knob's own effect. Stentor, Earthworm, Roots and Moth use it for oscillator sync instead: one volt an octave with the knob fully right, upside down to the left, nothing at noon |
| LEVEL | With a cable: breath, bow force or stroke. Without: a steady middle |
| MODEL CV | Shifts up or down from the button's choice. With TRIG in use it changes only on a trigger; the voltage may arrive with it or up to some milliseconds later, as from a sequencer. Noise is sampled at the trigger |
| BANK / MODEL | Next bank, same slot / next slot, on letting go. Both: strike |
| MODEL held | HARMONICS, TIMBRE, MORPH and FM set reverb size, tone, decay and mix, and FREQ the glissando. The two small knobs set the cable and the source of HARMONICS. Afterwards the knobs take over again without a jump, see below |
| BANK held | Shows the processor load |
| Both held for ten seconds | Tries the error screen: ERROR 0. Only switching off ends it |

Plug detection exists for TRIG, LEVEL, TIMBRE, FM and MORPH. The module's own
calibration is read from its settings memory and never written; implausible
values are refused and stock defaults used, with NO CAL on the display. If the
converters fail, NO KNOBS shows and everything stays at noon.

### Glissando

Hold MODEL and turn FREQ. Fully left is off, as it starts. Further right a new note on
V/OCT takes longer to arrive: 20 milliseconds to two seconds, the same for a small and a
large step. Bends and vibrato under half a semitone are still followed at once, and
turning FREQ by itself stays as it was. How it goes is up to the instrument:

| | Models |
| --- | --- |
| Slide | Earthworm, Anemone, Paramecium, Lamprey, Vocal Folds, Neuron, Tree Rings, Roots, Cochlea, Moth, Amoeba, Tortoise, Flytrap, Manta, Tendril |
| Steps, by half tones | Stentor, Jellyfish, Diatom, Xylem, Tadpoles, Fern, Feather, Mycelium |
| No slide | Mitosis, Heart, Fishbone, Dandelion, Toadstool, Sunflower, Beetle |

The display names which of the three it is while FREQ is turned.

### What it remembers

The model, the glissando and the four space values come back after the power was off. They are
stored once they have been the same for a second and a half, and only if they changed;
SAVED shows the first time after power on. Hold one button at power on to start at the
first model instead. NO SAVE means that they are not kept: 1, the memory does not answer;
2, somebody else uses that part of it; 3, it does not take the data, tried five times.

They live in the module's settings memory, which also holds its calibration.
BrainGuide writes to the last 256 bytes only (0x7F00), only if these are blank or
its own, and reads back what it wrote. It first puts a spare copy of the calibration
there, and uses that if the original can not be read. The layout is in `ui/keep.h`.

### How the knobs are read

The converters measure one of six knobs, and HARMONICS, between the audio blocks: 64
readings each, averaged by the converter itself, so nothing waits for them. A knob
at rest gives one steady value. The value only moves when the reading leaves a band
around it, and that band is learned for each knob from its own noise. A real turn
arrives within about ten milliseconds. The last 0.8 percent at both ends counts as
the end, and noon of the large knobs is three percent wide and left without a jump.

After MODEL was held for the space, a knob stands elsewhere than its own value. It
takes over without a jump: the value moves the same way as the hand, by the same
share of what is left on that side, until the two meet, at the end of the turn at
the latest. The same holds for the space when MODEL is pressed again.

### Creatures that move

Out on one side, in on the other: Jellyfish rises and Lamprey sinks;
Diatom, Moth, Amoeba and Manta cross at a slant; Earthworm, Fishbone, Tortoise and
Beetle go straight across, slowly, head first except Beetle when it pushes a ball: half a minute or so to come round. Louder playing hurries them. Every ten
seconds or so Moth, Manta and Fishbone roll right round on their axis. Diatom, Amoeba,
Lamprey and Tortoise lie flat and are seen from above, so they only turn in the
plane, as in a dish; the diatom glides along its slit. They start in the middle
when chosen. Paramecium screws itself straight on, and backs up when a stroke bumps into it. Tadpoles always swam: one big heap of them, a few strokes and then a rest, each its own way, and LEVEL sets how far apart: quiet is one lump, loud is all over the pond. What has roots, or is part of somebody, stays.

What is rooted has a foot that never moves, however LEVEL is modulated: Anemone
stands on its own foot, Flytrap in the soil, Fern in a pot of which you see the rim; Dandelion and Toadstool (a
group of liberty caps) rise from the edge of the picture without any ground, Roots hang
from the soil and Tendril holds on to its stem. They bend more the further they are from there.

Dandelion is a flower that the knobs grow (FREQ leaves it alone). MORPH ripens it: a bud,
a flower at noon, then it shuts and comes back as a seed head. From wherever MORPH puts it it
lives on: the seeds let go one by one and blow away, the bald stalk sinks, and a new bud comes up.
Two and a half minutes for that in silence, half a minute when played; a stroke blows. TIMBRE shuts the
florets for the night or curls them right back, and folds the wave in the same way; on a
seed head it folds the little umbrellas. HARMONICS is the size, FM the wind.

Toadstool is the odd one out on purpose, in the picture and in the sound: a family of
hats that dances, and a bar that bends up when it is hit and hops twice more.

### How they move

Everything has depth and moves in it the way its kind does (`stance()` and `deep()` in
`ui/vector_display.c`): the moth's wings hinge at its body, the manta's flap in a wave and
it banks, the fish beats its tail towards you and away, the lamprey turns its funnel of a
mouth about, the jellyfish tips over and shows its underside, Stentor turns about its
length and shrinks from a stroke, the earthworm goes over and under, tortoise and beetle
rock with every step, Beetle walks backwards on six stepping legs and rolls its ball with the hind ones one time in three, and otherwise walks after its head without a ball, an arm of the amoeba lifts, the heart wrings itself out,
Paramecium goes in a corkscrew, and the tadpoles grow up.

Stentor is a drop of pond water seen close by. It has taken hold, as it does to eat, and you
look down into its funnel. The crown of cilia makes two whirls that bring bacteria and small
algae to its mouth. A second Stentor stands further off, a Closterium hangs about and a slipper animalcule swims by.

Vocal Folds is a frog on the leaf of a water lily: frogs sing with vocal folds too. It calls with
its mouth shut, so the louder it is, the more air goes from its flanks into the bag under its
chin. A second one, further off, answers; MORPH (Choir) makes that one sing louder.

Feather is a pelican on the water, in more feathers than one. The bag under its bill fills with
the sound, a stroke makes the bill clap, and loud playing lifts its wing. HARMONICS fills the
bag, TIMBRE opens the bill, MORPH raises the wing and FM ruffles its feathers.

Cochlea walks away from you: it comes in large at the front, crawls slantwise into the distance,
turns right round there and comes back past you, along its own shining trail. A minute and a half at
rest, faster when played loud.

What stays in its place sways, and shows that it is round: the cochlea is a cone of two
and a half turns, roots, dendrites and threads go every way, the
seed head is a globe, and the sunflower is domed with petals that bend back. What is rooted
keeps its foot where it is. The lungs have three lobes on their right and two on their left,
with room for the heart.

Louder playing makes it wider and quicker, a stroke startles, and MORPH and FM lean it over.

### In front or behind, never through

Nobody is made of glass. The list of lines runs from the back to the front, a filled body
hides what it covers, and what is loose (a leg, a fly, a tadpole) gets a dark edge first
(`apart()`, `channel()`), so where two cross you see which one is on top. Roots, petals and
dendrites are one drawing and get none. The small one, the visitor in
the distance and whoever still leaves the screen are drawn before the one that lives here;
a visitor close by goes over it as a whole, wings and all. `ui-test` draws every scene and
every visitor before a white sheet and checks that nothing shines through.

### Fifty shades of grey

The display only knows on and off, so grey is printed as in a newspaper: a raster of
eight by eight dots gives fifty shades. Bodies are lit from the left above as if they
were round, hollows (the lip of the lamprey, the throat) on the other side, and the
light goes up with the loudness. The raster travels with the animal, so it does not crawl.
Everybody is made of something and shines as that does (`lit()` in `ui/vector_display.c`):
wet skin has a glint (anemone, heart, manta, liberty caps), what is clear is bright along
its edge (jellyfish, diatom, paramecium, amoeba, cell), a moth is furry, an earthworm has
rings, a tortoise plates, a beetle is polished, and the fish shows its flesh as an x-ray
does. Pipes and stalks are round. Soil and ground are the only greys that do not answer to
loudness. Near tadpoles are pale with two dark eyes, those further down are small.

Tadpoles is a pond seen from above, and a life that runs both ways. Silence is three clutches
of frogspawn. Play, and they hatch one by one; louder, and the near ones get hind legs, then
fore legs, lose their tail, and two become frogs. Play softer and they go back, in silence all
the way into the egg. LEVEL decides how far they get, MORPH and its cable push them on or hold
them back, and a whole life takes thirteen seconds. Quiet they lie in a heap, loud they are all
over the pond.

### Everybody's own pace

Each lives as fast as its kind does (`bg_tempo` in `core/critter.c`, for the animals also in the sound). A heart beats 66
times a minute and about 145 when it is played hard, a moth beats its wings twice a second, a
manta once in three seconds, a lung breathes fourteen times a minute, a tortoise plods and an
amoeba oozes. What grows is not hurried by a sound: fern, tree, roots, mycelium, liberty
caps and tendril hardly move, and swell over seconds. The sunflower takes a day to follow
the sun and turn back; here that day lasts nine minutes, however loud it is. The flytrap is
slow until something touches it.

A hand on a knob bends any of them at once. What modulates the sound is another matter: the picture follows cables,
sources and the life of the model itself three quarters of the way, and of what has roots or is made of threads
only half the way and over about half a second (`rooted()` in `ui/vector_display.c`). A tendril hardly follows at all: it does not wind and unwind in a second. A plant leans into a
change of weather, it does not shake with it: caps stay stiff on stems that nod, the soil holds the mycelium.

### A whole life

Ten models live a life while you look (`lifetime` and `life()` in `ui/vector_display.c`): one round in one
to fourteen minutes in silence, about six times as fast when played loud, and a stroke helps. MORPH is where
in that life you are, and that is the knob under your hand: a cable or a source inside does not send anybody back to
the egg. None of it reaches the sound.

The moth rests in the middle when nothing sounds, its wings hardly trembling; the louder it is played, the wider they beat, and
then it flies. HARMONICS makes them long, TIMBRE paints the bands across them broad or narrow, FM sweeps them back as a
moth does that sits, or forward. It has bands and a kidney mark, and no spots that stare.

The snail in the cochlea glides away from you and comes back, three times as slowly as it did. HARMONICS is its age: a
small shell with few turns or a large one with more. TIMBRE paints none to four bands on it, as on a grove snail. MORPH draws it
into its shell or stretches it far out, FM lifts or lowers its head, and a stroke makes it pull in its feelers.
The diatom has more or fewer ribs by TIMBRE, FM wrings the heart out, and TIMBRE opens the pelican's bill.

| Model | Its life |
|---|---|
| Fern | in a pot, a crown from one root: young fronds come up rolled in the middle, uncurl, lean out and wither at the outside |
| Tree Rings | a ring a year, wide if it was played a lot |
| Feather | dips its bill, comes up with a fish in the bag, and swallows that |
| Moth | egg, caterpillar on a leaf, pupa, moth, and off it goes |
| Amoeba | flows round its meal, digests it, and leaves the rest behind |
| Mitosis | one cell becomes two; one goes its way, the other grows and does it again |
| Flytrap | one fly in a round sits down inside; the trap stays shut until it is digested |
| Dandelion | bud, flower, clock, and the seeds let go |
| Toadstool | the family comes up in turn, and sinks back |
| Sunflower | the petals fall, the ripe seeds go, and new petals come |

Tadpoles have their own clock: how loud it is decides how far they get.

### Who goes along

Whoever goes round has one small copy of itself, half a round behind: the same picture,
three eighths the size. The tadpoles already swim in a school, and what is rooted or part of
somebody stands alone. There are hardly any visitors: about once
in a minute and a half one passes, and nobody knows when, who, or from which side. It is either small
and far away behind whoever lives here, or large and in front, never one right after the other.
Each model has up to three who belong there (`lives` in `ui/guests.c`): in the same pond or sea
(volvox, Didinium, copepod, fish), on the same plant (aphid, ladybird, bee, fly, bark beetle), on
the same ground (worm, woodlouse, mite, snail, dung beetle) or in the same body (red blood cells,
an astrocyte at Neuron, a chromosome at Mitosis). Dandelion has a grasshopper, the only one that does
both: it leaps from behind to the front. They are shaded in the same greys as the models.
When the processor is busy the picture gives way first: no small copy, no
visitor and fewer frames, but the greys stay, long before anything of the sound does. They stay away from the settings pages and never cover a word.

### Opening film

At power on the display plays a film of 5 seconds in the same greys as the models: what floats
in the water gathers into a brain, which swims like a jellyfish, while the name rises below it
and the maker appears where the name of a model stands later on. A volvox and a copepod pass
behind (`ui/guests.c`). Then it gets dark from the outside in and the model appears. The
module makes sound from the start. Any button or turned knob ends the film (the
button also does its own work), and an error screen goes before it.

### Error screen

When the program stops, the outputs are muted and the display shows what is known,
until the power goes. It is meant to be photographed.

| Code | Meaning |
| --- | --- |
| 0 TEST | Asked for with both buttons; goes through a real processor fault |
| 1 CPU FAULT | The processor refused an instruction or an address |
| 2 STRAY IRQ | An interrupt nobody asked for; X is its exception number |
| 3 SCREEN STUCK | The foreground did not come round for two seconds |
| 4 SOUND STUCK | No audio block for a third of a second |
| 5 TOO HEAVY | Most blocks came late for about a tenth of a second, with old notes, feedback points, reverb and network already put aside |
| 6 NO CLOCK | A clock did not start; X counts the waits in `clocks()` |
| 7 DMA ERROR | The transfer to the converter failed |

P and L are the program counter and link register, S, A and H the fault status,
fault address and hard fault status of the processor. Then model, load, seconds
since start, and the seven knobs in hexadecimal: 00 left, 80 noon, FF right, in
the order HARMONICS, TIMBRE, MORPH, FM, FREQ and the two attenuverters. Look P up
with `arm-none-eabi-nm -n build/brains/sine0.elf`, built from the published commit
with GCC 13.2, or the addresses will not match.

### FM in the source

Jellyfish, Paramecium and Vocal Folds have a source that is frequency modulated where the others bend
a phase: by a sine at three, four and five times the note. Paramecium is a closed pipe, so its ratio
is even and only odd partials come out. What opened the phase distortion now opens the FM.

### Oscillator sync

Four models lie close to another one, so their source is no longer a phase that
bends but a hard-synced oscillator: Stentor, Earthworm and Anemone in the mouth of the pipe,
Roots and Moth in the bow. It runs faster than the note and starts again with
every period of the note, with some plain sine
of the note underneath. The note stays in tune; a ridge of overtones moves.
Breath, attack and the FM knob move the ridge a little, a cable in FM moves it
over octaves. The restarts are band limited.

The clock is always the note itself. The FM jack is read 1500 times a second,
like every input, which suits envelopes, LFOs and sequencers. It is too slow to
take the sync pulses of another oscillator.

## Status

Everything on the panel is connected in the firmware and tested against a
register model. **Nothing has run on a module.** Pins, scaling and the jack
selector come from BRAINIAC. The MODEL CV scale is our own guess.

## Simulator

`sh sim/build.sh` compiles the same engine and display to WebAssembly and writes
one page, `build/sim/index.html`. It needs clang and lld.
