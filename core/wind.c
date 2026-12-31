/* SPDX-License-Identifier: GPL-3.0-only
 * Compact original, driven digital waveguides. Shared delay lines for pipe and string families; optional coupled resonator.
 * These are deliberately reduced models, not measured acoustic instruments. */
#include "wind.h"
#include "../dsp/fixed.h"
#include "../dsp/blep.h"
/* Audio-rate constants are for 96 kHz. Envelopes, control and everything that
 * only moves slowly advance on odd samples, 48000 times a second. */
#define Q 32768
enum { LIP, REED, JET, LIP_REED, JET_REED, PLUCK, BOW, MALLET };
/* Exciter, bore closure, second bore, loop loss, reflection, drive, lip/jet
 * nonlinearity, turbulence, bell radiation, cross-coupling, second length ratio.
 * All gains Q15, ratio Q12. Closed bore uses an inverted half-period return. */
static const bg_wind_preset presets[BG_MODEL_COUNT] = {
 /* Each is named after what the display draws; the comments elsewhere name the
  * instrument its physics comes from. docs/front-panel.md lists both. */
 /* name              mHz  type closed second loss  refl  drive pulse noise rad  couple ratio */
 {"Stentor",          233082,LIP,  0,0, 4200,27800,11500,25500,346,18500,   0,4096,8,9,32767},
 {"Earthworm",        116541,LIP,  0,0, 6800,28600, 8500,20200,382,11000,   0,4096,11,10,32767},
 {"Jellyfish",         174614,LIP,  0,0,13500,28200,10100,12200,1446, 4500,   0,4096,10,12,32767},
 {"Anemone",            69296,LIP,  1,0, 5200,28900, 9600,15000,700,14000,   0,4096,10,11,32767},
 {"Diatom",           523251,JET,  0,0, 6000,27600,10500,16500,1352, 3000,   0,4096,6,8,24000},
 {"Xylem",            392000,JET,  1,0,12500,28000, 9200, 9200,4836, 1800,   0,4096,9,10,32767},
 {"Paramecium",            220000,REED, 1,0, 3600,28500, 9700,24000,256, 6500,   0,4096,8,9,32767},
 {"Tadpoles",         440000,JET,  0,0, 7600,28300, 8500, 6500,5160, 2100,   0,4096,10,10,32767},
 {"Lamprey",          164814,LIP_REED,1,1,8500,26900,9800,22000,960,11000,3200,6144,9,10,32767},
 {"Vocal Folds",      261626,JET_REED,0,1,5600,26600,9800,16000,2772,8000,4000,3072,11,12,32767},
 /* The string family uses a positive travelling-wave return, not pipe closure. */
 {"Fern",             196000,PLUCK,0,0, 5200,32520,28000,  0,4500, 3200,   0,4096,7,10,32767},
 {"Neuron",           440000,BOW,  0,0, 3800,29900, 3850,20500,732,15000,   0,4096,9,10,32767},
 {"Tree Rings",       130813,BOW,  0,0, 9000,30300, 3800,18500,740, 4500,   0,4096,10,12,32767},
 {"Roots",             82407,BOW,  0,0,14000,30200, 4100,16000,918, 1800,   0,4096,11,11,32767},
 {"Cochlea",          220000,PLUCK,0,1, 3000,32450,27000,  0,2500, 8000, 200,2731,7,10,32767},
 {"Feather",          391995,PLUCK,0,1, 3800,32350,27000,  0,1800, 8500, 320,4100,7,10,32767},
 {"Moth",             261626,BOW,  0,0, 6900,30100, 3900,19000,910, 7000,   0,4096,10,10,32767},
 {"Amoeba",55000,PLUCK,0,1,10500,31600,27500,  0,1800, 1200, 600,8192,8,11,32767},
 /* A struck metal bowl: inharmonic, slowly beating modes over its air cavity. */
 {"Mitosis",          196000,MALLET,1,0,12000,25000,30000, 0,2600,    0,   0,4096,7,10,32767},
 {"Mycelium",         146832,PLUCK,0,1, 4600,32250,28000,  0,3300, 4700, 700,6144,7,11,32767}
};
/* Pluck point, resonant body response and bridge nonlinearity.
 * Fractions Q15. Two extra single-pole bands shape the instrument radiation. */
typedef struct {int16_t pluck_pos, body_a, body_b, body_mix, buzz, second_mix, second_drive;} string_profile;
static const string_profile strings[BG_STRING_MODELS]={
    { 7600,   913,  4395, 13000,     0,    0,    0}, /* guitar */
    { 5000,  1275,  6369,  7500,     0,    0,    0}, /* violin */
    { 7000,   555,  3262, 14500,     0,    0,    0}, /* cello */
    { 9000,   327,  1905, 20500,     0,    0,    0}, /* contrabass */
    { 4700,  1379,  6997,  8000, 15500, 9500, 8000}, /* sitar */
    { 5000,  1747,  8302,  5800,     0,14500,26000}, /* mandolin */
    { 6500,   810,  4568, 11000,     0,    0,    0}, /* viola */
    { 8500,   196,  1223, 21500,  2500,16500,26500}, /* cinematic sub */
    { 8000,   913,  4395,     0,     0,    0,    0}, /* singing bowl */
    {11000,   555,  3262, 15000,  6500,14000,24000}  /* gravity harp */
};
static int16_t sample(int32_t v) {return (int16_t)lim(v,-32767,32767);}
static int32_t mul(int32_t a,int32_t b) {return (a*b)/Q;}
/* Rounds down: for what never comes back into itself. */
static int32_t part(int32_t a,int32_t b) {return (a*b)>>15;}
static int32_t mix(int32_t a,int32_t b,int32_t t) {return a+mul(b-a,t);}
/* Everything a knob can reach, as signed amounts around the plain instrument. */
enum { PD, COLOR, NOISE, COMB, POINT, RING, STIFF, SIZE, FOCUS, SPREAD, BUZZ, ATTACK, DETUNE, ALLOY, FLUTTER, CHIFF,
       W_FEED, W_BEND, W_SPAN, W_FOLD, W_SHIFT, W_BACK, W_GEOM };
typedef char one_list[(int)CHIFF==(int)BG_P_CHIFF&&(int)DETUNE==(int)BG_P_SPLIT&&(int)SIZE==(int)BG_P_SIZE?1:-1]; /* as in wind.h */
typedef struct {uint8_t target;int8_t low,high;} route;    /* percent at each end */
typedef struct {const char *name;route to[3];} macro;
/* For winds ALLOY is a hummed second voice and BUZZ a rattling bell. */
static const macro macros[BG_ALL_MODELS][BG_KNOBS]={
 /* trumpet */ {{"Mute",{{SIZE,70,-70},{COMB,-20,70},{FOCUS,-40,70}}},{"Lip",{{COLOR,-100,100},{ATTACK,40,-50},{SIZE,0,-40}}},{"Growl",{{FLUTTER,-70,90},{NOISE,0,11}}},{"Blare",{{PD,-100,60},{COMB,0,60},{FOCUS,0,50}}}},
 /* trombone */ {{"Bell",{{SIZE,100,-100}}},{"Lip",{{COLOR,-100,100},{CHIFF,-60,60}}},{"Plunger",{{FOCUS,70,100},{SIZE,100,-60},{COMB,-40,60}}},{"Rasp",{{PD,-80,30},{BUZZ,0,28}}}},
 /* flugelhorn */ {{"Velvet",{{FOCUS,100,-100},{SIZE,80,-100},{COMB,-40,80}}},{"Air",{{NOISE,-100,22},{COLOR,-100,60}}},{"Bloom",{{ATTACK,-80,100},{CHIFF,60,-100},{RING,-40,60}}},{"Duet",{{PD,-100,20},{ALLOY,0,100}}}},
 /* didgeridoo */ {{"Tree",{{COMB,-70,70},{RING,-50,60},{COLOR,-60,50}}},{"Mouth",{{SIZE,75,-60},{PD,-100,45},{COLOR,-60,60}}},{"Breath",{{FLUTTER,-100,80},{NOISE,-60,14}}},{"Voice",{{FOCUS,-60,60},{COMB,-40,0},{ALLOY,0,95}}}},
 /* recorder */ {{"Window",{{POINT,-90,60},{COMB,100,-80},{SIZE,80,-30}}},{"Breath",{{NOISE,-100,19},{COLOR,-70,70}}},{"Chiff",{{CHIFF,-100,100},{ATTACK,100,-80},{COMB,0,60}}},{"Split",{{PD,-80,100},{RING,-40,70}}}},
 /* panflute */ {{"Pipe",{{SIZE,100,-90},{RING,-60,90},{FOCUS,60,40}}},{"Air",{{NOISE,-100,32},{COLOR,-100,60},{COMB,-40,0}}},{"Puff",{{ATTACK,90,-90},{CHIFF,-100,100},{FOCUS,0,100}}},{"Hollow",{{PD,0,100},{COMB,-100,60}}}},
 /* clarinet */ {{"Register",{{COMB,-90,90},{POINT,-50,90}}},{"Reed",{{COLOR,-100,100},{SIZE,30,-40},{NOISE,-40,19}}},{"Flutter",{{FLUTTER,-90,90},{SIZE,-30,30}}},{"Squawk",{{PD,-100,40},{BUZZ,0,22},{SIZE,0,-70}}}},
 /* transverse flute */ {{"Embouchure",{{POINT,-100,40},{COMB,100,-90},{SIZE,80,0}}},{"Air",{{NOISE,-100,26},{COLOR,-100,70},{FOCUS,-60,0}}},{"Tongue",{{FLUTTER,-100,100},{CHIFF,-60,60}}},{"Sing",{{PD,-100,30},{ALLOY,0,90}}}},
 /* brass reed */ {{"Throat",{{SIZE,100,-80},{FOCUS,20,40}}},{"Reed",{{COLOR,-100,100},{NOISE,-50,10}}},{"Drone",{{SPREAD,-100,100},{RING,-70,90},{ATTACK,-40,80}}},{"Snarl",{{PD,-100,30},{COMB,-60,60}}}},
 /* breath prism */ {{"Vowel",{{SIZE,75,-75},{FOCUS,40,20}}},{"Whisper",{{NOISE,-100,32},{PD,0,-70},{FOCUS,-70,0}}},{"Choir",{{FLUTTER,40,-100},{SPREAD,-100,100},{DETUNE,0,60}}},{"Voice",{{PD,-60,40},{COLOR,-80,40},{BUZZ,0,14}}}},
 /* guitar */ {{"Wire",{{STIFF,-100,100},{COLOR,-100,30},{SIZE,30,-20}}},{"Pluck",{{POINT,90,-90},{COLOR,-60,70}}},{"Sustain",{{RING,-65,90}}},{"Fret",{{BUZZ,0,28},{SIZE,80,0},{CHIFF,-100,60}}}},
 /* violin */ {{"Body",{{SIZE,-90,100}}},{"Bow point",{{POINT,100,-90},{COLOR,-100,80},{COMB,-90,50}}},{"Rosin",{{NOISE,-100,32},{CHIFF,-100,100},{ATTACK,90,-70}}},{"Grit",{{BUZZ,0,28},{FOCUS,-90,0},{COLOR,-70,0}}}},
 /* cello */ {{"Body",{{SIZE,-100,55},{FOCUS,20,20}}},{"Ponticello",{{POINT,100,-100},{NOISE,-60,14},{COLOR,-100,100}}},{"Swell",{{ATTACK,-90,100},{FLUTTER,0,-80},{COMB,-60,40}}},{"Grit",{{BUZZ,0,28},{FOCUS,90,0},{COLOR,-90,0}}}},
 /* contrabass */ {{"Body",{{SIZE,-100,70},{RING,-50,60},{FOCUS,40,70}}},{"Bow point",{{POINT,100,-100},{COLOR,-100,100},{COMB,-90,60}}},{"Growl",{{FLUTTER,-80,90},{NOISE,-40,16}}},{"Rattle",{{BUZZ,0,28},{FOCUS,-100,40}}}},
 /* sitar */ {{"Sympathy",{{SPREAD,-100,100},{DETUNE,-60,60},{FOCUS,-50,100}}},{"Mizrab",{{POINT,90,-80},{COLOR,-70,80},{CHIFF,-80,60}}},{"Sustain",{{RING,-65,90}}},{"Jawari",{{BUZZ,-100,22},{STIFF,-60,60},{COLOR,-50,30}}}},
 /* mandolin */ {{"Courses",{{DETUNE,-2,9},{SPREAD,-100,100},{SIZE,40,-30}}},{"Pick",{{POINT,80,-90},{CHIFF,-100,80},{COLOR,-60,60}}},{"Sustain",{{RING,-65,90}}},{"Metal",{{STIFF,-100,25},{COMB,-30,60},{SIZE,30,-70}}}},
 /* viola */ {{"Wood",{{FOCUS,-100,90},{SIZE,40,-50}}},{"Bow point",{{POINT,100,-90},{COLOR,-100,80}}},{"Halo",{{COMB,-90,90},{RING,-60,100},{FLUTTER,0,-80}}},{"Husk",{{NOISE,-100,26},{SIZE,80,0},{BUZZ,0,11}}}},
 /* boombass */ {{"Mass",{{STIFF,-100,65},{SIZE,-70,60}}},{"Hammer",{{COLOR,-100,100},{CHIFF,-100,100},{POINT,50,-90}}},{"Decay",{{RING,-65,80}}},{"Rumble",{{BUZZ,-100,28},{SIZE,-100,50},{FOCUS,80,-40}}}},
 /* singing bowl */ {{"Alloy",{{ALLOY,-100,100}}},{"Mallet",{{COLOR,-100,100},{CHIFF,-100,100}}},{"Ring",{{RING,-65,60}}},{"Beat",{{DETUNE,-100,100}}}},
 /* gravity harp */ {{"Gravity",{{STIFF,-100,100},{SIZE,-60,60}}},{"Pluck",{{POINT,60,-90},{COLOR,-90,60}}},{"Sustain",{{RING,-65,70}}},{"Shimmer",{{DETUNE,-90,90},{SPREAD,-100,100},{FOCUS,-60,100}}}},
 /* kick */ {{"Depth",{{BG_S_SHELL,-80,100},{BG_S_ROOM,-40,60}}},{"Beater",{{BG_S_HARD,-100,100},{BG_S_CLICK,-100,100}}},{"Decay",{{BG_S_RING,-90,100}}},{"Punch",{{BG_S_GLIDE,-100,100},{BG_S_AIR,0,30}}}},
 /* snare */ {{"Drum",{{BG_S_SHELL,-80,80},{BG_S_WHERE,-60,60}}},{"Stick",{{BG_S_HARD,-100,100},{BG_S_CLICK,-100,60},{BG_S_BRIGHT,-60,60}}},{"Ring",{{BG_S_RING,-80,90}}},{"Wires",{{BG_S_WIRES,-100,100}}}},
 /* tom */ {{"Shell",{{BG_S_SHELL,-90,90},{BG_S_ROOM,-60,90}}},{"Mallet",{{BG_S_HARD,-80,100},{BG_S_WHERE,-50,100}}},{"Ring",{{BG_S_RING,-90,90}}},{"Bend",{{BG_S_GLIDE,-100,100}}}},
 /* tabla */ {{"Paste",{{BG_S_LOAD,100,-100}}},{"Finger",{{BG_S_WHERE,-80,80},{BG_S_HARD,-90,90}}},{"Ring",{{BG_S_RING,-90,80}}},{"Palm",{{BG_S_GLIDE,-100,100},{BG_S_BRIGHT,-50,30}}}},
 /* crash */ {{"Alloy",{{BG_S_BRIGHT,-100,80},{BG_S_AIR,-80,40}}},{"Stick",{{BG_S_HARD,-100,80},{BG_S_WHERE,-100,20}}},{"Swell",{{BG_S_RING,-90,30},{BG_S_ROLL,0,100}}},{"Sizzle",{{BG_S_GLIDE,-100,60},{BG_S_WIRES,0,20}}}},
 /* ride */ {{"Bell",{{BG_S_ROOM,-100,100},{BG_S_SHELL,60,-40}}},{"Stick",{{BG_S_HARD,-100,80},{BG_S_CLICK,-100,60}}},{"Ring",{{BG_S_RING,-100,40},{BG_S_BRIGHT,-60,20}}},{"Rivets",{{BG_S_WIRES,0,25},{BG_S_GLIDE,-100,60}}}},
 /* tam tam */ {{"Bronze",{{BG_S_BRIGHT,-90,100},{BG_S_AIR,-60,80},{BG_S_HARD,0,60}}},{"Mallet",{{BG_S_HARD,-60,100},{BG_S_WHERE,-40,90}}},{"Swell",{{BG_S_RING,-90,20},{BG_S_ROLL,0,90}}},{"Crawl",{{BG_S_GLIDE,-100,100}}}},
 /* steel sheet */ {{"Flex",{{BG_S_GLIDE,-100,100}}},{"Hand",{{BG_S_HARD,-60,100},{BG_S_WHERE,-80,30}}},{"Thunder",{{BG_S_RING,-80,30},{BG_S_ROLL,0,100}}},{"Rattle",{{BG_S_WIRES,0,25},{BG_S_SHELL,50,-50}}}},
 /* anvil */ {{"Block",{{BG_S_SHELL,-90,90},{BG_S_ROOM,-80,90}}},{"Hammer",{{BG_S_HARD,-100,80},{BG_S_CLICK,-100,60}}},{"Ring",{{BG_S_RING,-90,80},{BG_S_BRIGHT,-80,60}}},{"Chain",{{BG_S_WIRES,0,9},{BG_S_WHERE,-90,40}}}},
 /* coil */ {{"Winding",{{BG_S_STIFF,-100,100}}},{"Pluck",{{BG_S_WHERE,-90,20},{BG_S_HARD,-90,90}}},{"Sway",{{BG_S_RING,-90,60},{BG_S_ROLL,0,60}}},{"Slap",{{BG_S_WIRES,0,25},{BG_S_GLIDE,-100,60}}}}
};
/* Another world. Noon is the instrument; from there every knob also pulls it
 * into a feedback network (dsp/warp.h) and, with W_GEOM, stretches the vector
 * waveguide itself. Slowly at first and completely at the ends, so the
 * instrument is where a sound starts and not where it has to stay.
 * Each knob has its own destination: HARMONICS bends the partials and the
 * geometry, TIMBRE adds very short loops that answer the touch, MORPH the
 * longest loops that climb or sink, FM drives the instrument from inside. */
typedef struct {uint8_t kind,stretch;uint16_t ratio;route to[BG_KNOBS][3];} world;
static const world worlds[BG_ALL_MODELS]={
 /* trumpet */ {BG_WARP_NEST,3,2531,{{{W_FEED,-60,75},{W_BEND,-100,100},{W_GEOM,-60,80}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,40,90}},{{W_FEED,80,85},{W_SPAN,70,100},{W_SHIFT,-50,45}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* trombone */ {BG_WARP_TWIN,1,6627,{{{W_FEED,70,-75},{W_BEND,-100,100},{W_GEOM,60,-70}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,-60,90}},{{W_FEED,85,80},{W_SPAN,70,100},{W_SHIFT,-100,15}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* flugelhorn */ {BG_WARP_SPRING,5,4096,{{{W_FEED,70,-70},{W_BEND,100,-100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_SHIFT,10,58}},{{W_FEED,85,85},{W_SPAN,70,100},{W_SHIFT,-42,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* didgeridoo */ {BG_WARP_BRAID,7,2731,{{{W_FEED,-80,75},{W_BEND,-100,100},{W_GEOM,-80,60}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,50,100}},{{W_FEED,80,85},{W_SPAN,70,100},{W_SHIFT,-100,30}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* recorder */ {BG_WARP_TWIN,1,2531,{{{W_FEED,-70,75},{W_BEND,100,-100},{W_GEOM,90,-60}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_SHIFT,58,100}},{{W_FEED,60,80},{W_SPAN,70,100},{W_SHIFT,-42,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* panflute */ {BG_WARP_NEST,2,3277,{{{W_FEED,80,-80},{W_BEND,-100,100},{W_GEOM,50,70}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,-90,90}},{{W_FEED,75,75},{W_SPAN,70,100},{W_SHIFT,-12,58}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* clarinet */ {BG_WARP_BRAID,4,5461,{{{W_FEED,-75,75},{W_BEND,-100,100},{W_GEOM,-60,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_BACK,-70,80}},{{W_FEED,80,80},{W_SPAN,70,100},{W_SHIFT,-20,25}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* flute */ {BG_WARP_SPRING,2,4096,{{{W_FEED,75,-75},{W_BEND,-100,100},{W_GEOM,60,60}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,-90,90}},{{W_FEED,80,85},{W_SPAN,70,100},{W_SHIFT,-100,100}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* brass reed */ {BG_WARP_TWIN,1,4137,{{{W_FEED,-75,80},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,60,100}},{{W_FEED,90,90},{W_SPAN,70,100},{W_SHIFT,-6,6}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* breath prism */ {BG_WARP_BRAID,3,3068,{{{W_FEED,-70,75},{W_BEND,-100,100},{W_GEOM,-80,80}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,70,-50}},{{W_FEED,85,90},{W_SPAN,70,100},{W_SHIFT,-8,8}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* guitar */ {BG_WARP_SPRING,8,4096,{{{W_FEED,-65,75},{W_BEND,-100,100},{W_GEOM,-80,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,20,70}},{{W_FEED,-80,88},{W_SPAN,70,100},{W_SHIFT,-100,100}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* violin */ {BG_WARP_NEST,4,2531,{{{W_FEED,-75,75},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,-80,90}},{{W_FEED,75,80},{W_SPAN,70,100},{W_SHIFT,58,-58}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* cello */ {BG_WARP_TWIN,1,2531,{{{W_FEED,-75,80},{W_BEND,-100,100},{W_GEOM,-80,60}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,-50,90}},{{W_FEED,88,88},{W_SPAN,70,100},{W_SHIFT,-8,100}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* contrabass */ {BG_WARP_BRAID,9,3277,{{{W_FEED,-80,75},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_GEOM,-90,90}},{{W_FEED,85,80},{W_SPAN,70,100},{W_SHIFT,-100,42}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* sitar */ {BG_WARP_SPRING,11,4096,{{{W_FEED,-80,88},{W_BEND,-100,100},{W_GEOM,-100,100}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_BEND,-90,90}},{{W_FEED,-85,88},{W_SPAN,70,100},{W_SHIFT,-42,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* mandolin */ {BG_WARP_BRAID,2,4343,{{{W_FEED,-75,80},{W_BEND,-100,100},{W_GEOM,-70,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,0,80}},{{W_FEED,-85,88},{W_SPAN,70,100},{W_SHIFT,58,100}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* viola */ {BG_WARP_SPRING,3,4096,{{{W_FEED,-70,75},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_BACK,-60,80}},{{W_FEED,88,90},{W_SPAN,70,100},{W_SHIFT,-42,42}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* boombass */ {BG_WARP_NEST,13,6627,{{{W_FEED,-80,80},{W_BEND,-100,100},{W_GEOM,-60,80}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,50,100}},{{W_FEED,-85,88},{W_SPAN,70,100},{W_SHIFT,-100,-30}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* bowl */ {BG_WARP_TWIN,1,6627,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,40,90}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-30,100}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* harp */ {BG_WARP_BRAID,15,2531,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_BEND,-90,90}},{{W_FEED,-88,90},{W_SPAN,70,100},{W_SHIFT,-100,58}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* kick */ {BG_WARP_NEST,6,2531,{{{W_FEED,-75,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_BEND,-80,90}},{{W_FEED,-80,90},{W_SPAN,70,100},{W_SHIFT,-100,42}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* snare */ {BG_WARP_BRAID,5,3277,{{{W_FEED,-75,80},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_SHIFT,30,100}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-12,25}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* tom */ {BG_WARP_TWIN,1,2731,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,40,100}},{{W_FEED,-80,90},{W_SPAN,70,100},{W_SHIFT,-58,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* tabla */ {BG_WARP_TWIN,1,3277,{{{W_FEED,80,-80},{W_BEND,100,-100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,30,90}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,25,-42}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* crash */ {BG_WARP_BRAID,10,5461,{{{W_FEED,-80,80},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,40,90}},{{W_FEED,-80,90},{W_SPAN,70,100},{W_SHIFT,-100,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* ride */ {BG_WARP_TWIN,1,5793,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,30,100}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,58,-58}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* tamtam */ {BG_WARP_NEST,9,6627,{{{W_FEED,-80,88},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_FOLD,50,100}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-100,42}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* sheet */ {BG_WARP_SPRING,14,4096,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_FOLD,30,90}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-58,-100}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}},
 /* anvil */ {BG_WARP_BRAID,1,2531,{{{W_FEED,-80,85},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-75,-100},{W_BEND,-90,90}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-42,58}},{{W_FEED,-30,35},{W_BACK,-100,100},{W_FOLD,80,100}}}},
 /* coil */ {BG_WARP_SPRING,15,4096,{{{W_FEED,-80,88},{W_BEND,-100,100},{W_GEOM,-90,90}},{{W_FEED,55,60},{W_SPAN,-100,-75},{W_SHIFT,42,100}},{{W_FEED,-85,90},{W_SPAN,70,100},{W_SHIFT,-12,58}},{{W_FEED,-30,35},{W_BACK,100,100},{W_FOLD,80,100}}}}
};
/* Temper: how much of all that suits the creature, in percent. world: how far the
 * network may take over; drift: whether what comes round again comes back higher or
 * lower, which soon buries a tone, so only for who floats, climbs or lets go; will:
 * how much the organs change by themselves; air: how much noise a partner of noise
 * may bring. A clear voice stays clear, and the wild ones stand out. */
typedef struct {uint8_t world,drift,will,air;} temper;
static const temper tempers[BG_ALL_MODELS]={
 /* stentor: one clear call */ {40,0,40,0},
 /* earthworm: slides, does not fray */ {50,0,50,0},
 /* jellyfish: round and wet */ {50,0,40,0},
 /* anemone: a deep, slow sway */ {45,0,40,0},
 /* diatom: glass, clean */ {35,0,25,0},
 /* xylem: bubbles that rise */ {50,100,35,35},
 /* paramecium: swallows, no more */ {58,0,30,0},
 /* tadpoles: light and quick */ {40,0,35,0},
 /* lamprey: may bite */ {45,0,60,0},
 /* vocal folds: a voice to be understood */ {35,0,30,0},
 /* fern: green wood, one pluck */ {40,0,25,0},
 /* neuron: a signal, not static */ {45,0,40,40},
 /* tree rings: slow and warm */ {50,0,50,0},
 /* roots: dark, dense */ {50,0,50,0},
 /* cochlea: a spiral that rings on */ {50,0,30,0},
 /* feather: light and dry */ {30,0,20,0},
 /* moth: soft wings */ {40,0,40,0},
 /* amoeba: flows into every shape */ {65,100,80,0},
 /* mitosis: two pure bells */ {35,0,25,0},
 /* mycelium: all of it is network */ {60,60,70,0},
 /* heart: a beat needs no cloud */ {20,0,25,0},
 /* fishbone: dry bones */ {25,0,20,60},
 /* tortoise: a solid shell */ {42,0,20,0},
 /* flytrap: quick and precise */ {48,0,20,0},
 /* dandelion: gone with the wind */ {50,100,50,0},
 /* liberty caps: a little out of this world */ {50,0,50,0},
 /* sunflower: one golden glow */ {45,0,35,0},
 /* manta: glides through deep water */ {50,100,45,60},
 /* beetle: hard armour */ {38,0,15,0},
 /* tendril: springs back */ {40,0,35,0}
};
/* What two knobs do together and neither does alone. HARMONICS is the body,
 * TIMBRE the touch, MORPH time and FM tension, in every model; the amounts
 * follow their product: first end when they pull apart, second when they agree.
 * Order: body-touch, body-time, body-tension, touch-time, touch-tension,
 * time-tension. */
static const route meetings[3][6][2]={
 {{{COMB,-60,60},{W_BEND,-70,70}},{{SPREAD,-60,80},{W_SPAN,-50,50}},{{SIZE,-50,50},{W_BACK,-60,80}},
  {{CHIFF,-50,70},{W_FOLD,40,80}},{{PD,-40,50},{W_SHIFT,-14,14}},{{FLUTTER,-50,50},{W_GEOM,-80,80}}},
 {{{POINT,-60,60},{W_BEND,-70,70}},{{STIFF,-60,60},{W_GEOM,-80,80}},{{SIZE,-50,50},{W_SPAN,-50,60}},
  {{RING,-30,40},{W_FOLD,40,80}},{{CHIFF,-50,70},{W_BACK,-60,80}},{{SPREAD,-60,80},{W_SHIFT,-14,14}}},
 {{{BG_S_BRIGHT,-50,50},{W_BEND,-70,70}},{{BG_S_RING,-40,40},{W_SPAN,-50,60}},{{BG_S_GLIDE,-60,60},{W_FOLD,40,80}},
  {{BG_S_WHERE,-60,60},{W_SHIFT,-14,14}},{{BG_S_AIR,-40,50},{W_BACK,-60,80}},{{BG_S_ROLL,0,45},{W_BEND,-60,60}}}
};
/* Beyond normal playing. Four routes per model bend with effort, in percent at
 * a bare touch, halfway past natural and at the very end; natural is zero. They
 * may turn back halfway, so pushing harder keeps finding other sounds. */
typedef struct {uint8_t target;int8_t soft,mid,full;} strain_route;
static const strain_route strains[BG_ALL_MODELS][4]={
 /* trumpet */ {{COLOR,-80,50,100},{RING,-30,70,90},{FOCUS,0,70,-30},{SIZE,20,-20,-60}},
 /* trombone */ {{COLOR,-80,40,90},{RING,-30,60,90},{COMB,-20,80,-60},{BUZZ,0,2,22}},
 /* flugelhorn */ {{NOISE,60,-20,20},{RING,-30,60,100},{COMB,-40,90,10},{COLOR,-60,30,90}},
 /* didgeridoo */ {{ALLOY,0,0,40},{RING,-30,60,100},{COLOR,-70,40,100},{SIZE,30,-20,-45}},
 /* recorder */ {{NOISE,70,-20,30},{RING,-30,80,100},{COMB,0,90,-80},{FOCUS,-20,50,80}},
 /* panflute */ {{NOISE,60,10,45},{RING,-30,80,100},{FOCUS,-30,80,100},{COMB,-30,-70,60}},
 /* clarinet */ {{COLOR,-90,40,100},{RING,-20,80,100},{SIZE,0,30,-70},{FLUTTER,0,50,0}},
 /* transverse flute */ {{NOISE,80,-10,25},{RING,-30,80,100},{COMB,0,90,-60},{FLUTTER,-20,0,60}},
 /* brass reed */ {{SPREAD,-50,60,100},{RING,-30,70,100},{COMB,-30,60,-80},{COLOR,-70,40,90}},
 /* breath prism */ {{SIZE,30,-70,70},{FOCUS,-40,60,30},{NOISE,90,-60,20},{RING,0,70,100}},
 /* guitar */ {{COLOR,-90,40,90},{POINT,50,-50,-80},{BUZZ,0,0,20},{RING,-20,30,60}},
 /* violin */ {{NOISE,70,-30,30},{POINT,40,-80,-30},{COLOR,-70,80,20},{COMB,-30,60,-80}},
 /* cello */ {{NOISE,70,-20,25},{POINT,40,-90,10},{COLOR,-70,90,10},{FOCUS,-20,60,80}},
 /* contrabass */ {{NOISE,60,-10,30},{POINT,40,-80,20},{COLOR,-60,90,-10},{FLUTTER,0,10,60}},
 /* sitar */ {{BUZZ,-60,20,40},{SPREAD,-30,60,100},{RING,-20,30,60},{COLOR,-70,20,60}},
 /* mandolin */ {{DETUNE,0,2,4},{CHIFF,-50,30,60},{RING,-20,30,60},{COLOR,-80,40,60}},
 /* viola */ {{NOISE,80,-30,25},{POINT,40,-80,0},{COMB,-40,80,-60},{COLOR,-70,70,30}},
 /* boombass */ {{COLOR,-80,50,100},{BUZZ,0,15,40},{SIZE,0,-60,50},{RING,-30,30,50}},
 /* singing bowl */ {{COLOR,-90,50,80},{RING,-10,20,40},{ALLOY,0,-10,25},{DETUNE,-20,35,60}},
 /* gravity harp */ {{COLOR,-80,40,60},{STIFF,0,50,-60},{SPREAD,-30,70,100},{RING,-20,20,40}},
 /* kick */ {{BG_S_HARD,-60,40,80},{BG_S_GLIDE,-60,60,100},{BG_S_RING,-30,20,70},{BG_S_SHELL,0,-40,60}},
 /* snare */ {{BG_S_HARD,-60,40,80},{BG_S_WIRES,-60,20,50},{BG_S_GLIDE,-60,40,100},{BG_S_WHERE,-40,60,100}},
 /* tom */ {{BG_S_HARD,-70,30,80},{BG_S_GLIDE,-60,50,100},{BG_S_RING,-30,30,60},{BG_S_SHELL,0,50,-60}},
 /* tabla */ {{BG_S_HARD,-60,30,80},{BG_S_GLIDE,-60,60,100},{BG_S_WHERE,-20,60,-60},{BG_S_RING,-20,20,60}},
 /* crash */ {{BG_S_HARD,-80,30,80},{BG_S_GLIDE,-60,60,100},{BG_S_BRIGHT,-40,40,60},{BG_S_WIRES,0,0,20}},
 /* ride */ {{BG_S_HARD,-70,30,80},{BG_S_GLIDE,-60,70,100},{BG_S_ROOM,0,60,-60},{BG_S_WIRES,0,10,30}},
 /* tam tam */ {{BG_S_HARD,-70,40,90},{BG_S_GLIDE,-60,50,100},{BG_S_BRIGHT,-30,50,80},{BG_S_AIR,-20,30,60}},
 /* steel sheet */ {{BG_S_HARD,-70,40,90},{BG_S_GLIDE,-60,60,100},{BG_S_SHELL,0,50,-60},{BG_S_WIRES,0,5,30}},
 /* anvil */ {{BG_S_HARD,-70,40,80},{BG_S_RING,-20,40,60},{BG_S_WIRES,0,4,12},{BG_S_SHELL,0,-50,60}},
 /* coil */ {{BG_S_HARD,-70,40,80},{BG_S_GLIDE,-60,60,100},{BG_S_WIRES,0,20,45},{BG_S_STIFF,0,40,-60}}
};
/* Which partial speaks when a pipe is overblown, first and second step; which
 * harmonic a bow whistles and by how many periods it then skips; on which
 * partial a plucked string feeds back, and how far a hard pluck bends it (Q12). */
static const uint16_t beyond[BG_MODEL_COUNT][2]={
    {2,3},{2,3},{2,4},{3,5},{2,3},{3,5},{3,5},{2,3},{3,5},{2,3},
    {2,120},{3,2},{2,2},{4,3},{4,200},{2,90},{2,3},{2,420},{1,0},{3,260}
};
/* Loudness correction halfway past natural and at the end, 1/8 dB. */
static const int8_t strain_level[BG_ALL_MODELS][2]={
    {  60,  41},
    { -11,  18},
    {  -4, -10},
    { -42, -43},
    {   9,  17},
    { -15,  13},
    { -21, -44},
    {  20,  30},
    { -53, -73},
    {   2, -81},
    {  16,  32},
    {  20, -81},
    {  38, -22},
    {  28,  39},
    { -31, -42},
    {  -3,  -9},
    {  32,  -1},
    { -28,   1},
    {   2,  -4},
    {  14,  17},
    { -45, -82},
    { -12, -30},
    { -32, -68},
    {  18,-101},
    { -26, -48},
    {   1,  -6},
    { -25, -69},
    {  -6, -29},
    {-120,-120},
    { -12, -16},
};
const char *bg_wind_knob_name(unsigned model,unsigned knob){
    return model<BG_ALL_MODELS&&knob<BG_KNOBS?macros[model][knob].name:0;
}
void bg_panel_center(bg_panel *p){
    for(unsigned i=0;i<BG_KNOBS;++i){p->knob[i]=i==BG_KNOB_BITE?0:16384;p->cv[i]=0;}
    p->timbre_amount=p->morph_amount=0;p->patched=0;p->level=BG_NATURAL;p->sync=0;p->alive=0;
}
/* 2^x for |x| < 8, both Q12; within 0.3%. */
static int32_t exp2_q12(int32_t x){
    int32_t whole=(x+32768)/4096-8,f=x-whole*4096;
    const int32_t y=4096+((f*(2687+((1409*f)>>12)))>>12);
    return whole>=0?y<<whole:y>>-whole;
}
static int32_t amount(const bg_wind *w,unsigned mod,int32_t scale){return mul(w->mod[mod],scale);}
/* Twice as far, in octaves, for whatever has room for it: see `roomy`. */
static int32_t far_amount(const bg_wind *w,unsigned mod,int32_t scale){return mul(w->mod[mod],scale)*2;}
/* Coupling angles from inverted, through none, to eight times the original. */
static int32_t spread_of(const bg_wind *w){
    const int32_t s=w->mod[SPREAD],g=w->mod[W_GEOM];
    return 16384+mul(s,s<0?16384:32767)+mul(g,g<0?24000:32767)*(g<0?1:3);
}
/* Solids only have a name and a pitch here; their physics is in dsp/solid.c. */
#define SOLID_INFO(n,p) {n,p,PLUCK,0,0,0,0,0,0,0,0,0,4096,7,10,32767}
static const bg_wind_preset solid_info[BG_SOLID_MODELS]={
    SOLID_INFO("Heart",52000),SOLID_INFO("Fishbone",185000),SOLID_INFO("Tortoise",110000),SOLID_INFO("Flytrap",146832),SOLID_INFO("Dandelion",98000),
    SOLID_INFO("Toadstool",103826),SOLID_INFO("Sunflower",62000),SOLID_INFO("Manta",123000),SOLID_INFO("Beetle",392000),SOLID_INFO("Tendril",98000)
};
static int is_solid(const bg_wind *w){return w->model>=BG_MODEL_COUNT;}
const bg_wind_preset *bg_wind_info(unsigned model) {
    return model<BG_MODEL_COUNT?&presets[model]:model<BG_ALL_MODELS?&solid_info[model-BG_MODEL_COUNT]:0;
}
/* Original resonator profiles. Auxiliary lengths are relative to the main
 * round trip (closed bores still invert the principal return). Each model
 * has a different small body/air/sympathetic cluster; the two existing
 * coupled courses keep their original length ratio. */
typedef struct {uint16_t ratio[3];int16_t angle[3];uint16_t gain, radiation;} vector_profile;
static const vector_profile vectors[BG_MODEL_COUNT]={
    {{2048,1365,0},{ 1800,-1200,0},28500,4400}, /* trumpet */
    {{3072,1638,0},{ 1700, 1000,0},27800,4000}, /* trombone */
    {{2731,2048,0},{ 1300,-1000,0},28000,3600}, /* flugelhorn */
    {{3072,2048,0},{ 1800,  900,0},28200,4400}, /* didgeridoo */
    {{2048,1024,0},{ 1250,-1000,0},27000,3200}, /* recorder */
    {{3072,1365,0},{ 1400, 1000,0},27500,4200}, /* panflute */
    {{2731,1638,0},{ 1200,-1300,0},28000,3700}, /* clarinet */
    {{2048,1365,0},{ 1000,  800,0},27000,3000}, /* transverse flute */
    {{3072,2048,1365},{2100,-1600,1100},28500,6000}, /* brass reed */
    {{2731,2048,1024},{2300,1600,-1200},28200,6000}, /* breath prism */
    {{3072,2048,0},{ 1450,-1000,0},30400,4500}, /* guitar */
    {{2731,1638,0},{ 1600, 1100,0},28600,4100}, /* violin */
    {{3072,2048,0},{ 1500,-1200,0},28900,4800}, /* cello */
    {{3072,1638,0},{ 1200, 1200,0},28700,4500}, /* contrabass */
    {{2048,1365,0},{ 1800,-1500,0},31000,6000}, /* sitar */
    {{2731,2048,0},{ 1200, 1100,0},30000,4300}, /* mandolin */
    {{3072,2048,0},{ 1500, -900,0},28700,4400}, /* viola */
    {{2048,1365,0},{ 1250,-1000,0},30900,6000}, /* cinematic sub */
    {{2048,1365,0},{  900, -700,0},26000,1500}, /* singing bowl */
    {{2048,1638,1365},{2200, 1600,-1300},30700,6500} /* gravity harp */
};
/* Acoustic voices. PD bends the phase of the exciter seed only, so the bore or
 * string still filters it; depth follows breath. The feed-forward comb is a
 * second position on the same travelling wave (no extra memory). The body has
 * fixed resonances that do not move with pitch. Values are hand-voiced
 * starting points, not measurements of real instruments. */
typedef struct {uint16_t hz,bandwidth;int16_t gain;} formant;
typedef struct {
    int16_t pd,pd_onset;            /* sustained and onset phase bend, Q15 */
    int16_t comb,comb_pos;          /* gain, position within the round trip, Q15 */
    int16_t chiff;uint8_t decay;    /* onset noise, decay shift */
    int16_t direct;                 /* share of the unfiltered signal, Q15 */
    uint16_t level;                 /* make-up gain after the body, Q12 */
    formant body[BG_VOICE_BODY];
} voice_profile;
static const voice_profile voices[BG_MODEL_COUNT]={
 /* Open brass: shared exciter, a bell that gets lower and rounder. */
 {31565,-9000, 9000, 6500, 2200, 9, 9000,2351,{{1150,700,22000},{2300,1100,26000},{3600,1800,17000},{480,500,9000}}}, /* trumpet */
 {19170,-9000, 7000, 8200, 1800,10,11000,2437,{{520,260,26000},{1050,500,22000},{1900,900,14000},{240,180,12000}}}, /* trombone */
 { 9000,-4000, 3000,10000, 3000,11,19000,1368,{{400,240,24000},{760,420,14000},{1500,900,5000},{0,0,0}}}, /* flugelhorn */
 {12000,-9000, 6000, 7000, 3500,10, 5000,4000,{{170,160,12000},{560,140,20000},{1550,170,30000},{2500,320,18000}}}, /* didgeridoo: the player's mouth, not a bell */
 /* Air jets: open pipes keep their octave, stopped pipes only odd partials. */
 { 8850,12000,-7000,14500,15000,10,24000,1892,{{1100,900,8000},{2700,900,9000},{4800,1600,12000},{620,400,6000}}}, /* recorder */
 { 2120, 9000,    0, 8000,30000,11,22000,1680,{{900,700,7000},{2100,1500,15000},{4200,3000,15000},{0,0,0}}}, /* panflute */
 {16800,-6000, 2500, 5000, 1000, 9,12000,1802,{{1500,600,24000},{3100,1200,18000},{380,300,16000},{0,0,0}}}, /* clarinet */
 { 8820, 6000,-9000,16384, 9000,10,18000,1808,{{750,500,16000},{1500,900,12000},{6000,3500,14000},{0,0,0}}}, /* transverse flute */
 {23780,-3000,12000, 4000, 3000, 9, 3000,8756,{{980,520,24000},{2850,600,30000},{620,400,14000},{4200,900,12000}}}, /* brass reed: nasal shawm */
 {22950, 4000,    0, 8000, 9000,12, 1500,15196,{{690,110,30000},{1180,130,26000},{2600,200,20000},{3400,280,14000}}}, /* breath prism: sung vowel */
 /* Strings: air mode, wood modes and a broad upper hill per body size. */
 {    0,    0, 9000, 7300,14000, 7,16000,2878,{{105,28,22000},{205,40,24000},{410,90,15000},{2300,1800,18000}}}, /* guitar */
 {    0,    0,17000, 3900, 9000,11, 7000,5199,{{280,60,26000},{460,70,30000},{560,80,26000},{2600,1500,25000}}}, /* violin */
 {    0,    0,15000, 4200, 8000,12, 9000,9184,{{98,30,24000},{175,40,28000},{225,60,24000},{1500,900,14000}}}, /* cello */
 {    0,    0,11000, 6000, 7000,12,12000,5894,{{62,24,24000},{102,34,28000},{165,60,20000},{650,500,12000}}}, /* contrabass */
 {    0,    0,14000, 3000,16000, 6, 9000,8676,{{140,60,12000},{520,140,18000},{1300,400,26000},{3600,1600,28000}}}, /* sitar */
 {    0,    0,12000, 4100, 7000, 5,11000,8288,{{205,30,15000},{445,100,17000},{800,200,22000},{2900,1500,26000}}}, /* mandolin */
 {    0,    0,16000, 5200, 9000,12, 7000,5852,{{222,75,20000},{350,95,23000},{430,120,20000},{1150,420,24000}}}, /* viola */
 {    0,    0, 7500, 7500,20000, 9,24000,3436,{{46,24,24000},{84,36,20000},{170,120,12000},{0,0,0}}}, /* cinematic sub */
 {    0,    0,    0, 8000, 4000, 7,32767,2848,{{0,0,0},{0,0,0},{0,0,0},{0,0,0}}}, /* singing bowl */
 {    0,    0, 4000, 6800, 5000, 6,20000,4653,{{150,60,14000},{310,90,18000},{640,190,20000},{1400,600,16000}}} /* gravity harp */
};
/* Struck bowl: bending modes near 1 : 2.76 : 5.2 : 8.3 (Q12). A real bowl is
 * never perfectly round, so the lower modes split into pairs that beat. */
#define MALLET_AREA 24u
static const uint16_t bowl_ratio[BG_VOICE_MODES]={4096,4114,11305,11341,21299,33997};
static const uint16_t bowl_t60[BG_VOICE_MODES]={14000,12500,6500,6000,2300,800};
static const int16_t bowl_gain[BG_VOICE_MODES]={13000,7500,8000,4500,6000,4500};
static void bowl_tune(bg_wind *w,uint32_t pitch){
    const int32_t ring=exp2_q12(far_amount(w,RING,16384)),stretch=4096+amount(w,ALLOY,2200),split=4096+(w->mod[DETUNE]>0?amount(w,DETUNE,28000):amount(w,DETUNE,4096));
    for(unsigned i=0;i<BG_VOICE_MODES;++i){
        /* Smaller, higher bowls ring for less time. */
        uint32_t t=(uint32_t)((uint64_t)bowl_t60[i]*416000u/(pitch+220000u));
        t=(uint32_t)lim((int32_t)(((int64_t)t*ring)>>12),40,60000);
        /* The first mode stays the note; alloy moves the others, beat the pairs. */
        const unsigned base=i==1||i==3?i-1u:i;
        const uint32_t ratio=(uint32_t)(4096+((bowl_ratio[base]-4096)*stretch>>12)+((bowl_ratio[i]-bowl_ratio[base])*split>>12));
        bg_resonator_mode(&w->modes[w->bank][i],w->rate/2u,(uint32_t)((uint64_t)pitch*ratio/4096u),t,MALLET_AREA);
    }
}
/* Materials. Damping scales the high-frequency loss of the loop (Q8). T60 is
 * the ring of a 220 Hz string and stiffness the share of the round trip that is
 * dispersive (Q12, sharper high partials); both are for strings only. Body
 * scales the bandwidth of the body resonances (Q8): wood is broad, metal and
 * glass are narrow. Grain is extra bow or edge noise from a rough surface.
 * Values follow the usual order between materials; they are hand-set, not
 * measured on real samples. */
enum { NONE, STEEL, PIANO_WIRE, NYLON, GUT, BRONZE_WOUND, PHOSPHOR_BRONZE,
       YELLOW_BRASS, GOLD_BRASS, NICKEL_SILVER, SILVER, BELL_BRONZE, ALUMINIUM,
       PEARWOOD, GRENADILLA, BAMBOO, EUCALYPTUS, GLASS, SPRUCE, CEDAR, MAPLE, GOURD, BIRCH };
typedef struct {const char *name;uint16_t damping,t60_ms,stiffness,body,grain;} material;
static const material materials[]={
 [NONE]           ={"-",               256,   0,  0,256,  0},
 [STEEL]          ={"steel",           130,3800, 70,256,  0},
 [PIANO_WIRE]     ={"piano wire",       90,5200,330,256,  0},
 [NYLON]          ={"nylon",           400,2300, 25,256,  0},
 [GUT]            ={"gut",             440,1300, 40,256,650},
 [BRONZE_WOUND]   ={"wound bronze",    240,3600,130,256,  0},
 [PHOSPHOR_BRONZE]={"phosphor bronze", 170,3000,100,256,  0},
 [YELLOW_BRASS]   ={"yellow brass",    200,   0,  0,190,  0},
 [GOLD_BRASS]     ={"gold brass",      290,   0,  0,235,  0},
 [NICKEL_SILVER]  ={"nickel silver",   235,   0,  0,205,  0},
 [SILVER]         ={"silver",          180,   0,  0,175,  0},
 [BELL_BRONZE]    ={"bell bronze",     256,   0,  0,256,  0},
 [ALUMINIUM]      ={"aluminium",       150,   0,  0, 90,  0},
 [PEARWOOD]       ={"pearwood",        360,   0,  0,300,350},
 [GRENADILLA]     ={"grenadilla",      285,   0,  0,265,100},
 [BAMBOO]         ={"bamboo",          430,   0,  0,390,900},
 [EUCALYPTUS]     ={"eucalyptus",      330,   0,  0,280,120},
 [GLASS]          ={"glass",           110,   0,  0,190,  0},
 [SPRUCE]         ={"spruce",          256,   0,  0,150,  0},
 [CEDAR]          ={"cedar",           256,   0,  0,240,  0},
 [MAPLE]          ={"maple",           256,   0,  0,120,  0},
 [GOURD]          ={"gourd",           256,   0,  0,360,  0},
 [BIRCH]          ={"birch",           256,   0,  0,210,  0},
};
/* String or bore, then body. Winds use one material for both. */
static const uint8_t made_of[BG_MODEL_COUNT][2]={
    {YELLOW_BRASS,YELLOW_BRASS},{NICKEL_SILVER,YELLOW_BRASS},{GOLD_BRASS,GOLD_BRASS},{EUCALYPTUS,EUCALYPTUS},
    {PEARWOOD,PEARWOOD},{BAMBOO,BAMBOO},{GRENADILLA,GRENADILLA},{SILVER,SILVER},
    {YELLOW_BRASS,YELLOW_BRASS},{GLASS,GLASS},
    {NYLON,CEDAR},{STEEL,SPRUCE},{STEEL,MAPLE},{GUT,SPRUCE},{STEEL,GOURD},
    {PHOSPHOR_BRONZE,MAPLE},{GUT,CEDAR},{BRONZE_WOUND,BIRCH},{BELL_BRONZE,BELL_BRONZE},{PIANO_WIRE,ALUMINIUM}
};
static const material *wave_material(unsigned model){return &materials[made_of[model][0]];}
const char *bg_wind_material(unsigned model,int body){
    if(model>=BG_MODEL_COUNT){
        const bg_solid_info *s=bg_solid_about(model-BG_MODEL_COUNT);
        return s?body?s->body:s->material:0;
    }
    return materials[made_of[model][body?1:0]].name;
}
/* The two-point loss filter is strongest at one half. */
static int16_t loop_loss(unsigned model){
    return (int16_t)lim(presets[model].loss*(int32_t)wave_material(model)->damping/256,900,16384);
}
/* Loop loss per round trip for a ring time, Q15; higher notes ring shorter. */
static int32_t ring_loss(const bg_wind *w,const material *m,uint32_t pitch){
    const uint64_t t60=((uint64_t)m->t60_ms*660000u/(pitch+440000u)*(uint32_t)exp2_q12(far_amount(w,RING,16384)))>>12;
    return (int32_t)(UINT64_C(226354000000)/((t60?t60:1u)*pitch));
}
static int32_t let_in(const bg_wind *w,unsigned i);
/* A second oscillator that bends the phase of the one behind lip, reed, jet or
 * bow. It listens to the bore or string, to itself and to the feedback points,
 * so the instrument modulates its own source. This is what sets apart models
 * with the same kind of exciter. An even ratio keeps the odd partials of a
 * closed pipe. index: 100 percent is half a turn; onset adds to it in the attack
 * (or takes away); bore and self: how much it hears of them. cross: how much it
 * hears of the first oscillator, the one it bends (without its sign in a closed
 * pipe, or even partials would appear). That is cross modulation, for
 * one of every two models that lie close together. */
typedef struct {uint16_t ratio;int8_t index,onset,bore,self,cross;} second;
static const second seconds[BG_STRING_MODELS+BG_WIND_MODELS]={
 /* trumpet: an octave that opens with the bore */ {8192,8,0,90,0,0},
 /* trombone: a rasp a twelfth up that hears its own slide */ {12288,33,0,30,0,0},
 /* flugelhorn: a small bell two octaves up, each rings in the other */ {16384,45,40,0,0,50},
 /* didgeridoo: an octave from loose lips, the even partials a closed tube lacks */ {8192,12,30,70,0,0},
 /* recorder: a thin edge two octaves up */ {16384,13,20,0,0,0},
 /* panflute: only where the pipe answers, and with the knobs */ {8192,2,0,90,0,0},
 /* clarinet: high odd partials */ {16384,32,0,0,0,0},
 /* flute: it and a whip two octaves up lash each other, against Trumpet */ {16384,50,0,90,0,110},
 /* brass reed: a snarl high above the note that is snarled at in return, against Trumpet */ {28672,47,40,30,0,100},
 /* breath prism: glass, not in tune with the breath */ {17203,18,40,60,25,0},
 {0,0,0,0,0,0}, /* plucked or struck */
 /* violin: an octave in the rosin */ {8192,32,0,0,0,0},
 /* cello: a dark octave that is bowed by what it bows, against Violin and Contrabass */ {8192,34,0,0,0,50},
 /* contrabass: gut that leans on its own swing */ {4096,26,40,30,0,0},
 {0,0,0,0,0,0}, /* plucked or struck */
 {0,0,0,0,0,0}, /* plucked or struck */
 /* viola: an octave in the bow, stronger, that hears the string */ {8192,36,0,30,0,0},
 {0,0,0,0,0,0}, /* plucked or struck */
 {0,0,0,0,0,0}, /* plucked or struck */
 {0,0,0,0,0,0} /* plucked or struck */
};
/* Models that lie close to another one have a hard-synced oscillator where the
 * others bend a phase. It runs faster than the note and starts again with every
 * period of the note, so the note stays in tune and what moves is a ridge of
 * overtones. rest: its speed against the note, Q12, when nothing pushes; reach:
 * how much faster at full depth, which follows breath, attack, knobs and, for
 * the bow, grit. note: share of a plain sine at the note itself, percent,
 * which keeps its foot on the ground however high the ridge climbs. A cable in FM drives it at one volt an octave. */
typedef struct {uint16_t rest,reach;uint8_t note;} synced;
static const synced syncs[BG_WIND_MODELS+BG_STRING_MODELS]={
 /* trumpet: a blare that climbs with the breath, against Flute and Trombone */ {6144,36000,40},
 /* trombone: hardly climbs, a fixed throat, against Trumpet and Flugelhorn */ {6144,6000,30},
 {0,0,0},
 /* didgeridoo: every slap of the lips rings the mouth, whose pitch the tongue moves, against Jellyfish */ {12288,65000,50},
 {0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},
 {0,0,0},{0,0,0},{0,0,0},
 /* contrabass: the string slips twice and a bit in every period, against Flugelhorn */ {9216,16000,40},
 {0,0,0},{0,0,0},
 /* viola: the same, and more often with grit and a heavy bow, against Cello */ {9216,50000,40},
 {0,0,0},{0,0,0},{0,0,0}
};
int bg_wind_synced(unsigned model){return model<BG_MODEL_COUNT&&syncs[model].rest!=0;}
int32_t bg_wind_knob_value(const bg_wind *w,unsigned k){
    const bg_panel *p=&w->panel;
    if(k>=BG_KNOBS)return 0;
    int32_t x=k==BG_KNOB_BITE?p->knob[k]:lim(2*((int32_t)p->knob[k]-16384),-32767,32767);
    const int patched=(p->patched>>k)&1u;
    if(k==BG_KNOB_HARMONICS)x+=p->cv[k];
    else if(k==BG_KNOB_BITE){if(patched)x=bg_wind_synced(w->model)?0:2*mul(p->cv[k],p->knob[k]);}
    /* Twice over: one source can sweep from one end of the knob to the other. */
    else x+=2*mul(patched?p->cv[k]:let_in(w,k==BG_KNOB_MORPH),k==BG_KNOB_TIMBRE?p->timbre_amount:p->morph_amount);
    return lim(x,-32767,32767);
}
/* What a TIMBRE or MORPH attenuverter lets in while its jack is empty; a cable
 * replaces it. The first four move the knob itself, and with it everything the
 * knob reaches. The others are partners of the sound (dsp/twist.h) in front of
 * the network, given to models that lie close to another one. The other
 * direction of the attenuverter mirrors the movement or takes the second ratio.
 * ENV: decay from each note; a: its length as a shift, 8 is 0.17 s.
 * LFO: a: speed in 1/16 Hz; b: how long it takes to come in, in ms.
 * DRIFT: a slow random walk; a: speed in 1/16 Hz.
 * DICE: another value at every stroke.
 * NOISE: a, b: samples each value lasts. RING, SHIFT, PHASE: a, b: ratio to the
 * note, Q12. OSC: a saw at ratio a or a square at ratio b, both band-limited,
 * as loud as the model plays. No ring ratio is whole: a harmonic sound would leave an offset. */
enum { ENV, LFO, DRIFT, DICE, PARTNER, NOISE_SRC=PARTNER+BG_T_NOISE, RING_SRC=PARTNER+BG_T_RING, SHIFT_SRC=PARTNER+BG_T_SHIFT, PHASE_SRC=PARTNER+BG_T_PHASE, OSC_SRC=PARTNER+BG_T_OSC };
typedef struct {uint8_t kind;uint16_t a,b;} source;
static const source sources[BG_ALL_MODELS][2]={
 /* trumpet: a flash of lip; growl that throbs */ {{ENV,7,0},{LFO,88,350}},
 /* trombone: metal against Tuba; a hand that waves the plunger */ {{PHASE_SRC,4096,2048},{LFO,38,0}},
 /* flugelhorn: breath that wanders; a second horn a fourth below or an octave */ {{DRIFT,24,0},{SHIFT_SRC,3069,2048}},
 /* didgeridoo: a mouth that says wa-wa; the player sings along a fifth up, or growls below */ {{LFO,45,300},{OSC_SRC,6144,2048}},
 /* recorder: breath vibrato; two notes at once, against Flute */ {{LFO,75,400},{RING_SRC,6144,11305}},
 /* panflute: air through the whole note; puff */ {{NOISE_SRC,1,9},{ENV,7,0}},
 /* clarinet: vibrato of the reed; squawk that keeps the odd partials */ {{LFO,82,450},{PHASE_SRC,8192,6144}},
 /* flute: breath that wanders; whistling octave or twelfth, against Recorder */ {{DRIFT,40,0},{SHIFT_SRC,8192,12288}},
 /* brass reed: reed; a drone an octave or two below, against Clarinet */ {{ENV,8,0},{RING_SRC,2048,5120}},
 /* breath prism: whisper that comes and goes; a choir, or one that sings high */ {{DRIFT,12,0},{SHIFT_SRC,4137,8192}},
 /* guitar: never the same spot; twelve strings, or a bass along */ {{DICE,0,0},{SHIFT_SRC,8192,2048}},
 /* violin: vibrato in the bow; rosin */ {{LFO,90,300},{NOISE_SRC,2,14}},
 /* cello: a bow that wanders; one long swell */ {{DRIFT,18,0},{ENV,10,0}},
 /* contrabass: bite of the bow; a saw or square that growls an octave below, against Cello */ {{ENV,8,0},{OSC_SRC,2048,2048}},
 /* sitar: mizrab; wire that turns to metal, against Guitar */ {{ENV,7,0},{PHASE_SRC,12288,5793}},
 /* mandolin: a sweeping pick; the pair in octaves, as on a bigger sister */ {{LFO,14,0},{SHIFT_SRC,8192,2048}},
 /* viola: a bow that wanders; a halo a fifth or an octave up */ {{DRIFT,30,0},{SHIFT_SRC,6137,8192}},
 /* boombass: a sub oscillator: saw at the note, square below; decay */ {{OSC_SRC,4096,2048},{ENV,9,0}},
 /* singing bowl: a mallet that varies; a cracked bowl, against Guitar */ {{DICE,0,0},{RING_SRC,5793,2896}},
 /* gravity harp: a slow sweep; weather */ {{LFO,6,0},{DRIFT,8,0}},
 /* kick: a beater that varies; a machine, against Tom */ {{DICE,0,0},{PHASE_SRC,2048,6144}},
 /* snare: a stick that varies; more wires */ {{DICE,0,0},{NOISE_SRC,2,20}},
 /* tom: a mallet that varies; a second skin below or above, against Kick */ {{DICE,0,0},{SHIFT_SRC,3069,6137}},
 /* tabla: finger; the palm that lets go */ {{DICE,0,0},{ENV,8,0}},
 /* crash: a stick that varies; broken alloy, against Ride */ {{DICE,0,0},{RING_SRC,5612,2499}},
 /* ride: a stick that varies; a gong below, or a second cymbal */ {{DICE,0,0},{SHIFT_SRC,2048,5120}},
 /* tam tam: a mallet that varies; swells that come and go */ {{DICE,0,0},{LFO,5,0}},
 /* steel sheet: a hand that wanders; torn thunder, against Tam tam */ {{DRIFT,30,0},{NOISE_SRC,30,110}},
 /* anvil: a hammer that varies; ring */ {{DICE,0,0},{ENV,9,0}},
 /* coil: a finger that varies; a spring that clangs, against Tabla */ {{DICE,0,0},{RING_SRC,5793,2499}}
};
const char *bg_wind_source_name(unsigned model,unsigned which){
    static const char *const names[]={"Env","LFO","Drift","Dice","Noise","Ring mod","Shift","Phase","Osc"};
    return model<BG_ALL_MODELS&&which<2u?names[sources[model][which].kind]:0;
}
/* Cross modulation (dsp/cross.h) for what is plucked or struck and lies close to
 * another model. ratio to the note, Q12; depth while FM is at noon. */
typedef struct {uint16_t ratio,depth;} crossed;
static const crossed crosses[BG_ALL_MODELS]={
 {0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},
 {0,0},{0,0},{0,0},{0,0},{0,0},
 {0,0},
 {0,0},{0,0},
 /* singing bowl: two bells in one, against Mandolin */ {5793,8000},
 {0,0},
 {0,0},{0,0},
 /* tom: a dent in the shell, against Kick and Guitar */ {9211,10000},
 {0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0}
};
/* Strings that nobody plays, on the instruments that have them: tuned once, and
 * only a note with a partial there wakes one. rest is how loud at noon, Q15; the
 * knob mutes them to the left and lets them go to the right. */
typedef struct {uint8_t note[BG_SYMPATHY];uint8_t knob;uint16_t t60_ms;int16_t rest,full;} open_set;
static const open_set *open_strings(unsigned model){
    static const open_set guitar={{52,57,50,55,59},BG_KNOB_MORPH,2600,7000,20000}, /* E A D G B, the low two by their octave */
        violin={{55,62,69,76,0},BG_KNOB_HARMONICS,1500,6000,20000},                 /* G D A E */
        cello={{48,55,50,57,0},BG_KNOB_HARMONICS,2200,6000,20000},                  /* C G D A */
        bass={{40,45,38,43,0},BG_KNOB_HARMONICS,2600,6000,20000},                   /* E A D G */
        sitar={{60,62,64,67,69},BG_KNOB_HARMONICS,4000,14000,32000},                /* the taraf, a scale without a sour note */
        mandolin={{55,62,69,76,0},BG_KNOB_MORPH,1200,6000,20000},                   /* G D A E, short */
        damore={{57,62,66,69,74},BG_KNOB_MORPH,3500,11000,30000},                   /* viola d'amore: A D F# A D */
        harp={{60,62,64,67,69},BG_KNOB_BITE,3500,9000,26000};
    switch(model){
        case BG_GUITAR:return &guitar;case BG_VIOLIN:return &violin;case BG_CELLO:return &cello;
        case BG_CONTRABASS:return &bass;case BG_SITAR:return &sitar;case BG_VIOLA:return &damore;case BG_MANDOLIN:return &mandolin;
        case BG_GRAVITY_HARP:return &harp;default:return 0;
    }
}
int32_t bg_wind_sympathy(const bg_wind *w){return w->open.count?w->open.goal:0;}
/* Folds inside one cycle of the note (dsp/fold.h), for who has the time and gains a
 * voice of its own by it: every kind, place and knob was measured (tools/bench overlap).
 * In front of the network the instrument itself folds; inside it every echo is folded
 * once more than the one before. */
#define V(x) ((x)*32767/100)
static const bg_crease creases[BG_ALL_MODELS]={
 [2]={BG_FOLD_SELF,0,BG_KNOB_BITE,0,V(60),V(80)},         /* jellyfish: a bell that turns in on itself */
 [3]={BG_FOLD_CREASE,1,BG_KNOB_BITE,0,V(60),V(80)},       /* anemone: a mouth in pleats */
 [4]={BG_FOLD_CREASE,0,BG_KNOB_HARMONICS,0,V(60),V(80)},  /* diatom: facets in glass */
 [6]={BG_FOLD_CREASE,1,BG_KNOB_MORPH,0,V(60),V(80)},      /* paramecium: the fold of its groove */
 [8]={BG_FOLD_CREASE,0,BG_KNOB_BITE,0,V(60),V(80)},       /* lamprey: rows of teeth */
 [10]={BG_FOLD_REWIND,0,BG_KNOB_BITE,3,V(60),V(80)},      /* fern: rolls up and out again */
 [11]={BG_FOLD_CREASE,0,BG_KNOB_HARMONICS,0,V(60),V(80)}, /* neuron: a cortex in folds */
 [23]={BG_FOLD_REWIND,0,BG_KNOB_MORPH,2,V(60),V(80)},     /* flytrap: opens and shuts */
 [29]={BG_FOLD_REWIND,1,BG_KNOB_BITE,3,V(60),V(80)}       /* tendril: winds one way, then the other */
};
#undef V
static int in_front(unsigned model){return creases[model].kind&&!creases[model].inside;}
/* A string folds before the older notes join: each cycle belongs to one note. */
static int own_string(unsigned model){return model>=BG_WIND_MODELS&&model<BG_MODEL_COUNT;}
int32_t bg_wind_fold(const bg_wind *w){
    const bg_crease *const c=&creases[w->model];
    return !c->kind?0:c->inside?(w->warp.running&&w->warp.crease?w->warp.crest.depth:0):w->own.fold.running?w->own.fold.crest.depth:0;
}
static int32_t roll(bg_wind *w){ /* its own dice: the plain sound keeps its noise */
    w->dice=w->dice*1664525u+1013904223u;return (int32_t)w->dice>>16;
}
/* What reaches the knob itself. */
static int32_t let_in(const bg_wind *w,unsigned i){return sources[w->model][i].kind<PARTNER?w->source[i].value:0;}
/* A note or stroke begins. */
static void sources_begin(bg_wind *w){
    if(w->panel_on){
        const int32_t force=w->panel.alive?w->pressure:mul(w->pressure,w->effort>0?w->effort:0);
        w->contact=force;
        w->residue=lim(force+w->residue/2,0,32767);
    }
    w->envelope=32767*256;w->stamina=32767;bg_critter_touch(&w->critter,w->model,w->pressure);
    for(unsigned i=0;i<2u;++i){
        const source *s=&sources[w->model][i];
        if(s->kind==ENV)w->source[i].from=32767*256,w->source[i].value=32767;
        else if(s->kind==LFO)w->source[i].phase=0,w->source[i].age=0,w->source[i].value=0;
        else if(s->kind==DICE)w->source[i].value=lim(roll(w),-32767,32767);
    }
}
/* Save AXI space on reset and keep the motion pass out of the ITCM loop. */
#if defined(__GNUC__) && defined(__arm__) && !defined(__clang__)
#define BG_COMPACT __attribute__((noinline,optimize("Os")))
#else
#define BG_COMPACT
#endif
static BG_COMPACT void sources_clear(bg_wind *w){
    bg_knots_clear(&w->knots);w->stamina=0;for(unsigned i=0;i<5u;++i)w->bus[i]=w->bus_was[i]=0;
    for(unsigned i=0;i<3u;++i)w->solid.poke[i]=0;
    if(in_front(w->model))bg_fold_clear(&w->own.fold,&creases[w->model]);else bg_cross_clear(&w->own.cross);
    w->cross_depth=crosses[w->model].depth;
    const open_set *o=open_strings(w->model);
    if(o){bg_sympathy_set(&w->open,w->rate,o->note,o->t60_ms);w->open.depth=w->open.goal=o->rest;}else w->open.count=0;
    w->envelope=0;w->dice=UINT32_C(0x51ed270b)^(w->model*UINT32_C(0x9e3779b9));bg_twist_clear(&w->twist);
    for(unsigned i=0;i<2u;++i)w->source[i].value=w->source[i].from=w->source[i].age=0,w->source[i].phase=0;
    for(unsigned i=0;i<2u;++i){w->source[i].to=lim(roll(w),-32767,32767);if(sources[w->model][i].kind==DRIFT)w->source[i].from=lim(roll(w),-32767,32767);}
}
/* 1500 times a second. */
static void sources_step(bg_wind *w){
    for(unsigned i=0;i<2u;++i){
        const source *s=&sources[w->model][i];
        const uint32_t step=UINT32_MAX/24000u*s->a;           /* 1/16 Hz at 1500 a second */
        if(s->kind==ENV){w->source[i].from-=w->source[i].from>>s->a;w->source[i].value=w->source[i].from/256;}
        else if(s->kind==LFO){
            w->source[i].phase+=step;
            const int32_t come=s->b*3/2;
            if(w->source[i].age<come)++w->source[i].age;
            w->source[i].value=bg_sine_q15(w->source[i].phase)*(come?w->source[i].age*256/come:256)/256;
        }else if(s->kind==DRIFT){
            const uint32_t before=w->source[i].phase;w->source[i].phase+=step;
            if(w->source[i].phase<before){w->source[i].from=w->source[i].to;w->source[i].to=lim(roll(w),-32767,32767);}
            const int32_t t=(int32_t)(w->source[i].phase>>17),ease=mul(mul(t,t),98301-2*t); /* 3tt - 2ttt */
            w->source[i].value=w->source[i].from+mul(w->source[i].to-w->source[i].from,lim(ease,0,32767));
        }
    }
}
/* How far a partner of the sound is let in, signed; at most one per model. */
static int32_t partner(const bg_wind *w,const source **which){
    for(unsigned i=0;i<2u;++i){
        const source *s=&sources[w->model][i];
        if(s->kind<PARTNER)continue;
        *which=s;
        return (w->panel.patched>>(i?BG_KNOB_MORPH:BG_KNOB_TIMBRE))&1u?0:i?w->panel.morph_amount:w->panel.timbre_amount;
    }
    *which=0;return 0;
}
/* The knobs act as one. Pushes in the same direction combine as chances do,
 * a + b - ab, so none goes dead because another is already far; pushes in
 * opposite directions weigh against each other. */
typedef struct {int32_t up[BG_MODS],down[BG_MODS];} pushes;
static void push(pushes *p,unsigned target,int32_t x){
    int32_t *to=x<0?&p->down[target]:&p->up[target];
    const int32_t size=lim(x<0?-x:x,0,32767);
    *to+=size-mul(*to,size);
}
/* These move in octaves and reach twice as far where they are used. Force takes
 * half of that, so it does what it did. The others live between
 * two ends, so there a knob covers twice the way, up to the end itself. */
static int roomy(const bg_wind *w,unsigned i){
    return w->model<BG_MODEL_COUNT?i==RING||i==SIZE||i==FOCUS||i==POINT||i==W_GEOM:
        i==BG_S_STIFF||i==BG_S_RING||i==BG_S_BRIGHT||i==BG_S_HARD||i==BG_S_SHELL;
}
static void send(const bg_wind *w,pushes *p,const route *to,unsigned n,int32_t x){
    for(;n--;++to){
        int32_t share=x<0?-to->low:to->high;if(!share)continue;
        if(!roomy(w,to->target))share=lim(share*2,-100,100);
        push(p,to->target,x*share/100);
    }
}
static BG_COMPACT void macro_goals(const bg_wind *w,int32_t goal[BG_MODS]){
    static const uint8_t pair[6][2]={{0,1},{0,2},{0,3},{1,2},{1,3},{2,3}};
    pushes p;int32_t x[BG_KNOBS];
    for(unsigned i=0;i<BG_MODS;++i){p.up[i]=p.down[i]=0;if(w->strain[i])push(&p,i,roomy(w,i)?w->strain[i]/2:w->strain[i]);}
    for(unsigned k=0;k<BG_KNOBS;++k){
        x[k]=bg_wind_knob_value(w,k);if(!x[k])continue;
        send(w,&p,macros[w->model][k].to,3u,x[k]);
        send(w,&p,worlds[w->model].to[k],3u,mul(x[k],x[k]<0?-x[k]:x[k]));
    }
    /* A partner opens the network and the way back into the instrument, so what
     * it adds is played again and again. */
    const source *with;const int32_t let=partner(w,&with);
    if(let){const int32_t far=let<0?-let:let;push(&p,W_FEED,mul(far,15000));push(&p,W_BACK,mul(let,20000));push(&p,W_FOLD,mul(far,9000));}
    const route (*meet)[2]=meetings[w->model<BG_WIND_MODELS?0:w->model<BG_MODEL_COUNT?1:2];
    for(unsigned i=0;i<6u;++i){
        const int32_t both=mul(x[pair[i][0]],x[pair[i][1]]);
        if(both>300||both<-300)send(w,&p,meet[i],2u,both);
    }
    const temper *const temper_of=&tempers[w->model];
    for(unsigned i=0;i<BG_MODS;++i){
        /* Mostly it stretches and shrinks what the knobs already do, so each keeps
         * its own direction; a small part reaches every parameter. */
        const int32_t told=bg_organism_tells(&w->life,i)*temper_of->will/100,x=lim(p.up[i],0,32767)-lim(p.down[i],0,32767);
        goal[i]=told?lim(x+mul(x,told)*2+told/5,-32767,32767):x;
    }
    goal[W_FEED]=goal[W_FEED]*temper_of->world/100;goal[W_SHIFT]=goal[W_SHIFT]*temper_of->drift/100;
    if(w->panel.alive)for(unsigned i=0;i<BG_MOVES;++i){
        const bg_move *m=&bg_critters[w->model].move[i];if(m->kind==BG_STILL||m->target==BG_LOUD)continue;
        goal[m->target]=lim(goal[m->target]+bg_critter_moves(&w->critter,w->model,i),-32767,32767);
    }
}
/* Gills: one organ in the way back of the feedback network, for creatures that leave
 * the processor time for it. Chosen by how each is built: what opens and closes is a
 * filter, what has rings or ribs a comb, what drifts sways, what pumps or drips echoes.
 * The drawing of most follows it (bg_wind_gill). */
#define V(x) ((x)*32767/100)
static const bg_gill gills[BG_ALL_MODELS]={
 /* stentor: the funnel widens with the call */ {BG_GILL_LOW,BG_KNOB_HARMONICS,300,1150,V(35),V(45),V(12),V(30),700},
 /* earthworm: a swelling creeps from ring to ring */ {BG_GILL_SPLIT,BG_KNOB_MORPH,0,V(14),V(50),0,V(45),V(15),310},
 /* jellyfish: sways as it pumps */ {BG_GILL_WOW,BG_KNOB_TIMBRE,0,560,V(50),0,V(34),V(12),830},
 /* anemone: a deep swell */ {BG_GILL_LOW,BG_KNOB_MORPH,260,1000,V(45),V(10),V(35),V(-20),170},
 /* diatom: a glass slit, one high region */ {BG_GILL_BAND,BG_KNOB_TIMBRE,512,1024,V(50),V(20),V(8),V(40),230},
 /* xylem: drops that climb after each other */ {BG_GILL_ECHO,BG_KNOB_MORPH,310,V(60),V(70),0,V(10),V(30),190},
 /* paramecium: the groove to its mouth */ {BG_GILL_LOW,BG_KNOB_TIMBRE,-100,1150,V(45),V(20),V(20),V(45),420},
 /* tadpoles: a wriggling tail, quick and thin */ {BG_GILL_SPLIT,BG_KNOB_TIMBRE,0,V(9),V(40),V(20),V(35),V(20),2300},
 /* lamprey to mycelium: no time to spare */ {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
 {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
 /* heart: the second beat */ {BG_GILL_ECHO,BG_KNOB_MORPH,235,V(70),V(75),0,0,V(25),0},
 /* fishbone: ribs, evenly spaced */ {BG_GILL_SPLIT,BG_KNOB_HARMONICS,0,V(16),V(45),V(25),0,V(45),0},
 /* tortoise: a hollow shell */ {BG_GILL_BAND,BG_KNOB_HARMONICS,0,720,V(45),V(-25),V(20),V(-45),140},
 /* flytrap: the harder, the tighter it shuts */ {BG_GILL_LOW,BG_KNOB_TIMBRE,-100,1100,V(65),V(-85),V(12),V(-30),260},
 /* dandelion, liberty caps, sunflower, manta: enough to do */ {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
 /* beetle: thin plates that lift */ {BG_GILL_HIGH,BG_KNOB_MORPH,-128,820,V(35),V(65),V(12),V(35),510},
 /* tendril: springs back, a while later */ {BG_GILL_ECHO,BG_KNOB_HARMONICS,142,V(55),V(65),0,V(20),V(-30),370}
};
#undef V
int32_t bg_wind_gill(const bg_wind *w){return gills[w->model].kind&&w->warp.running?w->warp.shown:0;}
int32_t bg_wind_knob_alive(const bg_wind *w,unsigned k){
    if(k==BG_KNOB_BITE&&w->panel.sync&&bg_wind_synced(w->model))return lim(w->panel.sync*4,-32767,32767); /* the drawing goes along */
    return k<BG_KNOBS?lim(bg_wind_knob_value(w,k)+(bg_organism_organ(&w->life,k)+bg_organism_organ(&w->life,k+4u))/3,-32767,32767):0;
}
/* One heartbeat: knobs, force, sound and all parameters go in; what comes out
 * reaches every parameter with the next macro_goals. */
/* Its loudness, and the beats it adds by itself. */
static void strike_again(bg_wind *w,int32_t force);
static void creature(bg_wind *w,int32_t loud){
    const int32_t again=bg_critter_step(&w->critter,w->model,loud);
    if(again)strike_again(w,again);
    int32_t sway=4096;
    for(unsigned i=0;i<BG_MOVES;++i)if(bg_critters[w->model].move[i].target==BG_LOUD)sway+=bg_critter_moves(&w->critter,w->model,i)/8;
    w->sway=sway;
}
/* A sympathetic modulator in the live voice, ahead of the feedback network.
 * Ratio Q12, maximum modulation Q15. Each row picks an existing slow source
 * and a response to the measured motion of the object. */
enum { IMPACT, RISE, EDGE, DARK };
typedef struct { uint16_t ratio,depth; uint8_t source,response; } link_profile;
static const link_profile links[BG_ALL_MODELS]={
    [BG_RECORDER]          ={ 6144,14000,0,IMPACT},
    [BG_BRASS_REED]        ={ 2048,16000,0,DARK},
    [BG_BREATH_PRISM]      ={ 5100,18000,0,RISE},
    [BG_GUITAR]            ={ 1371,26300,0,DARK},
    [BG_VIOLIN]            ={14746,14000,0,EDGE},
    [BG_CELLO]             ={ 3072,17000,1,RISE},
    [BG_SITAR]             ={27182,26400,0,EDGE},
    [BG_VIOLA]             ={ 6811,14000,0,RISE},
    [BG_SINGING_BOWL]      ={ 9728,16000,0,DARK},
    [BG_KICK]              ={ 2457,19000,0,IMPACT},
    [BG_HOLLYWOOD_BOOMBASS]={  775,14800,1,DARK},
    [BG_TOM]               ={ 11018,25200,0,RISE},
    [BG_TABLA]             ={13824,16000,1,IMPACT}
};
static void link_step(bg_wind *w,int32_t loud,int32_t edge){
    const link_profile *p=&links[w->model];
    if(!p->depth)return;
    const int32_t motion=w->source[p->source].value;
    const int32_t brightness=lim(edge*5,0,32767);
    const int32_t shape=p->response==IMPACT?w->contact:
        p->response==RISE?w->residue-w->contact:
        p->response==EDGE?brightness:32767-brightness;
    const int32_t strength=lim(14500+shape/3+loud/5+motion/5,0,32767);
    const uint64_t step=((uint64_t)w->step*p->ratio)>>12;
    /* Fade the modulator between Fs/8 and 3 Fs/16. Hold the last
     * valid increment during a high-note fade instead of folding it. */
    int32_t goal=0;
    if(w->thrift<=1u && step<UINT32_C(0x30000000)){
        w->link_step=(uint32_t)step;
        goal=mul(p->depth,strength);
        if(step>UINT32_C(0x20000000))
            goal=mul(goal,(int32_t)((UINT32_C(0x30000000)-step)>>13));
    }
    const int32_t d=goal-w->link_depth;
    w->link_depth+=d/8+(d>0)-(d<0);
}
static BG_COMPACT void live(bg_wind *w){
    int32_t sense[BG_ORGANS],awake=w->effort>0?w->effort/2:0;
    for(unsigned k=0;k<BG_KNOBS;++k){
        const int32_t x=bg_wind_knob_value(w,k),far=mul(x,x);
        sense[k]=x;awake+=far-mul(awake,far);
    }
    /* A partner speaks to the organ of touch or of time, like the knob it sits on. */
    const source *with;const int32_t let=partner(w,&with);
    if(let){const unsigned organ=with==&sources[w->model][0]?BG_O_TOUCH:BG_O_TIME;const int32_t far=mul(let,let);sense[organ]=lim(sense[organ]+let,-32767,32767);awake+=(far-mul(awake,far))/2;}
    const int32_t loud=lim(w->sum_level/8,0,32767),edge=lim((int32_t)((int64_t)w->sum_edge*32767/(w->sum_level*2+400)),0,32767);
    w->sum_level=w->sum_edge=0;
    if(w->panel.alive){creature(w,loud);link_step(w,loud,edge);}
    else w->link_depth=0;
    sense[BG_O_BREATH]=lim(w->effort+w->envelope/256/2,-32767,32767);
    sense[BG_O_LOUD]=loud*2-32767;sense[BG_O_BRIGHT]=edge*2-32767;
    sense[BG_O_SPACE]=lim(w->warp.size*2,0,32767)-12000;
    /* Every parameter also speaks to one organ, so the circle is closed. */
    int32_t voice[BG_ORGANS]={0};
    for(unsigned i=0;i<BG_MODS;++i)voice[(i*3u+2u)%BG_ORGANS]+=w->mod[i]/3;
    for(unsigned i=0;i<BG_ORGANS;++i)sense[i]=lim(sense[i]+voice[i]/2,-32767,32767);
    bg_organism_step(&w->life,sense,awake,bg_wind_knob_value(w,BG_KNOB_MORPH));
}
static void settle(bg_wind *w);
static void bonds_set(bg_wind *w);
static void arrive(bg_wind *w){ /* no smoothing */
    int32_t goal[BG_MODS]={0};if(w->panel_on)macro_goals(w,goal);
    for(unsigned i=0;i<BG_MODS;++i)w->mod[i]=(int16_t)goal[i];
    settle(w);
}
/* Zero at natural force, 32767 at the end. */
static int32_t past(const bg_wind *w){return w->effort>0?w->effort:0;}
/* a at the middle, b at the end of the overblown half. */
static int32_t arc(int32_t e,int32_t a,int32_t b){
    return e<16384?a*e/16384:a+(b-a)*(e-16384)/16383;
}
/* Everything that follows from how hard the model is played. */
static void strain(bg_wind *w,int now){
    const int32_t p=w->pressure,goal=p<=BG_NATURAL?(p-BG_NATURAL)*32767/BG_NATURAL:(p-BG_NATURAL)*32767/(32767-BG_NATURAL);
    const int32_t d=goal-w->effort;
    if(d)w->effort=(int16_t)(now||(d<8&&d>-8)?goal:w->effort+d/8);
    const int32_t e=w->effort;
    for(unsigned i=0;i<BG_MODS;++i)w->strain[i]=0;
    for(unsigned i=0;i<4u;++i){
        const strain_route *r=&strains[w->model][i];
        w->strain[r->target]=(int16_t)(e<0?-e*r->soft/100:arc(e,r->mid*32767/100,r->full*32767/100));
    }
    if(e>0){ /* leaning harder opens the same door */
        w->strain[W_FEED]=(int16_t)(e*2/5);w->strain[W_FOLD]=(int16_t)(e/2);w->strain[W_BACK]=(int16_t)(e/3);
    }
    const int32_t trim=e>0?arc(e,strain_level[w->model][0]*128,strain_level[w->model][1]*128)/128:0;
    w->gain_goal=trim?(int32_t)(((int64_t)w->gain_note*exp2_q12(trim*85))>>12):w->gain_note;
    if(w->sway!=4096)w->gain_goal=(int32_t)(((int64_t)w->gain_goal*w->sway)>>12);
    if(w->model>=BG_MODEL_COUNT)return;
    const uint16_t *b=beyond[w->model];
    if(w->model<BG_WIND_MODELS){
        /* A register: it breaks upward late and falls back early. Just before
         * the break both notes fight, just after it the new one wins. */
        const uint8_t s=w->step_up;
        if(s==0&&e>13500)w->step_up=1;
        else if(s==1){if(e>26000)w->step_up=2;else if(e<9500)w->step_up=0;}
        else if(s==2&&e<21500)w->step_up=1;
        w->partial_goal=(uint8_t)(w->step_up==2?b[1]:b[0]);
        const int32_t fight=w->step_up?0:lim((e-5500)*2,0,15000);
        w->split_goal=(int16_t)(w->step_up?27500:fight);
        /* Nothing speaks above 9 kHz. */
        if((uint64_t)w->step*w->partial_goal>UINT64_C(4294967296)*3u/16u)w->split_goal=0;
    }else if(presets[w->model].exciter==BOW){
        /* First a whistling harmonic, then a bow so heavy that the string skips
         * whole periods and growls below its own note. */
        w->partial=(uint8_t)b[0];
        w->split_goal=(int16_t)(e<3000?0:e<11000?(e-3000)*3:e<17000?24000-(e-11000)*4:0);
        w->step_up=(uint8_t)(e>14000?lim((e-14000)/70,0,255):0);
    }else if(presets[w->model].exciter==PLUCK&&e>0&&w->howl_step!=w->step){
        w->howl_step=w->step;
        const uint32_t f=(uint32_t)(((uint64_t)w->step*w->rate*1000u)>>32)*b[0];
        bg_resonator_band(&w->howl,w->rate,f<9000000u?f:9000000u,f/8u<900000u?f/8u:900000u);
    }
}
static void body_tune(bg_wind *w){
    const voice_profile *v=&voices[w->model];
    const uint32_t size=(uint32_t)exp2_q12(-far_amount(w,SIZE,9216)),width=(uint32_t)exp2_q12(-far_amount(w,FOCUS,14336));
    for(unsigned i=0;i<BG_VOICE_BODY;++i)if(v->body[i].hz){
        /* Tongue height lowers F1 while advancing the tongue raises F2.
         * The two upper resonances follow the tube much less. */
        uint32_t scale=size;
        if(w->model==BG_TUBA&&w->panel_on&&w->panel.alive){
            const int32_t tongue=w->mod[SIZE],lips=w->mod[FOCUS];
            scale=(uint32_t)(4096+(i==0?-tongue/16:i==1?tongue/14-lips/40:i==2?lips/24:-lips/48));
        }
        const uint32_t hz=(uint32_t)lim((int32_t)(((uint64_t)v->body[i].hz*1000u*scale)>>12),20000,14000000);
        const uint32_t bw=v->body[i].bandwidth*1000u*materials[made_of[w->model][1]].body/256u;
        const uint64_t wide=((((uint64_t)bw*scale)>>12)*width)>>12;
        bg_resonator_band(&w->body[i],w->rate,hz,wide<4000u?4000u:wide>12000000u?12000000u:(uint32_t)wide);
    }
}
/* Nothing of the previous model's force, network or level carries over. */
static BG_COMPACT void fresh(bg_wind *w){
    w->tremolo=0;w->flex[0]=w->flex[1]=0;w->woken=0;w->touch=5200;bg_wipe(&w->own_way,sizeof w->own_way);
    if(w->model==BG_MANDOLIN)bg_resonator_band(&w->own_way.bridge,w->rate,1100000,600000);
    w->pull=w->exchange=0;w->gust=1;w->throat=0;w->strike=w->stroke=0;
    bg_wipe(&w->section,sizeof w->section);
    bg_wipe(&w->motion,sizeof w->motion);
    w->link_phase=w->link_step=0;w->link_depth=0;
    w->contact=w->residue=0;
    w->hum_phase=0;for(unsigned i=0;i<8u;++i)w->correction[i]=0;
    sources_clear(w);bg_critter_clear(&w->critter);w->sway=4096;
    w->split=w->split_goal=w->hit=w->effort=0;w->partial=w->partial_goal=w->step_up=w->cycle=0;
    w->howl_step=0;w->howl_level=0;bg_resonator_clear(&w->howl);bg_warp_clear(&w->warp);
    w->gain_note=w->gain_goal=0;bg_organism_grow(&w->life,w->model);w->sum_level=w->sum_edge=w->last_out=w->overtone=0;for(unsigned i=0;i<3u;++i)w->band[i]=w->under[i/2u]=0;w->todo=0;w->beat=0;
    for(unsigned i=0;i<BG_MODS;++i)w->strain[i]=0;
    if(w->panel_on)strain(w,1);
}
static void voice_select(bg_wind *w){
    w->flutter_phase=0;w->panel_count=0;
    fresh(w);
    arrive(w);
    w->onset=0;w->loss=loop_loss(w->model);
    for(unsigned c=0;c<2;++c)for(unsigned i=0;i<2;++i)w->stiff_x[c][i]=w->stiff_y[c][i]=0;
    for(unsigned n=0;n<BG_STRING_NOTES;++n)for(unsigned i=0;i<BG_VOICE_MODES;++i)bg_resonator_clear(&w->modes[n][i]);
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)w->tail[n].courses=w->tail[n].used=w->tail[n].ready=0;
    w->declick=0;w->bank=0;
    for(unsigned c=0;c<2;++c)for(unsigned i=0;i<4u;++i)w->late[c][i]=0;
    for(unsigned i=0;i<BG_VOICE_BODY;++i)bg_resonator_clear(&w->body[i]);
    body_tune(w);
}
static int32_t voice_body(bg_wind *w,const voice_profile *v,int32_t x){
    int32_t y=part(x,v->direct);
    bg_resonator *const first=&w->body[0];const int32_t change=x-first->x2;
    first->x2=first->x1;first->x1=x;                    /* they all hear the same */
#pragma GCC unroll 4
    for(unsigned i=0;i<BG_VOICE_BODY;++i)
        if(v->body[i].hz)y+=part(bg_sat(bg_resonator_band_step(&w->body[i],change)),v->body[i].gain);
    /* A note can land on a formant: bend smoothly toward full scale. */
    const int32_t m=bg_hi(y*4096,v->level*256);
    const int32_t over=(m<0?-m:m)-24000;
    if(over<=0)return m;
    const int32_t bent=24000+bent_into(over,8000);
    return m<0?-bent:bent;
}
static int32_t roughness(const bg_wind *w,const bg_wind_preset *p){
    const int32_t base=p->noise+wave_material(w->model)->grain;
    return base+amount(w,NOISE,w->mod[NOISE]>0?30000:base);
}
static int32_t chiff_of(const bg_wind *w,const voice_profile *v){
    return lim(v->chiff+amount(w,CHIFF,w->mod[CHIFF]>0?28000:v->chiff),0,32767);
}
static int32_t comb_of(const bg_wind *w,const voice_profile *v){return lim(v->comb+amount(w,COMB,30000),-30000,30000);}
/* Flutter tongue near 23 Hz above centre, slow swell near 5 Hz below. Loudness
 * only: no knob but FREQ moves the pitch. */
static int32_t flutter(const bg_wind *w,int32_t breath){
    const int32_t d=w->mod[FLUTTER];
    if(!d)return breath;
    const int32_t depth=d<0?-d*2/3:d,dip=(bg_sine_q15(w->flutter_phase)+32767)/2;
    if(w->model==BG_TUBA&&w->panel.alive&&depth>14000){
        /* Tongue closure occupies only the crest of the breath cycle. */
        const int32_t shut=mul(lim((depth-14000)*3,0,32767),lim((dip-23500)*4,0,32767));
        breath-=mul(breath,shut);
    }
    return breath-mul(mul(breath,depth),dip*7/8);
}
/* Singing into the horn: a second voice a fifth (above noon) or an octave below
 * the note opens and closes the lips. The played pitch stays. */
static int32_t hum(bg_wind *w,int32_t breath){
    const int32_t d=w->mod[ALLOY];
    if(!d)return breath;
    w->hum_phase+=d>0?w->step/3u*2u:w->step/2u;
    return breath-mul(mul(breath,d<0?-d:d),(bg_sine_q15(w->hum_phase)+32767)/2*7/8);
}
/* A hard attack is quick, a soft one takes its time. */
static int32_t attack_shift(const bg_wind *w,const bg_wind_preset *p){
    return lim(p->attack_shift+amount(w,ATTACK,6)-(w->panel_on?(w->effort+(w->effort<0?-8000:8000))/16384:0),4,14);
}
/* The articulation noise belongs to the force of the attack. */
static int32_t onset_of(const bg_wind *w){
    return w->panel_on&&w->pressure<BG_NATURAL?w->pressure*32767/BG_NATURAL*256:32767*256;
}
static int32_t moved(const bg_wind *w,int32_t point);
static int32_t open_gain(const bg_wind *w,int32_t gain);
/* Parameters move at most 1500 times a second, so their consequences are worked
 * out then and not at every sample. */
static void settle(bg_wind *w){
    if(is_solid(w))return;
    const bg_wind_preset *p=&presets[w->model];const voice_profile *v=&voices[w->model];
    w->now.rough=roughness(w,p);w->now.chiff=chiff_of(w,v);w->now.comb=comb_of(w,v);w->now.point=moved(w,v->comb_pos);
    w->now.pd=lim(v->pd+amount(w,PD,30000),0,32767);w->now.attack=attack_shift(w,p);
    /* Blare, rasp and grit open it, their other end closes it. */
    const int32_t index=seconds[w->model].index*327;
    w->now.index=lim(index+mul(w->mod[w->model<BG_WIND_MODELS?PD:BUZZ],index/2+3000),0,32767);
    for(unsigned i=0;i<2u;++i)w->now.gain[i]=open_gain(w,p->reflection-(i?1600:0));
    const int32_t buzz=w->model<BG_WIND_MODELS?0:strings[w->model-BG_WIND_MODELS].buzz;
    w->now.buzz=lim(buzz+(w->mod[BUZZ]<0?amount(w,BUZZ,buzz):0),0,32767);
}
/* Decaying articulation envelope, Q15. */
static int32_t voice_onset(bg_wind *w,const voice_profile *v){
    if(w->onset&&w->odd)w->onset-=(w->onset>>v->decay)+1;
    return w->onset/256;
}
/* Like brass and rosin: the harder it is played, the deeper it bends. */
static uint32_t bent_phase(bg_wind *w,int32_t heard,int32_t onset,int32_t breath){
    const second *p=&seconds[w->model];
    uint32_t inc=(uint32_t)(((uint64_t)w->step*p->ratio)>>12);
    if(w->model==BG_CONTRABASS&&w->panel.alive&&!w->thrift)inc/=2;
    w->second+=inc+(w->model==BG_TUBA?0u:(uint32_t)w->pull);
    const int32_t listen=(heard*p->bore+w->second_out*p->self+(presets[w->model].closed&&w->first_out<0?-w->first_out:w->first_out)*p->cross)/100+w->bus[4]; /* MOUTH */
    w->second_out=bg_sine_q15(w->second+((uint32_t)listen<<16));
    const int32_t index=mul(lim(w->now.index+onset*p->onset/100,0,32767),lim(breath*11/8,0,32767));
    return w->phase+((uint32_t)mul(w->second_out,index)<<16);
}
/* How fast the synced oscillator runs now, Q12: never slower than the note, and
 * at most a fifth of the sample rate. */
static int32_t sync_ratio(bg_wind *w,int32_t depth){
    const synced *p=&syncs[w->model];
    w->sync+=(w->sync_goal-w->sync)>>6;
    const int32_t x=(int32_t)(((int64_t)(p->rest+mul(lim(depth,0,32767),p->reach))*w->sync)>>20),most=(int32_t)(UINT32_C(858993459)/((w->step>>12)+1u));
    return lim(x,4096,most>4096?most:4096);
}
/* A sine that starts again with every period of the note. The jump that makes is
 * rounded off with its own size. bend: phase from the second oscillator. */
static int32_t sync_sine(const bg_wind *w,uint32_t bend,int32_t ratio){
    const uint32_t at=(uint32_t)(((uint64_t)w->phase*(uint32_t)ratio)>>12);
    int32_t s=bg_sine_q15(at+bend);
    if(w->phase<w->step||0u-w->phase<w->step){
        const int32_t jump=bg_sine_q15(bend)-bg_sine_q15(((uint32_t)ratio<<20)+bend);
        s+=mul(bg_blep(w->phase,w->step),jump/2);
    }
    return s;
}
/* The same for the slip and stick of a bow: a ramp, as bow_tick makes it. */
static int32_t sync_ramp(const bg_wind *w,uint32_t bend,int32_t ratio){
    const uint32_t phase=(uint32_t)(((uint64_t)w->phase*(uint32_t)ratio)>>12)+bend;
    const int32_t s=(int32_t)(phase>>16)-32768;
    if(w->phase<w->step||0u-w->phase<w->step){
        const int32_t jump=(int32_t)(bend>>16)-(int32_t)((((uint32_t)ratio<<20)-1u+bend)>>16);
        return s+mul(bg_blep(w->phase,w->step),jump/2);
    }
    return s-bg_blep(phase,(uint32_t)(((uint64_t)w->step*(uint32_t)ratio)>>12));
}
/* Two-segment phase distortion of the sine. A smaller knee moves energy into
 * even and odd harmonics; it never gets shorter than three samples. */
static int32_t pd_sine(uint32_t phase,uint32_t step,int32_t depth){
    const uint32_t x=phase>>16;
    uint32_t knee=(uint32_t)(32768-lim(depth,0,31000));
    const uint32_t least=3u*(step>>16)+1u;
    if(knee<least)knee=least<32768u?least:32768u;
    const uint32_t bent=x<knee?x*32768u/knee:32768u+(x-knee)*32768u/(65536u-knee);
    return bg_sine_q15(bent<<16);
}
/* Bending both half cycles alike keeps the wave half-wave symmetric: only odd
 * harmonics, as a pipe closed at one end supports. */
static int32_t pd_odd(uint32_t phase,uint32_t step,int32_t depth){
    const uint32_t x=(phase>>16)&32767u;
    uint32_t knee=(uint32_t)(16384-lim(depth,0,31000)/2);
    const uint32_t least=3u*(step>>16)+1u;
    if(knee<least)knee=least<16384u?least:16384u;
    const uint32_t bent=x<knee?x*16384u/knee:16384u+(x-knee)*16384u/(32768u-knee);
    return bg_sine_q15((bent<<16)|(phase&UINT32_C(0x80000000)));
}
static unsigned principals(const bg_wind_preset *p){return 1u+p->secondary;}
static uint16_t ratio_for(const bg_wind_preset *p,const vector_profile *v,unsigned i){
    if(!i)return 4096;
    if(p->secondary&&i==1)return p->ratio_q12;
    return v->ratio[i-principals(p)];
}
static int16_t angle_for(const bg_wind_preset *p,const vector_profile *v,unsigned port){
    return p->secondary&&port==1?(int16_t)(p->coupling*2/3):v->angle[port-principals(p)];
}
static uint64_t whole_trip(uint32_t rate,uint32_t pitch,int closed){return ((uint64_t)rate*1000u<<16)/(pitch*(closed?2u:1u));}
static uint64_t round_trip(uint64_t whole,uint16_t ratio){return (whole*ratio+2048u)>>12;}
static uint32_t delay_for(uint64_t period,uint16_t capacity,int16_t loss){
    const uint32_t correction=(uint32_t)loss*4u; /* the loss filter reaches two samples back */
    if(period>correction)period-=correction;
    if(period<(2u<<16))period=2u<<16;
    if(period>((uint32_t)(capacity-2u)<<16))period=(uint32_t)(capacity-2u)<<16;
    return (uint32_t)period;
}
static int layout(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];const vector_profile *v=&vectors[w->model];
    const unsigned primary=principals(p),count=primary+2u+(v->ratio[2]!=0);
    uint32_t sum=0;for(unsigned i=0;i<count;++i)sum+=ratio_for(p,v,i);
    /* Reserve guards, then distribute the same pool of samples by maximum
     * round-trip ratio. Never allocate a second resonator arena. */
    uint32_t base=(BG_VECTOR_POOL_DEFAULT-5u*count)*4096u/sum;
    if(base>BG_WIND_CAPACITY-3u)base=BG_WIND_CAPACITY-3u;
    bg_vector_port_config cfg[BG_VECTOR_PORTS];
    bg_vector_edge_config edge[BG_VECTOR_EDGES];
    const uint64_t whole=whole_trip(w->rate,p->pitch_millihz,p->closed);
    for(unsigned i=0;i<count;++i){
        const uint16_t r=ratio_for(p,v,i);
        const uint16_t cap=(uint16_t)((base*r+4095u)/4096u+4u);
        const uint64_t period=round_trip(whole,r);
        if(period>((uint32_t)(cap-2u)<<16))return 0;
        cfg[i]=(bg_vector_port_config){cap,delay_for(period,cap,w->loss),
            (uint16_t)(i<primary?(uint16_t)p->reflection:v->gain-600u*(i-primary)),(uint16_t)w->loss};
        if(i)edge[i-1]=(bg_vector_edge_config){0,(uint8_t)i,angle_for(p,v,i)};
    }
    w->side_gain=v->radiation/(count-primary);
    if(!bg_vector_init(&w->mesh,w->arena,BG_VECTOR_POOL_DEFAULT,cfg,count)||
       !bg_vector_set_edges(&w->mesh,edge,count-1u))return 0;
    for(unsigned i=0;i<primary;++i)
        if(p->closed)w->mesh.port[i].decay=(int16_t)-w->mesh.port[i].decay;
    if(w->model>=BG_WIND_MODELS)
        w->mesh.port[0].contact=(uint16_t)strings[w->model-BG_WIND_MODELS].buzz/12u;
    return 1;
}
/* Control-rate tuning computation. The oscillator, both delays and string
 * pickup are calculated from the same pitch, never from unrelated glides. */
/* Bow, pluck or tone-hole point, up to two octaves of travel each way. */
static int32_t moved(const bg_wind *w,int32_t point){
    return w->mod[POINT]?lim((point*(exp2_q12(far_amount(w,POINT,12288))>>2))>>10,500,16384):point;
}
static BG_COMPACT int tuning(const bg_wind *w,uint32_t pitch,bg_wind_tuning *t){
    if(w->model>=BG_MODEL_COUNT||w->rate<64000u||w->rate>96000u||pitch<30000u||pitch>4000000u)return 0;
    const bg_wind_preset *p=&presets[w->model];
    const vector_profile *v=&vectors[w->model];
    const uint64_t whole=whole_trip(w->rate,pitch,p->closed);
    for(unsigned i=0;i<w->mesh.count;++i){
        uint64_t period=round_trip(whole,ratio_for(p,v,i));
        if(period>((uint32_t)(w->mesh.port[i].capacity-2u)<<16))return 0;
        /* The side resonators change size, an octave and a half either way. */
        if(i>=principals(p)&&w->mod[W_GEOM])period=(period*(uint32_t)exp2_q12(far_amount(w,W_GEOM,6144)))>>12;
        /* Only the second course moves, up to about half a semitone. */
        if(p->secondary&&i==1u)period-=(uint64_t)((int64_t)(period>>12)*amount(w,DETUNE,240));
        if(i<2u)t->stiff[i]=0;
        const uint32_t base=wave_material(w->model)->stiffness;
        const uint32_t share=base?(uint32_t)lim((int32_t)base+amount(w,STIFF,w->mod[STIFF]>0?1000:(int32_t)base),1,1100):0;
        if(share&&i<principals(p)){
            /* Two all-pass sections of d0 samples each. Their phase delay at
             * the fundamental is 1 - 0.82 share^2 of that; keep the note in tune. */
            uint64_t d0=(period*share)>>13;
            if(d0<65536u)d0=65536u;
            const uint32_t exact=16777216u-(uint32_t)((3368u*(uint64_t)share*share)>>12);
            t->stiff[i]=(int16_t)(-(int64_t)(d0-65536u)*32768/(int64_t)(d0+65536u));
            period-=2u*((d0*exact)>>24);
        }
        t->delay[i]=delay_for(period,w->mesh.port[i].capacity,w->loss);
    }
    t->step=(uint32_t)((((uint64_t)pitch<<32)+(uint64_t)w->rate*500u)/((uint64_t)w->rate*1000u));
    t->tap=1u<<16;
    t->gain[0]=t->gain[1]=t->ring[0]=t->ring[1]=0;
    if(w->model>=BG_WIND_MODELS){
        t->tap=(uint32_t)(((uint64_t)t->delay[0]*(uint32_t)moved(w,voices[w->model].comb_pos))>>15);
        if(t->tap<(1u<<16))t->tap=1u<<16;
        const int32_t loss=(int32_t)(((uint64_t)(32768-p->reflection)*p->pitch_millihz)/pitch);
        t->gain[0]=(int16_t)lim(32768-loss,23000,32740);
        t->gain[1]=(int16_t)lim(32768-(int32_t)(((uint64_t)loss*p->ratio_q12)>>12),22000,32740);
        const material *m=wave_material(w->model);
        if(m->t60_ms){
            /* The scattering network is contractive, so coupled courses need no
             * extra margin here. */
            /* A bowed note keeps a finger on the string: a third of the open ring. */
            const int32_t ring=ring_loss(w,m,pitch)*(p->exciter==BOW?3:1);
            t->ring[0]=(int16_t)lim(32768-ring,20000,32750);
            t->ring[1]=(int16_t)lim(32768-(int32_t)(((int64_t)ring*p->ratio_q12)>>12),20000,32750);
        }
        if(p->exciter==PLUCK){t->gain[0]=t->ring[0];t->gain[1]=t->ring[1];}
    }
    return 1;
}
/* Equal loudness for all models over seven octaves, C1 to C7: gain in eighths of
 * a decibel, from tools/level_models.py (ITU-R BS.1770 weighting, loudest 200
 * ms, all knobs at noon). The one ceiling comes after this. */
static const int8_t loudness[BG_ALL_MODELS][7]={
    {  50,  20,  -4, -22, -30,   3,   0},
    {  73,  42,  11, -18, -24, -21,  -2},
    {  67,  42,  34,  35,  34,  48,  51},
    {  56,  56,  47,  27,  10,  73,  46},
    { 120,  81,  59,  49,  34,  25,  20},
    { 120,  84,  61,  52,  40,  18, -11},
    { 113,  76,  51,  30,  14,  18,   3},
    { 105,  78,  50,  48,  47,  43,  53},
    {  57,  38,  38,  40,  -4, -34,  51},
    { 120, 120, 102,  59,   3,  13,  63},
    { 120, 120, 103, 113, 120, 120, 120},
    { 120, 120, 120,  97,  53,  55,   4},
    { 120, 116,  86,  25,  -6,  15,   8},
    { 116,  78,  66,  38,  34,  44,  65},
    { 120,  99,  79, 103,  73,  94, 120},
    { 100, 100, 100,  90,  98,  94, 100},
    { 120, 120, 110,  58,  45,  12,  43},
    { 114, 114, 107, 119, 120, 120, 120},
    { 103,  82,  74,  82, 103, 117, 106},
    { 120, 120, 102, 107, 117, 120, 120},
    { 108,  85, 112, 107, 107, 107, 107},
    { 100,  82,  96, 109, 109, 109, 109},
    {  58,  71,  79, 120, 120, 120, 120},
    {  53,  58,  82,  82,  82,  82,  82},
    {  63,  40,  40,  40,  40,  40,  40},
    { 103,  84,  84,  84,  84,  84,  84},
    {  61,  63,  63,  63,  63,  63,  63},
    {  33,  45,  45,  45,  45,  45,  45},
    { 111, 111, 111, 120, 120, 120, 120},
    {  36,  36,  74,  74,  74,  74,  74},
};
static void level_for(bg_wind *w,uint32_t pitch){
    uint32_t octave=0,low=32703u;
    while(octave<6u&&pitch>=low*2u){low*=2u;++octave;}
    if(pitch<low)pitch=low;
    const int32_t f=octave==6u?0:(int32_t)(((uint64_t)(pitch-low)<<12)/low),a=loudness[w->model][octave],b=loudness[w->model][octave<6u?octave+1u:6u];
    /* 1/8 dB is 0.02076 octaves of gain; 85 in Q12. */
    const int32_t before=w->gain_note;
    w->gain_note=exp2_q12((a*4096+(b-a)*f)/4096*85);
    w->gain_goal=before&&w->gain_goal&&before!=w->gain_goal?(int32_t)((int64_t)w->gain_goal*w->gain_note/before):w->gain_note;
}
static void apply_tuning(bg_wind *w,const bg_wind_tuning *t){
    w->step=t->step;
    level_for(w,(uint32_t)(((uint64_t)t->step*w->rate*1000u+(UINT64_C(1)<<31))>>32));
    for(unsigned i=0;i<w->mesh.count;++i)w->mesh.port[i].delay=w->mesh.port[i].target=t->delay[i];
    w->mesh.shift_left=0;
    w->string_tap_delay_q16=t->tap;
    for(unsigned i=0;i<2u;++i){
        w->string_gain[i]=t->gain[i];w->ring_gain[i]=t->ring[i];w->stiff[i]=t->stiff[i];
    }
    if(presets[w->model].exciter==MALLET)bowl_tune(w,(uint32_t)(((uint64_t)t->step*w->rate*1000u+(UINT64_C(1)<<31))>>32));
}
static uint32_t phase_step(const bg_wind *w,uint32_t pitch){
    return (uint32_t)((((uint64_t)pitch<<32)+(uint64_t)w->rate*500u)/((uint64_t)w->rate*1000u));
}
static int solid_pitch(bg_wind *w,uint32_t pitch){
    if(pitch<16000u||pitch>4200000u)return 0;
    w->pitch_millihz=bg_solid_tune(&w->solid,pitch,w->mod);
    w->step=phase_step(w,w->pitch_millihz);w->glide.total=0;level_for(w,w->pitch_millihz);
    return 1;
}
int bg_wind_pitch(bg_wind *w,uint32_t pitch){
    if(is_solid(w))return solid_pitch(w,pitch);
    bg_wind_tuning t;
    if(!tuning(w,pitch,&t))return 0;
    w->glide.total=0;w->glide.left=0;
    w->pitch_millihz=pitch;apply_tuning(w,&t);
    return 1;
}
int bg_wind_glide(bg_wind *w,uint32_t pitch,uint32_t duration_ms){
    bg_wind_tuning t;
    if(!duration_ms||is_solid(w))return bg_wind_pitch(w,pitch); /* a grid retunes at once */
    if(duration_ms>2000u||!tuning(w,pitch,&t))return 0;
    /* Retarget from the actual running phase increment, including mid-block,
     * so a new CV value never jumps back to an old endpoint. */
    bg_wind_glide_state *g=&w->glide;
    g->start=(uint32_t)(((uint64_t)w->step*w->rate*1000u+(UINT64_C(1)<<31))>>32);
    g->target=pitch;
    g->total=(w->rate*duration_ms+999u)/1000u;
    g->elapsed=0;g->left=0;
    return 1;
}
static void glide_tick(bg_wind *w){
    bg_wind_glide_state *g=&w->glide;
    if(!g->left){
        uint32_t n=g->total-g->elapsed;
        if(n>64u)n=64u;
        uint32_t e=g->elapsed+n;
        g->block_pitch=(uint32_t)((int64_t)g->start+
            ((int64_t)g->target-g->start)*e/g->total);
        if(!tuning(w,g->block_pitch,&g->next)){g->total=0;return;}
        const bg_wind_tuning *t=&g->next;
        g->delta[0]=((int32_t)t->step-(int32_t)w->step)/(int32_t)n;
        for(unsigned i=0;i<w->mesh.count;++i)g->delta[1+i]=((int32_t)t->delay[i]-(int32_t)w->mesh.port[i].delay)/(int32_t)n;
        g->delta[1+BG_VECTOR_PORTS]=((int32_t)t->tap-(int32_t)w->string_tap_delay_q16)/(int32_t)n;
        g->delta[2+BG_VECTOR_PORTS]=((int32_t)t->gain[0]-w->string_gain[0])/(int32_t)n;
        g->delta[3+BG_VECTOR_PORTS]=((int32_t)t->gain[1]-w->string_gain[1])/(int32_t)n;
        g->left=(uint8_t)n;g->elapsed=e;
    }
    /* Every 64 samples the reciprocal delay is recalculated, but all paths
     * interpolate in between. Rounding error at endpoints is <64 LSBs. */
    if(--g->left==0){
        apply_tuning(w,&g->next);w->pitch_millihz=g->block_pitch;
        if(g->elapsed==g->total)g->total=0;
    }else if(!(g->left&1u)){ /* every other sample, two steps */
        w->step=(uint32_t)((int32_t)w->step+g->delta[0]*2);
        for(unsigned i=0;i<w->mesh.count;++i)w->mesh.port[i].delay=(uint32_t)((int32_t)w->mesh.port[i].delay+g->delta[1+i]*2);
        w->string_tap_delay_q16=(uint32_t)((int32_t)w->string_tap_delay_q16+g->delta[1+BG_VECTOR_PORTS]*2);
        w->string_gain[0]=(int16_t)(w->string_gain[0]+g->delta[2+BG_VECTOR_PORTS]*2);
        w->string_gain[1]=(int16_t)(w->string_gain[1]+g->delta[3+BG_VECTOR_PORTS]*2);
    }
}
static BG_COMPACT int couple(bg_wind *w,uint16_t master,int32_t spread,uint16_t frames);
/* What is asked at every sample and only changes with the model. */
static void become(bg_wind *w,unsigned m){
    w->model=(uint8_t)m;w->front=(uint8_t)in_front(m);
    w->pairs=m<BG_MODEL_COUNT&&presets[m].exciter==PLUCK&&presets[m].secondary;
}
BG_COMPACT int bg_wind_select(bg_wind *w,unsigned m){
    if(m>=BG_ALL_MODELS||w->rate<64000u||w->rate>96000u)return 0;
    if(m>=BG_MODEL_COUNT){
        become(w,m);w->panel_count=0;w->string_gate=0;w->pluck_pending=1;w->phase=0;w->second=w->bent=0;w->second_out=w->first_out=0;w->sync=w->sync_goal=1<<20;
        fresh(w);arrive(w);
        for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)w->tail[n].courses=w->tail[n].used=w->tail[n].ready=0;
        bg_allpass_clear(&w->spatial);
        bg_solid_select(&w->solid,m-BG_MODEL_COUNT,w->rate,w->mod);
        (void)solid_pitch(w,bg_wind_info(m)->pitch_millihz);w->gain=w->gain_goal;
        return 1;
    }
    become(w,m);w->color_q8=(int32_t)w->color*256;w->phase=0;w->second=w->bent=0;w->second_out=w->first_out=0;w->sync=w->sync_goal=1<<20;w->breath_q8=0;w->exc_x=0;w->exc_y=0;w->dc_x=0;w->dc_y=0;w->previous_out=0;w->jet=0;
    w->body_low=0;w->body_mid=0;w->bridge_previous=0;for(unsigned c=0;c<2;++c){w->pluck_total[c]=0;w->pluck_remaining[c]=0;w->pluck_position[c]=0;}w->pluck_level=0;w->string_gate=0;w->pluck_pending=1;
    w->rng=UINT32_C(0xb61d2349)^(m*UINT32_C(0x9e3779b9));
    bg_allpass_clear(&w->spatial);
    voice_select(w);
    if(!layout(w)||!bg_wind_pitch(w,presets[m].pitch_millihz))return 0;
    w->gain=w->gain_goal;
    return (!w->mod[SPREAD]&&!w->mod[W_GEOM])||couple(w,32768u,spread_of(w),0);
}
int bg_wind_init(bg_wind *w,uint32_t rate){
    bg_panel_center(&w->panel);w->panel_on=0;
    w->thrift=0;w->rate=rate;w->pressure=BG_NATURAL;w->color=16384;w->gate=1;
    if(rate<64000u||rate>96000u||!bg_allpass_init(&w->spatial,rate,BG_DEFAULT_PHASE_CORNER_MILLIHZ))return 0;
    return bg_wind_select(w,BG_TRUMPET);
}
static int32_t tone(const bg_wind *w);
static void slow_sources(bg_wind *w);
/* Hand the ringing string to a Karplus-Strong loop, then start clean. */
static void release_string(bg_wind *w){
    const unsigned primary=principals(&presets[w->model]);
    unsigned slot=0;
    for(unsigned n=0;n<(w->thrift?2u:BG_STRING_NOTES-1u);++n){
        if(!w->tail[n].courses){slot=n;break;}
        if(w->tail[n].peak<w->tail[slot].peak)slot=n;
    }
    bg_string_tail *t=&w->tail[slot];
    unsigned c=0;
    for(;c<primary&&bg_tail_capture(t,&w->mesh,c);++c){
        bg_tail_course *d=&t->course[c];
        /* Crossing to another string leaves this one open to ring. */
        d->gain=presets[w->model].exciter==BOW?(int16_t)(32768-(32768-w->ring_gain[c])/3):w->ring_gain[c];
        /* The same all-pass delay in half as many samples. */
        d->stiff=(int16_t)((32768+3*(int32_t)w->stiff[c])*INT64_C(32768)/(3*32768+w->stiff[c]));d->dispersive=wave_material(w->model)->stiffness!=0;
        /* The driven string retunes for tone at every read. */
        d->delay+=(uint32_t)(2*(w->loss-d->damping));
        for(unsigned i=0;i<2u;++i){d->x[i]=w->stiff_x[c][i];d->y[i]=w->stiff_y[c][i];}
    }
    t->scale=4096;t->courses=(uint8_t)c;t->pickup=w->string_tap_delay_q16/2u;t->peak=32767*256;
    for(unsigned i=0;i<primary;++i){
        bg_vector_port *p=&w->mesh.port[i];
        bg_silence(w->arena+p->offset,w->arena+p->offset+p->capacity);
        p->previous=p->older=p->carry=0;
        w->stiff_x[i][0]=w->stiff_x[i][1]=w->stiff_y[i][0]=w->stiff_y[i][1]=0;
    }
    w->declick=INT32_MAX; /* measured at the next sample */
}
/* A stroke takes the knobs and its own force as they are now, not smoothed. */
static void snap(bg_wind *w){
    strain(w,1);
    arrive(w);
    w->color_q8=tone(w)*256;
}
int bg_wind_note(bg_wind *w,uint32_t pitch){
    if(is_solid(w)){if(w->panel_on){snap(w);w->panel_count=63;} /* the next block tunes */if(!solid_pitch(w,pitch))return 0;w->pluck_pending=1;return 1;}
    if(!bg_wind_fits(w,pitch))return 0;
    if(presets[w->model].exciter==MALLET){
        w->bank=(uint8_t)((w->bank+1u)%BG_STRING_NOTES); /* oldest bowl */
        for(unsigned i=0;i<BG_VOICE_MODES;++i)bg_resonator_clear(&w->modes[w->bank][i]);
        w->declick=INT32_MAX;
    }else if(w->model>=BG_WIND_MODELS)release_string(w);
    if(w->panel_on&&bg_wind_struck(w->model)){
        snap(w); /* the new pitch below applies most of it; the body follows a tick later */
        w->todo=(1u<<SIZE)|(1u<<FOCUS)|(1u<<SPREAD)|(1u<<W_GEOM);w->beat=0;w->panel_count=31;
    }
    if(!bg_wind_pitch(w,pitch))return 0;
    /* The level correction belongs to a pitch: older notes keep their own. */
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)
        w->tail[n].scale=lim((int32_t)((int64_t)w->tail[n].scale*w->gain/(w->gain_goal?w->gain_goal:1)),0,65536);
    /* Fill the interpolation with the new set of ringing notes, so that declick
     * sees the whole step at once. */
    if(w->model>=BG_WIND_MODELS)for(unsigned i=0;i<4u;++i)slow_sources(w);
    bg_wind_retrigger(w);
    return 1;
}
int bg_wind_fits(const bg_wind *w,uint32_t pitch){
    if(is_solid(w))return pitch>=16000u&&pitch<=4200000u; /* octaves fold inside */
    /* The same limits as tuning(), without its arithmetic. */
    if(w->model>=BG_MODEL_COUNT||pitch<30000u||pitch>4000000u)return 0;
    const bg_wind_preset *p=&presets[w->model];
    const uint64_t whole=whole_trip(w->rate,pitch,p->closed);
    for(unsigned i=0;i<w->mesh.count;++i)
        if(round_trip(whole,ratio_for(p,&vectors[w->model],i))>((uint32_t)(w->mesh.port[i].capacity-2u)<<16))return 0;
    return 1;
}
int bg_wind_struck(unsigned m){return m>=BG_MODEL_COUNT?m<BG_ALL_MODELS:(presets[m].exciter==PLUCK||presets[m].exciter==MALLET);}
unsigned bg_wind_notes(const bg_wind *w){
    unsigned n=1;
    if(w->model<BG_WIND_MODELS||is_solid(w))return n;
    for(unsigned i=0;i<BG_STRING_NOTES-1u;++i)n+=w->tail[i].courses!=0;
    if(presets[w->model].exciter==MALLET)for(unsigned i=0;i<BG_STRING_NOTES;++i)
        n+=i!=w->bank&&(w->modes[i][0].y1||w->modes[i][0].y2);
    return n;
}
void bg_wind_retrigger(bg_wind *w){
    w->pluck_pending=1;
    if(is_solid(w))return;
    if(w->model<BG_WIND_MODELS || presets[w->model].exciter==BOW)w->breath_q8=0;
}
void bg_wind_controls(bg_wind *w,int16_t pressure,int16_t color,int gate){
    w->pressure=(int16_t)lim(pressure,0,32767);w->color=(int16_t)lim(color,0,32767);w->gate=(uint8_t)!!gate;
}
static BG_COMPACT int couple(bg_wind *w,uint16_t master,int32_t spread,uint16_t frames){
    const bg_wind_preset *p=&presets[w->model];const vector_profile *v=&vectors[w->model];
    bg_vector_feedback_config feedback[BG_VECTOR_PORTS];
    int16_t angle[BG_VECTOR_EDGES]={0};
    for(unsigned i=0;i<w->mesh.count;++i){
        feedback[i]=(bg_vector_feedback_config){w->mesh.port[i].decay,w->mesh.port[i].damping};
        /* Side resonators ring for much longer when they are pulled apart. */
        if(i>=principals(p)){
            const int32_t g=w->mod[W_GEOM],plain=(int32_t)v->gain-600*(int32_t)(i-principals(p));
            feedback[i].return_q15=(int16_t)(plain+mul(32600-plain,g<0?-g:g));
        }
        if(i)angle[i-1]=(int16_t)lim((int32_t)angle_for(p,v,i)*spread/16384,-32767,32767);
    }
    return bg_vector_feedback(&w->mesh,master,feedback,frames)&&bg_vector_morph_angles(&w->mesh,angle,frames);
}
int bg_wind_feedback(bg_wind *w,uint16_t master,uint16_t spread,uint16_t frames){
    return w->model<BG_MODEL_COUNT&&master<=32768u&&spread<=32767u?couple(w,master,spread,frames):0;
}
/* Both model families share the same return vector and fractional reads.
 * Timbre controls convex damping; reciprocal tuning compensates the
 * associated first-order fractional delay. */
static int32_t open_gain(const bg_wind *w,int32_t gain){
    if(!w->mod[RING])return gain;
    return lim(32768-(((32768-gain)*exp2_q12(-far_amount(w,RING,6144)))>>12),18000,32300);
}
/* bg_allpass_tick in 32 bits, its two states at Q14: the second output. */
static int16_t aside(bg_allpass *ap,int32_t in){
    const int32_t x=in*16384,y=bg_hi_add(ap->x1_q16,(x-ap->y1_q16)*2,ap->coefficient_q30*2);
    ap->x1_q16=x;ap->y1_q16=y;
    return (int16_t)bg_sat((y+8192)>>14);
}
/* Every other sample: what the knobs, the gate and the envelope make of the loop. */
static void wave_set(bg_wind *w,const bg_wind_preset *p,int32_t loss){
    int32_t *const correction=w->correction;
    const unsigned primary=principals(p);
    for(unsigned i=0;i<w->mesh.count;++i){
        w->mesh.port[i].damping=(uint16_t)loss;
        correction[i]=4*(w->loss-loss);
        if(i<primary){
            /* A lifted bow no longer damps the string: it rings by itself. */
            int32_t gain=w->model<BG_WIND_MODELS?w->now.gain[i]:
                p->exciter==BOW&&!w->gate?w->ring_gain[i]:w->string_gain[i];
            w->mesh.port[i].decay=(int16_t)(p->closed?-gain:gain);
        }
    }
    if(w->hit&&w->envelope>2560&&presets[w->model].exciter==PLUCK){
        /* A string pulled too far starts sharp and falls into its note. */
        const int32_t bend=mul(mul(beyond[w->model][1],w->hit),w->envelope/256);
        for(unsigned i=0;i<primary;++i)correction[i]-=(int32_t)(w->mesh.port[i].delay>>12)*bend;
    }
}
static void wave_read(bg_wind *w,const bg_wind_preset *p,int16_t *taps){
    const unsigned primary=principals(p);
    bg_vector_read(&w->mesh,w->correction,taps);
    if(wave_material(w->model)->stiffness)
        for(unsigned i=0;i<primary;++i)taps[i]=(int16_t)bg_string_disperse(w->stiff_x[i],w->stiff_y[i],w->stiff[i],taps[i]);
}
static int32_t radiation_vector(const bg_wind *w,const bg_wind_preset *p,const int16_t *taps){
    const int16_t *const last=taps+w->mesh.count-1u;const int three=w->mesh.count-principals(p)==3u; /* two or three of them, see layout() */
    return ((last[0]+last[-1]+(three?last[-2]:0))*w->side_gain)>>15;
}
static int32_t noise(bg_wind *w){
    uint32_t x=w->rng;x^=x<<13;x^=x>>17;x^=x<<5;w->rng=x;
    return (int32_t)(x>>16)-32768;
}
/* Noise at audio rate: as loud within hearing as when it filled half the band. */
static int32_t hiss(bg_wind *w,int32_t level){return mul(noise(w),level)*181/128;}
/* Three feedback points per model (dsp/knots.h), closed while no two knobs are
 * off noon. A pair of knobs opens each one, by their product: together it comes
 * back as it is, apart it comes back inverted. The two other knobs bend its
 * filters: the first turns the angle, the second lets the sound itself turn it.
 * from and to: PRIME the string or bore, SIDE and FAR two side resonators, OUTER
 * what leaves the body, MOUTH the breath or bow itself (only blown and bowed).
 * On solids PRIME, SIDE and FAR are the three pickup points. */
enum { PRIME, SIDE, FAR, OUTER, MOUTH };
enum { HT, HM, HB, TM, TB, MB };
typedef struct {uint8_t pair,from,to,stretch;int8_t angle,turn,fold;} bond; /* percent */
static const bond bonds[BG_ALL_MODELS][BG_KNOTS]={
 /* trumpet */ {{HT,OUTER,MOUTH,1,30,60,80},{HM,SIDE,PRIME,5,-40,70,60},{TB,PRIME,FAR,3,20,-80,90}},
 /* trombone */ {{HB,PRIME,MOUTH,2,-30,70,90},{TM,OUTER,SIDE,7,50,-60,70},{HM,FAR,PRIME,3,10,80,60}},
 /* flugelhorn */ {{HM,OUTER,PRIME,9,40,50,50},{TB,FAR,MOUTH,1,-20,70,70},{HT,PRIME,SIDE,4,60,-70,60}},
 /* didgeridoo */ {{HB,OUTER,MOUTH,4,20,-70,80},{TM,PRIME,FAR,11,-50,60,70},{HT,SIDE,PRIME,2,30,70,90}},
 /* recorder */ {{HT,PRIME,MOUTH,1,-40,80,70},{MB,OUTER,FAR,3,30,60,90},{TM,SIDE,PRIME,2,50,-60,80}},
 /* panflute */ {{TB,OUTER,PRIME,6,50,60,60},{HM,PRIME,MOUTH,3,-20,-80,80},{HT,FAR,SIDE,1,10,70,90}},
 /* clarinet */ {{HB,PRIME,MOUTH,2,30,70,100},{HT,FAR,PRIME,7,-60,50,70},{TM,OUTER,SIDE,4,20,-70,80}},
 /* flute */ {{HM,OUTER,MOUTH,2,-30,60,70},{TB,PRIME,SIDE,5,40,-80,80},{MB,FAR,PRIME,1,60,50,90}},
 /* brass reed */ {{HT,PRIME,MOUTH,3,40,-60,90},{MB,SIDE,PRIME,8,-30,70,70},{HM,OUTER,FAR,2,10,80,100}},
 /* breath prism */ {{TM,OUTER,PRIME,12,-50,70,70},{HB,FAR,MOUTH,1,20,60,80},{HT,PRIME,SIDE,6,40,-70,90}},
 /* guitar */ {{HT,OUTER,PRIME,3,30,-70,70},{TB,SIDE,FAR,9,-40,60,90},{HM,PRIME,SIDE,1,60,70,80}},
 /* violin */ {{TB,PRIME,MOUTH,1,20,80,90},{HM,OUTER,SIDE,6,-50,60,70},{HT,FAR,PRIME,3,40,-70,80}},
 /* cello */ {{HM,PRIME,MOUTH,4,-30,60,80},{HB,SIDE,PRIME,10,50,-70,60},{TM,OUTER,FAR,2,20,80,90}},
 /* contrabass */ {{HB,OUTER,MOUTH,5,40,70,90},{HT,PRIME,FAR,13,-20,-60,70},{MB,SIDE,PRIME,3,-60,70,80}},
 /* sitar */ {{HB,PRIME,SIDE,1,-40,80,100},{TM,OUTER,PRIME,7,30,60,90},{HT,FAR,SIDE,2,60,-80,80}},
 /* mandolin */ {{HM,OUTER,PRIME,2,50,70,80},{HT,PRIME,FAR,5,-30,-70,90},{TB,SIDE,PRIME,1,20,60,70}},
 /* viola */ {{HT,OUTER,MOUTH,2,-20,70,70},{TM,FAR,PRIME,8,60,60,60},{HB,PRIME,SIDE,4,-40,-80,90}},
 /* boombass */ {{MB,OUTER,PRIME,15,30,60,100},{HT,SIDE,PRIME,4,-50,-70,80},{HB,PRIME,FAR,10,20,80,90}},
 /* singing bowl */ {{HM,OUTER,PRIME,3,40,80,60},{HT,PRIME,SIDE,7,-30,60,80},{TB,FAR,PRIME,1,60,-70,90}},
 /* gravity harp */ {{HB,OUTER,PRIME,11,-60,70,100},{HM,OUTER,FAR,4,20,-60,80},{TM,PRIME,SIDE,2,40,80,100}},
 /* kick */ {{HM,OUTER,PRIME,6,30,70,90},{TB,SIDE,FAR,2,-40,60,80},{HB,PRIME,SIDE,13,50,-70,100}},
 /* snare */ {{HB,PRIME,SIDE,1,-30,80,90},{HT,OUTER,FAR,4,40,-60,80},{TM,FAR,PRIME,8,20,70,70}},
 /* tom */ {{HT,SIDE,PRIME,3,50,60,80},{MB,OUTER,SIDE,9,-20,70,90},{HM,PRIME,FAR,5,30,-80,70}},
 /* tabla */ {{TB,PRIME,FAR,2,40,-70,100},{HM,SIDE,PRIME,5,-50,60,80},{HT,OUTER,SIDE,1,20,80,90}},
 /* crash */ {{HB,OUTER,PRIME,7,-40,60,100},{TM,PRIME,SIDE,3,30,70,80},{HT,FAR,PRIME,12,60,-60,90}},
 /* ride */ {{HM,PRIME,FAR,1,20,80,80},{TB,OUTER,PRIME,10,-60,-70,90},{MB,SIDE,FAR,4,40,60,100}},
 /* tam tam */ {{MB,OUTER,PRIME,14,30,60,90},{HT,PRIME,SIDE,6,-30,80,70},{HM,FAR,PRIME,9,50,-70,100}},
 /* steel sheet */ {{TM,SIDE,FAR,2,-50,70,100},{HB,OUTER,SIDE,8,20,60,90},{HT,PRIME,FAR,5,40,-80,80}},
 /* anvil */ {{HT,PRIME,SIDE,1,60,70,90},{HB,FAR,PRIME,3,-30,60,80},{TM,OUTER,FAR,6,20,-70,100}},
 /* coil */ {{HM,OUTER,PRIME,5,-20,80,100},{TB,PRIME,FAR,15,40,60,90},{HB,SIDE,PRIME,2,-60,-70,80}}
};
static void bonds_set(bg_wind *w){
    static const uint8_t knob[6][4]={{0,1,2,3},{0,2,3,1},{0,3,1,2},{1,2,3,0},{1,3,0,2},{2,3,0,1}}; /* the pair, and the two others */
    int32_t x[BG_KNOBS];for(unsigned i=0;i<BG_KNOBS;++i)x[i]=bg_wind_knob_value(w,i);
    /* A held breath or bow keeps it alive; what is struck may only sing along
     * for a few seconds, or no note would ever end. */
    const int struck=bg_wind_struck(w->model);
    w->stamina=struck?w->stamina-(w->stamina>>10)-1:32767;if(w->stamina<0)w->stamina=0;
    w->knots.limit=!struck?28000:mul(w->model==BG_ANVIL?5000:w->model==BG_SINGING_BOWL?20000:12000,w->stamina);
    for(unsigned i=0;i<BG_KNOTS;++i){
        const bond *b=&bonds[w->model][i];const uint8_t *k=knob[b->pair];
        const int32_t far=mul(x[k[0]],x[k[1]]),size=far<0?-far:far,fold=x[k[3]]<0?-x[k[3]]:x[k[3]];
        bg_knots_set(&w->knots,i,w->gate&&size>200&&w->thrift<2u?(far<0?-1:1)*(size*3/2-mul(size,size)/2):0,
            b->angle*260+x[k[2]]/100*b->turn,(32767/200+fold/200)*b->fold,b->stretch);
    }
}
/* Every other sample. */
static void bonds_tick(bg_wind *w,int32_t prime,int32_t side,int32_t far,int32_t outer){
    const bond *b=bonds[w->model];const int32_t place[4]={prime,side,far,outer};
    const int32_t in[BG_KNOTS]={place[b[0].from],place[b[1].from],place[b[2].from]};
    int32_t out[BG_KNOTS];
    for(unsigned i=0;i<5u;++i){w->bus_was[i]=w->bus[i];w->bus[i]=0;}
    bg_knots_tick(&w->knots,in,out);
    for(unsigned i=0;i<BG_KNOTS;++i)w->bus[b[i].to]+=out[i];
}
/* The value between two steps is their mean. */
static int32_t bonds_back(const bg_wind *w,unsigned to){return w->odd?(w->bus_was[to]+w->bus[to])>>1:w->bus[to];}
/* Nonlinear, pressure-dependent boundary drive. Remove DC at injection
 * and radiation. A shared phase seed keeps
 * the pitch predictable at this early stage instead of pretending that lip
 * and jet frequencies have been acoustically calibrated. */
static int32_t lip(int32_t s,int32_t back,int32_t drive){
    int32_t x=lim(s+mul(back,3800),-32767,32767);
    int32_t opening=lim(x+mul(drive,11000),0,32767);
    int32_t pulse=mul(opening,opening);
    return mix(x,lim(2*pulse-9000,-32767,32767),drive);
}
static int32_t reed(int32_t s,int32_t back,int32_t drive){
    int32_t x=lim(s-mul(back,4200),-32767,32767);
    int32_t closure=lim(x+mul(x,drive),-28000,28000);
    return mix(x,closure,drive);
}
static int32_t jet(bg_wind *w,int32_t s,int32_t back,int32_t drive){
    int32_t x=lim(s+mul(back,4500),-32767,32767);
    /* Delayed jet-edge response; odd cubic saturation, pressure controls jet thickness. */
    int32_t cubic=mul(mul(x,x),x);
    int32_t v=x-mul(cubic,drive/2);
    if(w->woken&&(w->model==BG_RECORDER||w->model==BG_TRANSVERSE_FLUTE)){
        if(w->odd)(void)bg_jet_tick(&w->own_way.jet,x+back/3);
        v=lim(v-mul(w->own_way.jet.out*4/3+v/3,w->woken/2),-32767,32767); /* half a turn late and upside down: in step */
    }
    w->jet=(int16_t)mix(w->jet,v,9679);
    return w->jet;
}
static int32_t buzzing_bridge(bg_wind *w,int32_t x,int32_t amount,int32_t rattle);
static bg_frame pipe_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    const voice_profile *voice=&voices[w->model];
    if(w->gate&&(!w->string_gate||w->pluck_pending)){sources_begin(w);w->onset=onset_of(w);}
    w->string_gate=w->gate;w->pluck_pending=0;
    const int32_t onset=voice_onset(w,voice);
    int32_t target=w->gate?(int32_t)w->pressure*256:0;
    int32_t diff=target-w->breath_q8;
    if(w->odd){
        w->breath_q8+=diff>=0?(diff>>w->now.attack):-((-diff)>>p->release_shift);
        if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    }
    const int32_t breath=hum(w,flutter(w,w->breath_q8/256));
    const int32_t color=w->color_q8/256;
    const int32_t loss=lim(w->loss-(color-16384)*2/3,900,16384);
    int16_t taps[BG_VECTOR_PORTS],injection[BG_VECTOR_PORTS]={0};
    if(w->odd)wave_set(w,p,loss);
    wave_read(w,p,taps);
    int32_t a=taps[0],b=p->secondary?taps[1]:0;
    const int32_t depth=mul(w->now.pd,breath)+mul(voice->pd_onset,onset)+(w->color-16384)/3;
    const uint32_t phase=bent_phase(w,a,onset,breath);
    int32_t s=bg_wind_synced(w->model)?mix(sync_sine(w,phase-w->phase,sync_ratio(w,depth)),bg_sine_q15(w->phase),syncs[w->model].note*327):p->closed?pd_odd(phase,w->step,depth):pd_sine(phase,w->step,depth);
    if(w->model==BG_TUBA&&w->panel_on&&w->panel.alive&&!w->thrift){
        /* Independently voiced throat, pulled by the bore return. */
        w->throat+=w->step/2u+(uint32_t)w->pull+(uint32_t)bg_scale((int32_t)w->step,w->mod[COLOR]/5);
        /* Low Mouth settings leave the drone bare. Pressure opens the
         * throat into a second source. Hard sync takes precedence. */
        const int32_t coupling=lim(21000+w->mod[COLOR]+(breath-BG_NATURAL)/2,0,32767);
        const int32_t blend=mul(coupling,32767-lim(mag(w->panel.sync)*7,0,29000));
        const int32_t voice=bg_scale(bg_sine_q15(w->throat+((uint32_t)a<<13)),blend);
        s=lim(s+bg_scale(voice,breath/5)+bg_scale(s,voice/5),-32767,32767);
    }
    if(w->woken&&w->model==BG_TRUMPET)   /* the lips swing by themselves; the bore and the note pull them along */
        /* They swing a quarter turn behind, so the two add up to less than their sum. */
        s=bg_sat(s+mul(bg_lip_tick(&w->own_way.lip,bg_sat(s+a))-s/2,mul(w->woken,lim(breath*3/4,0,22000))));
    w->first_out=s;
    if(w->split|w->split_goal){
        if(!w->odd){
        }else if(w->partial!=w->partial_goal){          /* cross over at the bottom: an audible crack */
            w->split-=(int16_t)(w->split/64+1);
            if(w->split<700){w->split=0;w->partial=w->partial_goal;}
        }else w->split+=(int16_t)((w->split_goal-w->split)/128+(w->split_goal>w->split)-(w->split_goal<w->split));
        const uint32_t n=w->partial;
        if(n)s=mix(s,p->closed?pd_odd(w->phase*n,w->step*n,depth/2):pd_sine(w->phase*n,w->step*n,depth/2),w->split);
    }
    w->phase+=w->step;
    const int32_t drive=lim(p->pulse+(color-16384)/2+breath/8,1500,30000);
    int32_t exc;
    if(p->exciter==LIP)exc=lip(s,a,drive);
    else if(p->exciter==REED)exc=reed(s,a,drive);
    else if(p->exciter==JET)exc=jet(w,s,a,drive);
    else if(p->exciter==LIP_REED)exc=mix(lip(s,a,drive),reed(s,b,drive),14000);
    else exc=mix(jet(w,s,a,drive),reed(s,b,drive),11000);
    exc=lim(exc+hiss(w,lim(w->now.rough+mul(w->now.chiff,onset),0,60000)),-32767,32767);
    /* Prevent DC from accumulating in the closed feedback path. */
    int32_t exc_ac=lim(exc-w->exc_x+mul(w->exc_y,32746),-32767,32767);
    w->exc_x=exc;w->exc_y=exc_ac;
    int32_t inject=mul(mul(exc_ac,breath),p->drive)+w->warp.returned/4;
    if(w->knots.running){
        const unsigned side=principals(p);
        if(w->odd)bonds_tick(w,a,taps[side]*3,taps[w->mesh.count-1u]*3,w->previous_out);
        inject+=mul(inject,bonds_back(w,MOUTH))*4+bonds_back(w,PRIME)/2;
        injection[side]=sample(bonds_back(w,SIDE));
        injection[w->mesh.count-1u]=sample(injection[w->mesh.count-1u]+bonds_back(w,FAR));
    }
    injection[0]=sample(inject);
    if(p->secondary)injection[1]=sample(inject/3);
    bg_vector_write(&w->mesh,taps,injection);
    a=lim(a-mul(bg_vector_tap(&w->mesh,0,(uint32_t)bg_hi((int32_t)w->mesh.port[0].delay,w->now.point*65536)*2u),w->now.comb),-32767,32767);
    /* Radiation is predominantly returned bore pressure; direct breath supplies
     * the attack and bell radiation emphasizes short-scale pressure changes. */
    int32_t bore=lim((p->secondary?mix(a,b,9800):a)+radiation_vector(w,p,taps),-32767,32767);
    int32_t raw=mul(bore,22000)+mul(inject,10500)+2*mul(bore-w->previous_out,p->radiation);
    w->previous_out=(int16_t)bore;
    raw=lim(raw,-32767,32767);
    if(w->mod[BUZZ]>0)raw=buzzing_bridge(w,raw/2,0,w->mod[BUZZ])*2;
    raw=voice_body(w,voice,lim(raw,-32767,32767));
    /* DC blocker, about 38 Hz; normalized headroom for the phase-only stereo path. */
    int32_t hp=lim(raw-w->dc_x+mul(w->dc_y,32686),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,aside(&w->spatial,dry)};
}

/* Original reduced traveling-string models. A pluck is a finite triangular
 * displacement/noise burst (no continuous seed); bow drive uses relative
 * string velocity and a nonlinear stick-slip approximation, with a weak
 * periodic phase seed for tuning during this uncalibrated preview. */
static int32_t tone(const bg_wind *w){return lim(w->color+amount(w,COLOR,16384),0,32767);}
static void begin_pluck(bg_wind *w,const string_profile *p){
    for(unsigned c=0;c<principals(&presets[w->model]);++c){
        const uint32_t len=w->mesh.port[c].delay>>16;
        w->pluck_total[c]=(uint16_t)lim((int32_t)len,4,BG_WIND_CAPACITY-3u);
        w->pluck_remaining[c]=w->pluck_total[c];
        /* Tone selects the physical pluck location; latch at the attack. */
        const int32_t point=lim(moved(w,p->pluck_pos)-(tone(w)-16384)/3,600,16000);
        w->pluck_position[c]=(uint16_t)lim((int32_t)((uint32_t)w->pluck_total[c]*(uint32_t)point/32768u),1,w->pluck_total[c]-1);
        w->pluck_rise[c]=(int32_t)(INT32_C(1073709056)/w->pluck_position[c]);
        w->pluck_fall[c]=(int32_t)(INT32_C(1073709056)/(w->pluck_total[c]-w->pluck_position[c]));
        w->pluck_fade[c]=(int32_t)(presets[w->model].noise*INT32_C(32768)/w->pluck_total[c]);
    }
    /* A plectrum crosses a pair of strings: it leaves the second one a moment
     * later, 5 ms in a slow stroke and 2 in a fast one. */
    if(w->model==BG_MANDOLIN){
        w->flex[0]=w->flex[1]=0;w->tremolo=0;
        const unsigned lag=w->stroke<0?0:1;
        w->pluck_remaining[lag]=(uint16_t)(w->pluck_total[lag]+w->rate/1000u*(uint32_t)(5*32768-3*w->pressure)/32768u);
    }
    w->pluck_level=w->pressure;
}
static int32_t pluck_tick(bg_wind *w,const bg_wind_preset *p,unsigned c,int32_t heard){
    if(!w->pluck_remaining[c])return 0;
    const int32_t left=w->pluck_remaining[c],n=w->pluck_total[c]-left;
    if(n<0){w->pluck_remaining[c]=(uint16_t)(left-1);return 0;} /* not there yet */
    const int32_t tri=(n<w->pluck_position[c]?n*w->pluck_rise[c]:left*w->pluck_fall[c])>>15;
    const int32_t pick=(part(noise(w),(left*w->pluck_fade[c])>>15)*181)>>7;
    w->pluck_remaining[c]=(uint16_t)(left-1);
    int32_t force=mul(part(bg_sat((tri-16384)*2+pick),w->pluck_level),p->drive);
    if(w->model==BG_MANDOLIN&&w->panel.alive){
        /* Flexible pick stores part of the force and releases at the tip. */
        w->flex[c]+=bg_scale(force-w->flex[c],4500+tone(w)/2);
        force=left==1?force-w->flex[c]/2:w->flex[c];
        /* The string pushes back: what still rang is caught by the pick. */
        force-=mul(heard,mul(w->woken,5000));
    }
    return force;
}
static int32_t bow_tick(bg_wind *w,const bg_wind_preset *p,int32_t returned,int32_t breath,int32_t onset){
    /* Bow/friction force changes sign with relative velocity; high speed
     * reduces adhesion. Seed is deliberately retained for reliable pitch. */
    const int32_t velocity=mul(returned,21000);
    const uint32_t phase=bent_phase(w,returned,onset,breath),went=phase-w->bent;w->bent=phase;
    /* The edge needs the speed of the bent phase; backwards has its edge too. */
    int32_t seed=bg_wind_synced(w->model)?mix(sync_ramp(w,phase-w->phase,sync_ratio(w,mul(w->now.index+onset/4,breath))),bg_sine_q15(w->phase+(UINT32_C(1)<<31)),syncs[w->model].note*327):
        (int32_t)(phase>>16)-32768-(went<UINT32_C(0x40000000)&&went>65536u?bg_blep(phase,went):0);
    w->first_out=seed;
    if(w->split|w->split_goal){
        if(w->odd)w->split+=(int16_t)((w->split_goal-w->split)/256+(w->split_goal>w->split)-(w->split_goal<w->split));
        const uint32_t whistle=w->phase*w->partial;
        seed=mix(seed,(int32_t)(whistle>>16)-32768-bg_blep(whistle,w->step*w->partial),w->split);
    }
    int32_t bow=6000+breath/5+(w->color_q8/256)/4;
    if(w->woken&&w->model==BG_VIOLIN){   /* a hand cannot turn round at once: the hair grips in passing */
        bg_grip *const g=&w->own_way.grip;
        g->way=w->stroke<0?lim(g->way-57,-32767,32767):lim(g->way+57,-32767,32767);
        bow=mul(bow,g->way);
    }else if(w->stroke<0)bow=-bow;
    const int32_t relative=lim(bow-velocity+mul(seed,12500),-32767,32767);
    const int32_t mag=relative<0?-relative:relative;
    int32_t friction=mul(relative,32767-mul(mag,24000));
    if(w->woken&&w->model==BG_VIOLIN)
        friction=mix(friction,bg_grip_tick(&w->own_way.grip,relative,5000+breath/3)*2,w->woken);
    const int32_t contact=lim(mul(seed,p->pulse)+mul(friction,23000-p->pulse/3)+hiss(w,w->now.rough),-32767,32767);
    const int32_t exc=lim(contact-w->exc_x+mul(w->exc_y,32746),-32767,32767);
    w->exc_x=contact;w->exc_y=exc;
    return mul(mul(exc,breath),p->drive);
}
/* Half rate. Felt mallet: a half-sine-squared force pulse, shorter for harder strokes. */
static int32_t mallet_tick(bg_wind *w,const bg_wind_preset *p,int32_t onset){
    int32_t force=0;
    if(w->pluck_remaining[0]){
        const uint32_t n=(uint32_t)(w->pluck_total[0]-w->pluck_remaining[0]);
        const int32_t s=bg_sine_q15((n*32768u/w->pluck_total[0])<<16);
        /* Equal impulse for every contact time: harder is brighter, not weaker. */
        force=mul(mul(s,s),w->pluck_level)*(int32_t)(2u*MALLET_AREA)/(int32_t)w->pluck_total[0];
        --w->pluck_remaining[0];
    }
    if(w->gate&&w->effort>4000){
        /* The mallet stays on the rim and rubs: the bowl starts to sing. */
        const int32_t size=(w->modes[w->bank][0].y1<0?-w->modes[w->bank][0].y1:w->modes[w->bank][0].y1)>>14;
        w->howl_level+=size>w->howl_level?(size-w->howl_level)/16:-(w->howl_level/512+1);
        const int32_t room=11000-w->howl_level;
        if(room>0)force+=mul(mul(bg_sine_q15(w->phase),past(w)-4000),room)*2;
    }
    int32_t bowl=0;
    for(unsigned i=0;i<BG_VOICE_MODES;++i)
        for(unsigned n=0;n<BG_STRING_NOTES;++n){
            bg_resonator *m=&w->modes[n][i];
            const int32_t x=n==w->bank?force:0;
            if(x|m->y1|m->y2)bowl+=mul(lim(bg_resonator_mode_tick(m,x),-32767,32767),bowl_gain[i]);
        }
    const int32_t knock=mul(mul(mul(noise(w),w->now.chiff),onset),w->pluck_level);
    return lim(mul(bowl/2,p->drive)*2+knock,-65000,65000);
}
/* What still rings, or the bowl: one step at half rate. */
static void slow_sources(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    int32_t sum[2]={0,0};
    if(p->exciter==MALLET)sum[0]=mallet_tick(w,p,w->onset/256);
    else{
        const int32_t comb=w->now.comb;
        for(bg_string_tail *t=w->tail,*const end=t+BG_STRING_NOTES-1u;t<end;++t){
            const bg_tail_wave *const x=bg_tail_next(t);
            if(!x)continue;
            if(w->thrift&&t>w->tail+1){ /* too much to do: the oldest fade within some milliseconds */
                t->scale-=(t->scale>>6)+1;
                if(t->scale<8){t->courses=t->used=t->ready=0;continue;}
            }
            const int32_t scale=t->scale;
            /* scale stays below 2^17, the waves below 2^16 */
            sum[0]+=bg_hi((x->wave[0]-part(x->pickup,comb))*8192,scale*128);sum[1]+=bg_hi(x->wave[1]*8192,scale*128);
        }
    }
    for(unsigned c=0;c<2u;++c){
        int32_t *y=w->late[c];
        y[0]=y[1];y[1]=y[2];y[2]=y[3];y[3]=sum[c];
    }
}
static void strike_again(bg_wind *w,int32_t force){if(is_solid(w))bg_solid_strike(&w->solid,force,w->mod);}
/* The value at this full-rate sample: a stored one, or a cubic between two. */
static int32_t between(const bg_wind *w,unsigned c){
    const int32_t *y=w->late[c];
    return w->odd?(9*(y[1]+y[2])-y[0]-y[3])>>4:y[2];
}
static int32_t buzzing_bridge(bg_wind *w,int32_t x,int32_t amount,int32_t rattle){ /* x at half scale */
    /* Unilateral soft contact: jawari-like asymmetry, not a sampled buzz. */
    const int32_t contact=x>0?x-2*part(part(x,x),21000):x;
    int32_t y=mix(x,contact,amount);
    /* The knob adds a string that slaps the bridge once per swing, at any level. */
    if(rattle>0)y=lim(y+2*mul(((x>0?x/4+hiss(w,x):3*x/2)-y)/2,rattle),-32767,32767);
    return y;
}
static inline __attribute__((__always_inline__)) bg_frame string_run(bg_wind *w,unsigned exciter,int secondary){
    const bg_wind_preset *p=&presets[w->model];
    const string_profile *s=&strings[w->model-BG_WIND_MODELS];
    const voice_profile *voice=&voices[w->model];
    if(w->gate && (!w->string_gate || w->pluck_pending)){
        if(w->panel_on&&w->panel.alive){
            if(w->model==BG_MANDOLIN||exciter==BOW)
                w->stroke=mag(w->motion.edge)>8000?(w->motion.edge>0?1:-1):(w->stroke>0?-1:1);
            if(exciter==MALLET||w->model==BG_MANDOLIN)w->strike=w->pressure;
        }else w->stroke=0;
        if(exciter==PLUCK)begin_pluck(w,s);
        if(exciter==MALLET){
            /* About 1.6 ms soft to 0.3 ms hard at 220 Hz, shorter on small bowls;
             * tone selects a harder mallet too. */
            const int32_t hard=(w->pressure+tone(w))/2;
            w->pluck_total[0]=w->pluck_remaining[0]=(uint16_t)lim(
                (int32_t)((uint64_t)(w->rate/2u)*(uint32_t)(((1600-hard*1300/32768)*exp2_q12(-amount(w,COLOR,5000)))>>12)*320u/((uint64_t)(w->pitch_millihz+100000u)*1000u)),6,200);
            w->pluck_level=w->pressure;
        }
        sources_begin(w);w->onset=onset_of(w);w->hit=(int16_t)past(w);
    }
    const int32_t onset=voice_onset(w,voice);
    if(w->odd)slow_sources(w);
    w->string_gate=w->gate;w->pluck_pending=0;
    const int32_t target=w->gate?(int32_t)w->pressure*256:0;
    const int32_t diff=target-w->breath_q8;
    if(w->odd){
        w->breath_q8+=diff>=0?(diff>>w->now.attack):-((-diff)>>p->release_shift);
        if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    }
    const int32_t color=w->color_q8/256;
    const int32_t loss=lim(w->loss-(color-16384)/4,900,16384);
    int16_t taps[BG_VECTOR_PORTS],injection[BG_VECTOR_PORTS]={0};
    if(w->odd)wave_set(w,p,loss);
    wave_read(w,p,taps);
    int32_t a=taps[0],b=secondary?taps[1]:0;
    int32_t inject=exciter==PLUCK?pluck_tick(w,p,0,a):exciter==MALLET?between(w,0)
        :bow_tick(w,p,a,flutter(w,w->breath_q8/256),onset);
    /* Bow hair scrape while the string locks to the bow. */
    if(exciter==BOW)inject+=mul(mul(hiss(w,w->now.chiff),onset),w->breath_q8/256)/4;
    if(exciter==MALLET)inject=lim(inject/20,-32767,32767); /* the air cavity only picks up part of the motion */
    if(w->phase+w->step<w->phase)w->cycle=(uint8_t)(w->cycle+1u<beyond[w->model][1]?w->cycle+1u:0u);
    w->phase+=w->step;
    int32_t growl=0;
    if(exciter==BOW&&w->step_up){
        /* Only one period in two or three gets the full bow. */
        if(w->cycle)inject-=mul(inject,w->step_up*110);
        w->jet=(int16_t)mix(w->jet,lim(mul(inject,w->step_up*120)*20,-32767,32767),2172); /* low, not harsh */
        growl=w->jet;
    }
    if(exciter==PLUCK&&w->model!=BG_MANDOLIN&&w->panel_on&&(w->effort>0||w->howl_level>255)){
        /* As a guitar before its own loudspeaker: one partial comes back, held
         * at a level instead of clipped. */
        const int32_t size=(a<0?-a:a)*256;
        if(w->odd)w->howl_level+=size>w->howl_level?(size-w->howl_level)/16:-(w->howl_level/4096+1);
        const int32_t back=bg_sat(bg_resonator_band_tick(&w->howl,a)),room=13000-w->howl_level/256;
        /* The played note is damped so that the partial can take over. */
        if(w->gate&&w->effort>0){
            inject-=mul(a,past(w)/80);
            if(room>0)inject+=mul(mul(back,past(w)/2),room*2);
        }
    }
    if(w->knots.running){
        const unsigned side=principals(p);
        if(w->odd)bonds_tick(w,a,taps[side]*4,taps[w->mesh.count-1u]*4,w->bridge_previous*2);
        if(exciter==BOW)inject+=mul(inject,bonds_back(w,MOUTH))*4; /* what is plucked has no breath, see bonds[] */
        inject+=bonds_back(w,PRIME)/(exciter==MALLET?1:6);
        injection[side]=sample(bonds_back(w,SIDE));
        injection[w->mesh.count-1u]=sample(injection[w->mesh.count-1u]+bonds_back(w,FAR));
    }
    int32_t given=0,rub=0;
    if(exciter==PLUCK&&w->woken){
        if(w->model==BG_MANDOLIN)         /* both courses stand on one light bridge and move it, and it moves them */
            inject-=given=mul(lim(bg_resonator_band_tick(&w->own_way.bridge,bg_sat((a+b)/2)),-32767,32767),w->woken/32);
        else if(w->model==BG_SITAR)
            inject-=rub=mul(bg_touch(a,w->touch,&w->own_way.was),w->woken);
    }
    injection[0]=sample(inject+w->warp.returned/6);
    if(secondary){
        const int32_t excitation2=exciter==PLUCK?mul(pluck_tick(w,p,1,b),s->second_drive):mul(inject,s->second_drive);
        injection[1]=sample(excitation2-given);
    }
    bg_vector_write(&w->mesh,taps,injection);
    const int32_t pickup=bg_vector_tap(&w->mesh,0,w->string_tap_delay_q16);
    /* Pick or finger noise knocks on the body, not on the string. */
    const int32_t tap=exciter==PLUCK&&onset?mul(mul(hiss(w,w->now.chiff),onset),w->pluck_level)/2:0;
    const int32_t comb=w->now.comb;
    int32_t sum=a-part(pickup,comb)+tap+growl+rub*5;       /* what the bridge takes, the body gets */
    if(w->front&&w->own.fold.running){
        int32_t both[2]={sum,b};bg_fold_tick(&w->own.fold,w->step,both);sum=both[0];b=both[1];
    }
    sum+=between(w,0);b+=between(w,1);
    /* All notes share one bridge and body. Half scale from here leaves room for
     * chords; the voice level restores it. */
    const int32_t main=lim(sum,-65000,65000);
    b=lim(b,-65000,65000);
    int32_t body=lim((secondary?main+bg_scale(b-main,s->second_mix):main)+radiation_vector(w,p,taps),-65000,65000)/2;
    if(w->declick){
        if(w->declick==INT32_MAX)w->declick=(w->bridge_previous-body)*256;
        body=lim(body+w->declick/256,-32767,32767);
        if(w->odd)w->declick-=w->declick/64+(w->declick>0)-(w->declick<0);
    }
    const int32_t radiated=buzzing_bridge(w,body,w->now.buzz,w->mod[BUZZ]);
    /* Body/radiation filters are outside the feedback path. */
    w->body_low=mix(w->body_low,radiated,s->body_a);
    w->body_mid=mix(w->body_mid,radiated,s->body_b);
    const int32_t low=mix(radiated,w->body_low,s->body_mix);
    const int32_t band=w->body_mid-w->body_low;
    int32_t raw=bg_sat(low+part(band,9500)+part(inject,1500)
                         +2*part(radiated-w->bridge_previous,p->radiation));
    raw=voice_body(w,voice,raw);
    w->bridge_previous=radiated;
    const int32_t hp=lim(raw-w->dc_x+mul(w->dc_y,32734),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    const int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,aside(&w->spatial,dry)};
}
/* The plucked pairs are the heaviest models: they get a copy of their own,
 * without the questions that never change. */
static bg_frame string_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    return w->pairs?string_run(w,PLUCK,1):string_run(w,p->exciter,p->secondary);
}
void bg_wind_panel(bg_wind *w,const bg_panel *p){
    w->panel=*p;w->pressure=(int16_t)lim(p->level,0,32767);
    if(!w->panel_on){w->panel_on=1;w->panel_count=0;}
}
/* Two time scales per attack. Signed depths are Q15 offsets in the
 * existing control domain. Time constants are 2^shift / 1500 seconds. */
typedef struct {
    uint8_t contact,body,fast,slow;
    int16_t edge,bloom;
} articulation;
static const articulation gestures[BG_ALL_MODELS]={
    [BG_TRUMPET]          ={PD,COLOR,5,7, 7800, 3200},
    [BG_TROMBONE]         ={COLOR,FOCUS,6,8, 3200,-4700},
    [BG_FLUGELHORN]       ={COLOR,FOCUS,7,9,-5100, 5100},
    [BG_TUBA]             ={CHIFF,SIZE,5,9, 5200,-7000},
    [BG_RECORDER]         ={CHIFF,PD,4,7, 6900,-3600},
    [BG_PANFLUTE]         ={NOISE,COMB,5,8, 3300, 6100},
    [BG_CLARINET]         ={COLOR,PD,5,7,-3900, 6300},
    [BG_TRANSVERSE_FLUTE] ={NOISE,COLOR,6,8, 2800, 4700},
    [BG_BRASS_REED]       ={PD,SPREAD,6,9, 5600,-5100},
    [BG_BREATH_PRISM]     ={CHIFF,SIZE,5,9, 3400,-3900},
    [BG_GUITAR]           ={COMB,FOCUS,5,8,-6100, 3500},
    [BG_VIOLIN]           ={BUZZ,COMB,6,7, 7100,-4700},
    [BG_CELLO]            ={COLOR,FOCUS,7,9,-3600, 5900},
    [BG_CONTRABASS]       ={BUZZ,COLOR,7,9, 4400,-5500},
    [BG_SITAR]            ={BUZZ,SPREAD,5,8, 5500, 6800},
    [BG_MANDOLIN]         ={COLOR,SPREAD,4,7, 5700,-3900},
    [BG_VIOLA]            ={COMB,SIZE,6,8, 4200, 3100},
    [BG_HOLLYWOOD_BOOMBASS]={COLOR,FOCUS,5,9, 6400,-5300},
    [BG_SINGING_BOWL]     ={FOCUS,SPREAD,6,10,-4200, 6100},
    [BG_GRAVITY_HARP]     ={COMB,COLOR,6,10, 4100, 6900},
    [BG_KICK]             ={BG_S_CLICK,BG_S_ROOM,4,7, 5600, 5200},
    [BG_SNARE]            ={BG_S_AIR,BG_S_WIRES,4,7, 7100, 4400},
    [BG_TOM]              ={BG_S_AIR,BG_S_ROOM,5,8, 4100, 6700},
    [BG_TABLA]            ={BG_S_CLICK,BG_S_AIR,5,7, 3600,-5400},
    [BG_CRASH]            ={BG_S_AIR,BG_S_WIRES,5,8,-4200, 3700},
    [BG_RIDE]             ={BG_S_CLICK,BG_S_ROOM,4,9, 5500,-4600},
    [BG_TAM_TAM]          ={BG_S_CLICK,BG_S_AIR,5,10,-3900, 9700},
    [BG_STEEL_SHEET]      ={BG_S_ROOM,BG_S_AIR,7,9,-5300, 6500},
    [BG_ANVIL]            ={BG_S_CLICK,BG_S_AIR,4,7, 7900,-6100},
    [BG_COIL]             ={BG_S_AIR,BG_S_ROOM,6,9, 5300,-6600}
};
/* Signed distance from a 5 ms follower. Ignore small ADC excursions.
 * Round toward the input so even the last few counts settle. */
static int32_t travel(int32_t *last,int32_t x){
    const int32_t d=x-*last;
    *last+=(d+(d<0?-7:7))/8;
    return d-lim(d,-160,160);
}
static int32_t memory(int32_t old,int32_t x,unsigned shift){
    /* Capture a peak immediately, then release on the material's time scale. */
    if((x>0&&x>old)||(x<0&&x<old))return x;
    const int32_t mask=(1<<shift)-1;
    return old-(old+(old<0?-mask:mask))/(1<<shift);
}
/* Loud is not just more: a brass bore steepens the wave, a gong wakes its small
 * waves, a felt or a leaf gets duller. In 45ths of what is played above or below
 * medium loud. Only colour moves, never tension, so the pitch stays. */
static const int8_t overtones[BG_ALL_MODELS]={34,-24,24,-14,9,-9,20,11,27,-18, 22,18,-12,13,28,20,-15,-20,15,11,
    13,26,11,-14,30,18,32,24,11,20};
static BG_COMPACT void overtone(bg_wind *w,int32_t goal[BG_MODS]){
    int32_t want=0;
    if(w->woken&&!w->thrift){
        const int32_t all=w->band[0]+w->band[1]+w->band[2];
        want=(lim(all*2,0,30000)-9000)*overtones[w->model]/45;
        /* What is shrill already gets damped, whatever the model: no way to run away. */
        const int32_t shrill=(int32_t)((uint32_t)lim(w->band[2],0,65535)*32767u/(uint32_t)(all+64));
        want-=lim(shrill-11000,0,16000)/2;
        want=all<200?0:mul(want,w->woken);
    }
    w->band[0]=w->band[1]=w->band[2]=0;
    w->overtone+=(want*16-w->overtone)/24;                  /* 16 ms */
    const unsigned to=is_solid(w)?BG_S_AIR:COLOR;
    if(w->overtone)goal[to]=lim(goal[to]+w->overtone/16,-32767,32767);
}
static BG_COMPACT void respond(bg_wind *w,int32_t goal[BG_MODS]){
    bg_motion *m=&w->motion;
    if(!w->panel.alive||!w->gate||w->thrift>1u){
        if(m->ready)bg_wipe(m,sizeof *m);
        return;
    }
    const articulation *a=&gestures[w->model];
    int32_t speed[BG_KNOBS],pace[2]={0,0};
    for(unsigned k=0;k<BG_KNOBS;k++){
        /* Follow hand travel over 5 ms, but measure the external jack
         * from one tick to the next, before the summed macro clips. */
        const bg_panel *p=&w->panel;
        const int patched=(p->patched>>k)&1u;
        int32_t hand=2*((int32_t)p->knob[k]-16384),cv=0;
        if(k==BG_KNOB_BITE){
            hand=patched?0:p->knob[k];
            if(patched)cv=bg_wind_knob_value(w,k);
        }else if(k==BG_KNOB_HARMONICS)cv=p->cv[k];
        else if(patched)cv=2*mul(p->cv[k],k==BG_KNOB_TIMBRE?p->timbre_amount:p->morph_amount);
        /* A plug that goes in or out is not a gesture. */
        if(!m->ready||((m->patched^p->patched)>>k&1u)){m->last[k]=hand;m->cv[k]=cv;}
        const int32_t jump=cv-m->cv[k];m->cv[k]=cv;
        const int32_t turned=4*travel(&m->last[k],hand),sent=2*(jump-lim(jump,-96,96));
        speed[k]=lim(turned+sent,-32767,32767);pace[0]+=turned;pace[1]+=sent;
    }
    m->patched=w->panel.patched;
    /* Not how fast but how suddenly: starting, stopping and turning round are accents, a
     * steady sweep is not. Hand and cable each have their own, so they never cancel. */
    int32_t jerk=0;
    for(unsigned i=0;i<2u;++i){
        const int32_t d=lim(pace[i],-60000,60000)-m->pace[i];
        m->pace[i]+=d/3;jerk+=lim(mag(d)-2600,0,9000);
    }
    if(!m->ready){
        m->level=w->pressure;m->pitch=w->step;m->ready=m->armed=1;jerk=0;
    }
    if(w->contact<jerk)w->contact=jerk;
    if(w->residue<jerk)w->residue=jerk;
    const int32_t rise=travel(&m->level,w->pressure);
    if(rise<900)m->armed=1;
    if(rise>3400&&m->armed){
        m->armed=0;
        if(!bg_wind_struck(w->model)&&w->string_gate&&!w->pluck_pending){
            const int32_t accent=lim(rise*2,0,21000);
            if(w->contact<accent)w->contact=accent;
            if(w->residue<accent)w->residue=accent;
            const int32_t attack=mul(accent,onset_of(w)/256)*256;
            if(w->onset<attack)w->onset=attack;
        }
    }
    /* Leave the bore's register selection to strain(). */
    const int threshold=is_solid(w)?28400:w->model==BG_SITAR?25700:27200;
    m->pressed=w->pressure>(threshold-(m->pressed?2400:0));
    int32_t slide=0;
    if(m->pitch&&w->step!=m->pitch){
        const int64_t delta=(int64_t)w->step-m->pitch;
        const int64_t ratio=delta*1048576/m->pitch;
        slide=ratio>32767?32767:ratio< -32767?-32767:(int32_t)ratio;
    }
    m->pitch=w->step;
    const int32_t touch=speed[BG_KNOB_TIMBRE]+speed[BG_KNOB_BITE]/2+rise*2;
    const int32_t ring=speed[BG_KNOB_HARMONICS]+speed[BG_KNOB_MORPH]/2+slide;
    m->edge=memory(m->edge,lim(touch,-32767,32767),a->fast);
    m->body=memory(m->body,lim(ring,-32767,32767),a->slow);
    const int32_t grip=m->edge/2+(m->pressed?8192:0);
    goal[a->contact]=lim(goal[a->contact]+mul(grip,a->edge),-32767,32767);
    goal[a->body]=lim(goal[a->body]+mul(m->body/2,a->bloom),-32767,32767);
    if(w->thrift)return;
    const int32_t move=speed[BG_KNOB_MORPH]+speed[BG_KNOB_HARMONICS]/2;
    if(!is_solid(w)){
        /* Rotate the existing junction, keeping its gain unchanged. */
        goal[SPREAD]=lim(goal[SPREAD]+move/5,-32767,32767);
    }else if((move||w->exchange)&&w->model!=BG_TABLA){
        /* Convex mixing at two equal-mass nodes preserves their sum and
         * contracts their difference. Exclude the loaded membrane. */
        bg_solid *s=&w->solid;
        const unsigned i=s->pick[0],j=s->pick[1];
        int32_t amount=lim((move<0?-move:move)+w->exchange/2,0,32767);
        /* A plate that bends far couples its modes more: big swings spread, small ones stay. */
        if(w->model==BG_TAM_TAM)amount+=lim(mag(s->v[j]/512-s->v[i]/512),0,32767);
        const int32_t transfer=(int32_t)(((int64_t)s->v[j]-s->v[i])*amount/1048576);
        s->v[i]+=transfer;s->v[j]-=transfer;
    }
}
/* One physical lead and up to three phase-coupled players. Ratios Q14,
 * vibrato in tenths of Hz, envelope times in control ticks (powers of two). */
typedef struct {
    uint16_t ratio[3];
    uint8_t rate,depth,attack,release,colour,gain_q7;
} ensemble;
static const ensemble *section_for(unsigned model){
    static const ensemble brass={{16324,16462,0},33,32,4,6,36,157},
        air={{16290,16500,32705},61,75,3,5,9,124},
        strings={{16303,16439,16497},47,89,5,7,55,148},
        bass={{16292,0,0},19,28,6,8,42,145},
        courses={{16342,16442,16495},8,0,2,7,0,88},
        plates={{14320,22140,38610},4,14,2,8,0,84},
        bowls={{16466,24520,43745},5,8,2,9,4,70};
    switch(model){
        case BG_CONTRABASS:return &bass;
        case BG_MANDOLIN:return &courses;
        case BG_STEEL_SHEET:return &plates;
        case BG_FLUGELHORN:return &brass;
        case BG_PANFLUTE:return &air;
        case BG_VIOLA:return &strings;
        case BG_SINGING_BOWL:return &bowls;
        default:return 0;
    }
}
/* One bounded control-rate path per instrument. Phase correction changes
 * only the companion oscillator. 64 samples separate phase observations. */
static BG_COMPACT void interact(bg_wind *w){
    w->pull=0;
    const int plain=!w->panel.alive||w->thrift;
    /* What is synced from outside keeps time with that, not with itself. */
    const int32_t free=(plain?0:32767-lim(mag(w->panel.sync)*8,0,32767))-w->woken;
    w->woken+=(free+(free<0?-7:7))/8;
    if(plain){w->exchange=0;return;}
    if(w->model==BG_MANDOLIN){
        const int32_t rate=bg_wind_knob_value(w,BG_KNOB_BITE)-24576;
        if(!w->gate||rate<=0)w->tremolo=0;
        else if(++w->tremolo>=(uint32_t)(250-rate/50)){
            /* Re-excite the current pair without allocating another tail. */
            w->stroke=-w->stroke;
            begin_pluck(w,&strings[BG_MANDOLIN-BG_WIND_MODELS]);
            w->pluck_level=(int16_t)mul(w->pressure,w->stroke<0?22500:28800);
            w->strike=w->contact=w->pluck_level;w->residue=lim(w->contact+w->residue/2,0,32767);
        }
    }
    const int32_t energy=lim(w->sum_level/2,0,32767);
    const int32_t step=(int32_t)w->step;
    const unsigned m=w->model;
    int32_t target=0;
    if(m==BG_TRUMPET||m==BG_FLUGELHORN){
        const unsigned n=m==BG_TRUMPET?2u:4u;
        const int32_t error=bg_sine_q15(n*w->phase-w->second);
        /* Detuning competes with pressure-dependent injection locking. */
        w->pull=bg_scale(step,w->mod[COLOR]/256)+bg_scale(error,w->pressure/2)*224;
        /* The lips of the soloist are tuned with MOUTH and held by the bore: at the far
         * ends, or blown softly, they let go of the note and beat against it. */
        if(m==BG_TRUMPET)bg_lip_set(&w->own_way.lip,(uint32_t)(step+bg_scale(step,w->mod[COLOR]/16)),8000+w->pressure/2,w->pressure/8);
    }else if(m==BG_CONTRABASS||m==BG_TUBA){
        const uint32_t sub=m==BG_TUBA?w->throat:w->second;
        const int32_t phase=bg_sine_q15(w->phase-2u*sub);
        w->pull=bg_scale(phase,w->pressure/2)*112;
        if(m==BG_CONTRABASS)w->pull+=bg_scale(step,w->mod[BUZZ]/384);
    }else if(m==BG_VIOLIN||m==BG_VIOLA){
        /* Non-integer ratios near the octave. Different rates avoid a
         * common beat when several bowed voices share the same pitch. */
        w->pull=bg_scale(step,(m==BG_VIOLIN?463:-733)+w->motion.edge/128);
    }else if(m==BG_TRANSVERSE_FLUTE){
        /* A shorter way across: a quarter of a period, so the octave comes forward. A swarm
         * never holds still: the way changes all the time, which roughens the air. */
        const int32_t across=(int32_t)((UINT32_C(0x80000000)/w->step)*(uint32_t)(36000*64/(12500+w->pressure)));
        w->gust=w->gust*1664525u+1013904223u;
        w->own_way.jet.goal=lim(across+mul(across,((int32_t)(w->gust>>16)-32768)*2/3),256,(BG_JET-2)*256);
    }else if(m==BG_RECORDER||m==BG_PANFLUTE){
        if(m==BG_RECORDER) /* half a period to cross, less when blown harder */
            w->own_way.jet.goal=lim((int32_t)((UINT32_C(0x80000000)/w->step)*(uint32_t)(36000*64/(12500+w->pressure))*2u),256,(BG_JET-2)*256);
        w->gust=w->gust*1664525u+1013904223u;
        target=bg_scale((int32_t)(w->gust>>16)-32768,w->pressure);
    }else if(m==BG_SITAR){
        /* Bridge force grows quadratically past the contact threshold. */
        const int32_t excess=lim(energy-4500,0,28000);
        w->touch=5200-bg_wind_knob_value(w,BG_KNOB_BITE)/10;
        target=mul(excess,excess);
    }else if(m==BG_MANDOLIN||m==BG_GRAVITY_HARP){
        target=m==BG_MANDOLIN?(energy+w->contact)/3:(energy+w->residue)/2;
    }else if(m==BG_TAM_TAM)target=energy;
    const int32_t d=target-w->exchange;
    w->exchange+=d/(m==BG_RECORDER?3:m==BG_GRAVITY_HARP?72:12)+(d>0)-(d<0);
}
static int modal_section(unsigned m){
    return m==BG_SINGING_BOWL||m==BG_MANDOLIN||m==BG_STEEL_SHEET;
}
static BG_COMPACT void conduct(bg_wind *w){
    bg_section *s=&w->section;
    const ensemble *e=section_for(w->model);
    if(!e)return;
    if(!w->panel.alive||w->thrift){
        w->strike=0;
        if(s->active)bg_wipe(s,sizeof *s);
        return;
    }
    const int32_t morph=(bg_wind_knob_value(w,BG_KNOB_MORPH)+32767)/2;
    const int32_t spread=(bg_wind_knob_value(w,BG_KNOB_HARMONICS)+32767)/2;
    const int32_t touch=(bg_wind_knob_value(w,BG_KNOB_TIMBRE)+32767)/2;
    const int32_t lock=(bg_wind_knob_value(w,BG_KNOB_BITE)+32767)/2;
    const int32_t loud=lim(w->sum_level*e->gain_q7/1024,0,18000);
    const int modal=modal_section(w->model),pick=w->model==BG_MANDOLIN;
    /* Opening MORPH over a ringing solo transfers energy only once. */
    const int32_t hit=w->strike>0?w->strike/3:(!w->strike&&!s->active?loud:0);
    w->strike=modal&&morph&&(hit||w->strike)?-1:0;
    if(!s->active&&!morph)return;
    if(!s->active)s->pitch=w->step;
    if(w->gate)s->held+=(loud-s->held)/16;
    int32_t air=0;
    s->active=0;
    s->colour=e->colour*(128+touch/128);
    s->link=lock/4;
    for(unsigned i=0;i<3&&e->ratio[i];i++){
        bg_player *p=&s->player[i];
        /* For paired strings, cos(delta*t) times the carrier gives two
         * equal sidebands. Give each pair its own width in Hz. */
        p->drift+=pick?(6u+i*5u+(uint32_t)spread/900u)*286331u:(e->rate+i*7u)*286331u;
        const int32_t vibrato=bg_sine_q15(p->drift);
        const int32_t width=4096+spread/2+mul(morph,morph);
        const int32_t base=e->ratio[i],centre=base>21000||w->model==BG_STEEL_SHEET?base:16384;
        const int32_t ratio=centre+mul(base-centre,width)+mul(vibrato,e->depth);
        /* Different lag during slides, without disturbing the lead. */
        const int32_t pitch=(int32_t)w->step+((int32_t)s->pitch-(int32_t)w->step)*(int32_t)(i+1)/4;
        const uint32_t step=(uint32_t)(((int64_t)pitch*ratio)>>14);
        p->step=step*2u;
        if(w->model==BG_STEEL_SHEET||w->model==BG_SINGING_BOWL){
            /* Duffing: a flat plate stiffens as it bends further, a domed one gives way, and
             * the thinnest does most. Pitch comes home as they fade; the energy only falls. */
            static const int16_t bend[2][3]={{700,-420,230},{1500,-1100,2600}};
            const int32_t far=lim(p->level/60,0,32767);
            p->step+=(uint32_t)bg_scale((int32_t)p->step,mul(mul(far,far),bend[w->model==BG_STEEL_SHEET][i]));
        }
        const int32_t seat=lim((morph-(int32_t)i*5600)*3,0,32767);
        const int32_t band=lim((INT32_C(805306368)-(int32_t)step)/4096,0,32767);
        if(modal){
            /* Contractive complex rotation at half rate. Q8 histories
             * keep quiet tails audible. Strike once, never follow RMS. */
            p->cosine=bg_sine_q15(p->step+UINT32_C(0x40000000));
            p->sine=bg_sine_q15(p->step);
            if(hit){
                p->delay=pick?(int32_t)(w->stroke<0?2-i:i)*(4+touch/2400):0;
                p->impulse=mul(mul(hit,seat),band)*256;
                if(pick)p->drift=0;
            }
            if(p->delay)--p->delay;
            else if(p->impulse){
                p->x=lim(p->x+p->impulse,-6000000,6000000);p->impulse=0;
            }
            if(pick)p->beat=bg_sine_q15(p->drift+UINT32_C(0x40000000));
            p->level=mag(p->x)+mag(p->y);
            s->active|=p->level>2048||p->impulse!=0;
            continue;
        }
        if(!p->noise)p->noise=(i+1)*UINT32_C(2654435761);
        /* Everybody breathes alone: comes in a little later than the next one, never
         * presses quite the same, and stops in an own time, whatever the lead does. */
        if(w->gate&&!s->gate)p->delay=(int32_t)(p->noise>>16)%18+(int32_t)i*20;
        if(!w->gate)p->delay=0;
        if(p->delay)--p->delay;
        const int32_t blow=w->gate&&!p->delay?w->pressure-(int32_t)i*900+mul(vibrato,2600):w->gate?p->impulse:0;
        p->impulse+=(blow-p->impulse)/(int32_t)(blow>p->impulse?14u+i*9u:40u+i*34u);
        if(!w->gate&&p->impulse<128)p->impulse=0;
        /* The bow of each follows the lead's turn in its own time. */
        const int32_t way=w->stroke<0?-32767:32767;
        p->cosine+=lim(way-p->cosine,-3600+(int32_t)i*900,3600-(int32_t)i*900);
        air+=p->impulse;
        const int32_t target=mul(mul(lim(s->held*(p->impulse/8)*(w->model==BG_CONTRABASS?4+mul(w->woken,8):w->model==BG_FLUGELHORN?7:5)/14000,0,22000),seat),band);
        const int32_t d=target-p->level;
        const unsigned shift=(d>0?e->attack-1u:4u)+(i+1u)/2u;     /* the slow part is the breath above */
        p->level+=(d+(d<0?1-(1<<shift):(1<<shift)-1))/(1<<shift);
        s->active|=p->level!=0||p->delay||p->impulse;
    }
    s->pitch=(uint32_t)((int32_t)s->pitch+((int32_t)w->step-(int32_t)s->pitch)/12);
    s->mix+=(morph-s->mix)/16;s->gate=w->gate;
    s->share=w->model==BG_PANFLUTE?lim(38000-air/8,0,32767):32767; /* the pipes drink from one bag of air */
    if(modal&&s->active){
        /* Equal and opposite transfer between neighbouring velocity states. */
        for(unsigned i=1;i<3;i++){
            bg_player *a=&s->player[i-1],*b=&s->player[i];
            int32_t give=32+s->link/8+(pick?w->exchange/16:0);
            /* What lies further apart in pitch hands over less. */
            const int32_t apart=(int32_t)(mag((int32_t)(b->step-a->step))/(int32_t)(a->step/8u+1u));
            give=give*8/(8+lim(apart,0,64));
            const int32_t t=bg_scale(a->x-b->x,give);
            a->x-=t;b->x+=t;
        }
    }
    if(!s->active)bg_wipe(s,sizeof *s);
}
/* 48 kHz. The preceding player bends the next player's phase. The lead
 * supplies both the first excitation and the shared amplitude envelope. */
static BG_COMPACT void section_tick(bg_wind *w,int32_t wide[2]){
    bg_section *s=&w->section;
    if(w->odd){
        int32_t drive=lim(wide[0],-32767,32767),l=0,r=0;
        for(unsigned i=0;i<3;i++){
            bg_player *p=&s->player[i];
            int32_t sample;
            if(modal_section(w->model)){
                const int32_t x=bg_scale(p->x,p->cosine)-bg_scale(p->y,p->sine);
                const int32_t y=bg_scale(p->y,p->cosine)+bg_scale(p->x,p->sine);
                p->x=x-x/(16384>>(int)i);
                p->y=y-y/(16384>>(int)i);
                sample=p->y/256;
                if(w->model==BG_MANDOLIN)sample=bg_scale(sample,p->beat);
            }else{
                if(!p->level)continue;
                p->phase+=p->step;
                const uint32_t phase=p->phase+((uint32_t)bg_scale(drive,s->link)<<15);
                const int32_t wave=bg_sine_q15(phase);
                if(w->model==BG_FLUGELHORN){
                    /* Lips that swing by themselves, each on its own breath. The one before
                     * pulls them along: the harder they blow, the closer they lock. */
                    bg_lip lip={p->x,p->y,0,0,0};
                    bg_lip_set(&lip,p->step,6000+p->impulse/2,(s->link+p->impulse)/9);
                    const int32_t swing=bg_lip_tick(&lip,drive);p->x=lip.x;p->y=lip.v;
                    drive=swing+bg_scale(bg_scale(swing,swing)-13000,s->colour);
                }else if(w->model==BG_PANFLUTE){
                    p->noise=p->noise*1664525u+1013904223u;
                    p->x+=((int32_t)(p->noise>>16)-32768-p->x)/4;
                    const int32_t jet=bg_scale(p->x,s->colour*2);
                    drive=wave+jet+bg_scale(bg_sine_q15(phase*2u),lim((bg_scale(p->impulse,s->share)-20500-(int32_t)i*1300)*3,0,16000)); /* the long one jumps up first */
                }else{
                    /* A bowed course builds strain until it slips. */
                    const int32_t ramp=(int32_t)(phase>>16)-32768;
                    const int32_t edge=ramp-bg_blep(phase,p->step);
                    const int32_t friction=bg_scale(edge,s->colour);
                    p->x+=(bg_scale(friction,p->cosine)-p->x)/3;
                    drive=wave+p->x;
                }
                drive=lim(drive,-32767,32767);
                sample=bg_scale(drive,p->level);
            }
            l+=i==1?sample/3:sample;
            r+=i==0?sample/3:sample;
        }
        s->next[0]=l;s->next[1]=r;
    }
    for(unsigned c=0;c<2;c++){
        s->out[c]+=(s->next[c]-s->out[c])/2;
        wide[c]+=bg_scale(s->out[c]-wide[c]/2,s->mix);
    }
}
static void articulate(bg_wind *w,int32_t goal[BG_MODS]){
    if(!w->contact&&!w->residue)return;
    const articulation *a=&gestures[w->model];
    /* The difference of two decays peaks after contact. A second strike
     * adds to the residual response without restarting the resonators. */
    const int32_t edge=w->contact,body=w->residue-edge;
    goal[a->contact]=lim(goal[a->contact]+mul(edge,a->edge),-32767,32767);
    goal[a->body]=lim(goal[a->body]+mul(body,a->bloom),-32767,32767);
    w->contact-=(edge+((1<<a->fast)-1))>>a->fast;
    w->residue-=(w->residue+((1<<a->slow)-1))>>a->slow;
}
/* Half rate; every 32 steps: move the macros and retune only what changed. */
static void panel_tick(bg_wind *w){
    w->flutter_phase+=(uint32_t)((UINT32_MAX/(w->rate/2u))*(w->mod[FLUTTER]>0?23u:5u));
    if(w->panel_count){--w->panel_count;return;}
    w->panel_count=31;w->sync_goal=w->panel.sync?exp2_q12(lim(w->panel.sync,-20480,20480))<<8:1<<20;
    w->envelope-=w->envelope>>8;sources_step(w);
    interact(w);conduct(w);
    strain(w,0);live(w);
    int32_t goal[BG_MODS];macro_goals(w,goal);
    if(w->exchange){
        if(w->model==BG_SITAR)goal[BUZZ]=lim(goal[BUZZ]+w->exchange,-32767,32767);
        if(w->model==BG_MANDOLIN||w->model==BG_GRAVITY_HARP)
            goal[SPREAD]=lim(goal[SPREAD]+(w->model==BG_MANDOLIN?w->exchange/2:-w->exchange),-32767,32767);
        if(w->model==BG_RECORDER||w->model==BG_PANFLUTE)
            goal[NOISE]=lim(goal[NOISE]+w->exchange,-32767,32767);
    }
    respond(w,goal);overtone(w,goal);
    articulate(w,goal);
    /* Time constants in 1/1500 s ticks. Keep the offline path identical. */
    static const uint8_t pipe[16]={5,12,8,22,4,70,42,82,96,55,9,4,18,60,14,4};
    static const uint8_t solid[16]={12,75,15,4,6,3,12,64,100,24,40,44,9,16,16,16};
    const int32_t legacy=w->panel.alive?0:8+lim(bg_wind_knob_value(w,BG_KNOB_MORPH),0,32767)/800;
    for(unsigned i=0;i<BG_MODS;++i){
        const int32_t slow=legacy?legacy:i>=16?24:is_solid(w)?solid[i]:
            (w->model==BG_TUBA&&i==SIZE?35:i==SPREAD&&section_for(w->model)?60:
             i==BUZZ&&presets[w->model].exciter==BOW?27:pipe[i]);
        const int32_t d=goal[i]-w->mod[i];
        /* Too small to hear, unless it is the last step home. */
        if(!d||(goal[i]&&d<48&&d>-48))continue;
        const int32_t slew=legacy?400:slow<8?2400:slow<16?1000:400;
        w->mod[i]=(int16_t)(w->mod[i]+lim(d/slow?d/slow:d,-slew,slew));w->todo|=UINT32_C(1)<<i;
    }
    int16_t amounts[BG_W_COUNT];for(unsigned i=0;i<BG_W_COUNT;++i)amounts[i]=w->thrift>2u?0:w->mod[W_FEED+i];
    /* What was let go must die: nothing goes back into a string or a skin then. */
    if(!w->gate&&bg_wind_struck(w->model))amounts[BG_W_BACK]=0;
    bg_warp_set(&w->warp,worlds[w->model].kind,worlds[w->model].stretch,worlds[w->model].ratio,w->step*2u,amounts,&gills[w->model],bg_wind_knob_value(w,gills[w->model].knob));
    const bg_crease *const crease=&creases[w->model];
    if(crease->kind){
        const int32_t x=bg_wind_knob_value(w,crease->knob),far=w->thrift>1u?0:x<0?mul(-x,crease->left):mul(x,crease->right);
        if(crease->inside)bg_warp_fold(&w->warp,crease,far);else bg_fold_set(&w->own.fold,far);
    }
    if(crosses[w->model].ratio){ /* FM opens it to the right and closes it to the left */
        const int32_t rest=crosses[w->model].depth,x=bg_wind_knob_value(w,BG_KNOB_BITE);
        w->cross_depth=rest+mul(x,rest);
    }
    if(w->open.count){ /* the first to go when time runs short */
        const open_set *o=open_strings(w->model);const int32_t x=bg_wind_knob_value(w,o->knob);
        w->open.goal=w->thrift?0:x<0?o->rest+mul(x,o->rest):o->rest+mul(x,o->full-o->rest);
    }
    const source *with;const int32_t let=partner(w,&with);
    if(with)bg_twist_set(&w->twist,with->kind-PARTNER,w->thrift>1u?0:(let<0?-let:let)*(with->kind==NOISE_SRC?tempers[w->model].air:100)/100,(let<0?with->b:with->a)|(with->kind==OSC_SRC&&let<0?BG_T_SQUARE:0u),w->step);
    /* The expensive consequences take turns, so no block has to pay for all. */
    w->beat=(uint8_t)!w->beat;
    if(w->beat)bonds_set(w);
    settle(w);
    const uint32_t moved_now=w->todo;
    if(is_solid(w)){
        /* Air, wires, click and room are read directly by the grid. */
        const uint32_t direct=(1u<<BG_S_AIR)|(1u<<BG_S_WIRES)|(1u<<BG_S_CLICK)|(1u<<BG_S_ROOM);
        w->todo&=~direct;
        if(w->beat&&(moved_now&0xffffu&~direct)){(void)bg_solid_tune(&w->solid,w->pitch_millihz,w->mod);w->todo=0;}
        return;
    }
    if(w->beat){
        if(moved_now&((1u<<SIZE)|(1u<<FOCUS)))body_tune(w);
        if(moved_now&((1u<<SPREAD)|(1u<<W_GEOM)))(void)couple(w,32768u,spread_of(w),64u);
        w->todo&=~((1u<<SIZE)|(1u<<FOCUS)|(1u<<SPREAD));
        return;
    }
    w->todo&=(1u<<SIZE)|(1u<<FOCUS)|(1u<<SPREAD);
    if(!w->glide.total&&(moved_now&((1u<<RING)|(1u<<STIFF)|(1u<<DETUNE)|(1u<<ALLOY)|(1u<<POINT)|(1u<<W_GEOM)))){
        bg_wind_tuning t;
        if(tuning(w,w->pitch_millihz,&t))apply_tuning(w,&t);
    }
}
static int16_t ceiling(int32_t x){
    if(x<=12000&&x>=-12000)return (int16_t)x;
    const int32_t v=lim(x,-4000000,4000000),over=(v<0?-v:v)-12000;
    const int32_t bent=12000+bent_into(over,4300);
    return (int16_t)(v<0?-bent:bent);
}
static void model_tick(bg_wind *w,int32_t wide[2]);
bg_frame bg_wind_tick(bg_wind *w){
    int32_t wide[2];
    w->odd^=1u;
    model_tick(w,wide);
    if(w->odd)w->gain+=(w->gain_goal-w->gain)/64+(w->gain_goal>w->gain)-(w->gain_goal<w->gain);
    if(is_solid(w))for(unsigned c=0;c<2u;++c){wide[c]=lim(bg_hi(wide[c]*128,w->gain*8192),-4000000,4000000);}
    else{const int32_t g=w->gain*32;wide[0]=bg_hi(wide[0]*32768,g);wide[1]=bg_hi(wide[1]*32768,g);} /* 16 bits in */
    if(is_solid(w)&&w->knots.running&&w->odd){
        const bg_solid *s=&w->solid;
        bonds_tick(w,s->v[s->pick[0]]/64,s->v[s->pick[1]]/64,s->v[s->pick[2]]/64,wide[0]);
        for(unsigned i=0;i<3u;++i)w->solid.poke[i]=w->bus[i];
    }
    if(w->front){if(w->own.fold.running&&!own_string(w->model))bg_fold_tick(&w->own.fold,w->step,wide);}
    else if(crosses[w->model].ratio)bg_cross_tick(&w->own.cross,w->step,crosses[w->model].ratio,w->cross_depth,wide);
    if(w->link_depth){
        w->link_phase+=w->link_step;
        const int32_t side=bg_scale(w->link_depth,bg_sine_q15(w->link_phase));
        for(unsigned c=0;c<2;++c)wide[c]+=bg_scale(wide[c],side);
    }
    bg_twist_tick(&w->twist,wide);
    bg_warp_tick(&w->warp,wide,!is_solid(w)&&(w->model<BG_WIND_MODELS||presets[w->model].exciter==BOW)?w->breath_q8/600:0);
    if(w->panel_on&&w->odd){ /* the model hears itself */
        const int32_t x=lim(wide[0],-32767,32767)/4,step=x-w->last_out;w->last_out=x;
        w->sum_level+=x<0?-x:x;w->sum_edge+=step<0?-step:step;
        if(w->woken){
            const int32_t low=w->under[0]+=(x-w->under[0])/16,most=w->under[1]+=(x-w->under[1])/3;
            w->band[0]+=mag(low);w->band[1]+=mag(most-low);w->band[2]+=mag(x-most);
        }
    }
    if(w->open.count&&(w->open.goal|w->open.depth>>5))bg_sympathy_tick(&w->open,wide);
    if(w->section.active)section_tick(w,wide);
    if(w->space)bg_space_tick(w->space,wide); /* before the one ceiling */
    return (bg_frame){ceiling(wide[0]),ceiling(wide[1])};
}
static void model_tick(bg_wind *w,int32_t wide[2]){
    if(w->glide.total)glide_tick(w);
    /* Smooth timbre continuously (~2.7 ms), not the pluck event. */
    if(w->panel_on&&w->odd)panel_tick(w);
    if(is_solid(w)){
        if(w->gate&&(!w->string_gate||w->pluck_pending)){sources_begin(w);if(w->model==BG_STEEL_SHEET)w->strike=w->pressure;bg_solid_strike(&w->solid,w->pressure,w->mod);}
        w->solid.over=(int16_t)(w->panel_on?past(w):0);
        w->string_gate=w->solid.gate=w->gate;w->pluck_pending=0;w->phase+=w->step;
        w->solid.push=w->warp.returned;
        bg_solid_tick(&w->solid,w->mod,wide); /* two pickup points */
        return;
    }
    const int32_t diff=tone(w)*256-w->color_q8;
    if(diff&&w->odd)w->color_q8+=diff/128+(diff>0?1:-1);
    const bg_frame f=w->model<BG_WIND_MODELS?pipe_tick(w):string_tick(w);
    wide[0]=f.out1;wide[1]=f.out2;
}
