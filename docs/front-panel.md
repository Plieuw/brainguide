# Front panel, materials and display

**FREQ and V/OCT always set pitch and nothing else.** No other control moves the
note; `make panel-test` allows at most 12 cents at the end of any knob.

| Control | Role |
| --- | --- |
| FREQ, V/OCT | Tune |
| HARMONICS + CV | What the object is: body, bore, stiffness, coupling |
| TIMBRE | How it is played: lip, reed, bow or pluck point |
| MORPH | How it behaves over time: growl, bloom, ring, sustain |
| FM knob (BITE) | An extreme colour: blare, grit, jawari, beat. With a cable it scales the FM input instead |
| TIMBRE / MORPH attenuverter | With a cable: CV depth. Without: depth of an internal decay envelope started by each note |
| LEVEL | Breath, bow force or stroke strength |
| TRIG | New note; earlier strings keep ringing |

Noon is exactly the plain instrument. Both ends go well past it.

| Model | HARMONICS | TIMBRE | MORPH | BITE | String or bore | Body |
| --- | --- | --- | --- | --- | --- | --- |
| Trumpet | Mute | Lip | Growl | Blare | yellow brass | yellow brass |
| Trombone | Bell | Lip | Plunger | Rasp | nickel silver | yellow brass |
| Flugelhorn | Velvet | Air | Bloom | Edge | gold brass | gold brass |
| Tuba | Bore | Lip | Pedal | Blat | nickel silver | nickel silver |
| Recorder flute | Window | Breath | Chiff | Split | pearwood | pearwood |
| Panflute | Pipe | Air | Puff | Hollow | bamboo | bamboo |
| Clarinet | Register | Reed | Flutter | Squawk | grenadilla | grenadilla |
| Transverse flute | Embouchure | Air | Tongue | Edge | silver | silver |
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

Each knob reaches up to three of sixteen engine targets; see `macros[]` in
`core/wind.c`. Values are smoothed every 32 samples.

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

## Display

`ui/vector_display.c` draws one moving vector scene per model on the 128 x 64
display. All four knobs, loudness, attacks and the number of notes shape it. A
turned knob shows its name and position for a moment. Audio runs in the DMA
interrupt and the display in the foreground, so drawing cannot delay sound.

## Status

The knob, attenuverter, V/OCT, TRIG and CV inputs are **not read from the ADC
yet**; the firmware runs with every control at noon. Buttons, display code and
audio are in the build. Nothing has run on a module.

## Simulator

`sh sim/build.sh` compiles the same engine and display to WebAssembly and writes
one page, `build/sim/index.html`. It needs clang and lld.
