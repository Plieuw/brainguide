/* SPDX-License-Identifier: GPL-3.0-only
 * Compact original, driven digital waveguides. Shared delay lines for pipe and string families; optional coupled resonator.
 * These are deliberately reduced models, not measured acoustic instruments. */
#include "wind.h"
#define Q 32768
enum { LIP, REED, JET, LIP_REED, JET_REED, PLUCK, BOW, MALLET };
/* Exciter, bore closure, second bore, loop loss, reflection, drive, lip/jet
 * nonlinearity, turbulence, bell radiation, cross-coupling, second length ratio.
 * All gains Q15, ratio Q12. Closed bore uses an inverted half-period return. */
static const bg_wind_preset presets[BG_MODEL_COUNT] = {
 /* name              mHz  type closed second loss  refl  drive pulse noise rad  couple ratio */
 {"Trumpet",          233082,LIP,  0,0, 4200,27800,11500,25500, 380,18500,   0,4096,8,9,32767},
 {"Trombone",         116541,LIP,  0,0, 6800,28600, 8500,20200, 450,11000,   0,4096,10,10,32767},
 {"Flugelhorn",        174614,LIP,  0,0,13500,28200,10100,12200, 640, 4500,   0,4096,10,10,32767},
 {"Tuba",               58270,LIP,  0,0,15100,28900, 9600, 8500, 580, 3200,   0,4096,10,11,32767},
 {"Recorder flute",   523251,JET,  0,0, 6000,27600,10500,16500, 850, 3000,   0,4096,7,9,24000},
 {"Panflute",         392000,JET,  1,0,12500,28000, 9200, 9200,5200, 1800,   0,4096,9,10,32767},
 {"Clarinet",         220000,REED, 1,0, 3600,28500, 9700,24000, 400, 6500,   0,4096,8,9,32767},
 {"Transverse flute", 440000,JET,  0,0, 7600,28300, 8500, 6500,3000, 2100,   0,4096,9,10,32767},
 {"Brass Reed",       164814,LIP_REED,1,1,8500,26900,9800,22000,950,11000,3200,6144,10,10,32767},
 {"Breath Prism",     261626,JET_REED,0,1,5600,26600,9800,16000,2200,8000,4000,3072,9,11,32767},
 /* The string family uses a positive travelling-wave return, not pipe closure. */
 {"Guitar",           196000,PLUCK,0,0, 5200,32520,28000,  0,4500, 3200,   0,4096,7,10,32767},
 {"Violin",           440000,BOW,  0,0, 3800,29900, 3850,20500,600,15000,   0,4096,8,10,32767},
 {"Cello",            130813,BOW,  0,0, 9000,30300, 3800,18500,500, 4500,   0,4096,9,11,32767},
 {"Contrabass",        82407,BOW,  0,0,14000,30200, 4100,16000,450, 1800,   0,4096,10,11,32767},
 {"Sitar",            220000,PLUCK,0,1, 3000,32450,27000,  0,2500, 8000, 200,2731,7,10,32767},
 {"Mandolin",         391995,PLUCK,0,1, 3800,32350,27000,  0,6000, 8500, 320,4100,7,10,32767},
 {"Viola",            261626,BOW,  0,0, 6900,30100, 3900,19000,500, 7000,   0,4096,9,10,32767},
 {"Hollywood Boombass",55000,PLUCK,0,1,10500,31600,27500,  0,1800, 1200, 600,8192,8,11,32767},
 /* A struck metal bowl: inharmonic, slowly beating modes over its air cavity. */
 {"Singing Bowl",     196000,MALLET,1,0,12000,25000,30000, 0,2600,    0,   0,4096,7,10,32767},
 {"Gravity Harp",     146832,PLUCK,0,1, 4600,32250,28000,  0,3300, 4700, 700,6144,7,11,32767}
};
/* Pluck point, resonant body response and bridge nonlinearity.
 * Fractions Q15. Two extra single-pole bands shape the instrument radiation. */
typedef struct {int16_t pluck_pos, body_a, body_b, body_mix, buzz, second_mix, second_drive;} string_profile;
static const string_profile strings[BG_STRING_MODELS]={
    { 7600,  1800,  8200, 13000,     0,    0,    0}, /* guitar */
    { 5000,  2500, 11500,  7500,     0,    0,    0}, /* violin */
    { 7000,  1100,  6200, 14500,     0,    0,    0}, /* cello */
    { 9000,   650,  3700, 20500,     0,    0,    0}, /* contrabass */
    { 4700,  2700, 12500,  8000, 15500, 9500, 8000}, /* sitar */
    { 5000,  3400, 14500,  5800,     0,14500,26000}, /* mandolin */
    { 6500,  1600,  8500, 11000,     0,    0,    0}, /* viola */
    { 8500,   390,  2400, 21500,  2500,16500,26500}, /* cinematic sub */
    { 8000,  1800,  8200,     0,     0,    0,    0}, /* singing bowl */
    { 11000,  1100,  6200, 15000,  6500,14000,24000}  /* gravity harp */
};
static int32_t clip(int32_t v,int32_t lo,int32_t hi) {return v<lo?lo:v>hi?hi:v;}
static int16_t sample(int32_t v) {return (int16_t)clip(v,-32767,32767);}
static int32_t mul(int32_t a,int32_t b) {return (a*b)/Q;}
static int32_t mix(int32_t a,int32_t b,int32_t t) {return a+mul(b-a,t);}
/* Everything a knob can reach, as signed amounts around the plain instrument. */
enum { PD, COLOR, NOISE, COMB, POINT, RING, STIFF, SIZE, FOCUS, SPREAD, BUZZ, ATTACK, DETUNE, ALLOY, FLUTTER, CHIFF };
typedef struct {uint8_t target;int8_t low,high;} route;    /* percent at each end */
typedef struct {const char *name;route to[3];} macro;
/* For winds ALLOY is a hummed second voice and BUZZ a rattling bell. */
static const macro macros[BG_ALL_MODELS][BG_KNOBS]={
 /* trumpet */ {{"Mute",{{SIZE,70,-70},{COMB,-20,70},{FOCUS,-40,70}}},{"Lip",{{COLOR,-100,100},{ATTACK,40,-50},{SIZE,0,-40}}},{"Growl",{{FLUTTER,-70,90},{NOISE,0,35}}},{"Blare",{{PD,-100,60},{COMB,0,60},{FOCUS,0,50}}}},
 /* trombone */ {{"Bell",{{SIZE,100,-100}}},{"Lip",{{COLOR,-100,100},{CHIFF,-60,60}}},{"Plunger",{{FOCUS,70,100},{SIZE,100,-60},{COMB,-40,60}}},{"Rasp",{{PD,-80,30},{BUZZ,0,100}}}},
 /* flugelhorn */ {{"Velvet",{{FOCUS,100,-100},{SIZE,80,-100},{COMB,-40,80}}},{"Air",{{NOISE,-100,70},{COLOR,-100,60}}},{"Bloom",{{ATTACK,-80,100},{CHIFF,60,-100},{RING,-40,60}}},{"Duet",{{PD,-100,20},{ALLOY,0,100}}}},
 /* tuba */ {{"Bore",{{SIZE,-100,100},{RING,-50,60}}},{"Lip",{{COLOR,-100,100},{ATTACK,-50,50}}},{"Pedal",{{ALLOY,0,-100},{FOCUS,-70,60},{RING,-60,60}}},{"Blat",{{PD,-100,40},{FLUTTER,0,60},{BUZZ,0,50}}}},
 /* recorder */ {{"Window",{{POINT,-90,60},{COMB,100,-80},{SIZE,80,-30}}},{"Breath",{{NOISE,-100,60},{COLOR,-70,70}}},{"Chiff",{{CHIFF,-100,100},{ATTACK,100,-80},{COMB,0,60}}},{"Split",{{PD,-80,100},{RING,-40,70}}}},
 /* panflute */ {{"Pipe",{{SIZE,100,-90},{RING,-60,90},{FOCUS,60,40}}},{"Air",{{NOISE,-100,100},{COLOR,-100,60},{COMB,-40,0}}},{"Puff",{{ATTACK,90,-90},{CHIFF,-100,100},{FOCUS,0,100}}},{"Hollow",{{PD,0,100},{COMB,-100,60}}}},
 /* clarinet */ {{"Register",{{COMB,-90,90},{POINT,-50,90}}},{"Reed",{{COLOR,-100,100},{SIZE,30,-40},{NOISE,-40,60}}},{"Flutter",{{FLUTTER,-90,90},{SIZE,-30,30}}},{"Squawk",{{PD,-100,40},{BUZZ,0,80},{SIZE,0,-70}}}},
 /* transverse flute */ {{"Embouchure",{{POINT,-100,40},{COMB,100,-90},{SIZE,80,0}}},{"Air",{{NOISE,-100,80},{COLOR,-100,70},{FOCUS,-60,0}}},{"Tongue",{{FLUTTER,-100,100},{CHIFF,-60,60}}},{"Sing",{{PD,-100,30},{ALLOY,0,90}}}},
 /* brass reed */ {{"Throat",{{SIZE,100,-80},{FOCUS,20,40}}},{"Reed",{{COLOR,-100,100},{NOISE,-50,30}}},{"Drone",{{SPREAD,-100,100},{RING,-70,90},{ATTACK,-40,80}}},{"Snarl",{{PD,-100,30},{COMB,-60,60}}}},
 /* breath prism */ {{"Vowel",{{SIZE,75,-75},{FOCUS,40,20}}},{"Whisper",{{NOISE,-100,100},{PD,0,-70},{FOCUS,-70,0}}},{"Choir",{{FLUTTER,40,-100},{SPREAD,-100,100},{DETUNE,0,60}}},{"Voice",{{PD,-60,40},{COLOR,-80,40},{BUZZ,0,50}}}},
 /* guitar */ {{"Wire",{{STIFF,-100,100},{COLOR,-100,30},{SIZE,30,-20}}},{"Pluck",{{POINT,90,-90},{COLOR,-60,70}}},{"Sustain",{{RING,-65,90}}},{"Fret",{{BUZZ,0,100},{SIZE,80,0},{CHIFF,-100,60}}}},
 /* violin */ {{"Body",{{SIZE,-90,100}}},{"Bow point",{{POINT,100,-90},{COLOR,-100,80},{COMB,-90,50}}},{"Rosin",{{NOISE,-100,100},{CHIFF,-100,100},{ATTACK,90,-70}}},{"Grit",{{BUZZ,0,100},{FOCUS,-90,0},{COLOR,-70,0}}}},
 /* cello */ {{"Body",{{SIZE,-100,55},{FOCUS,20,20}}},{"Ponticello",{{POINT,100,-100},{NOISE,-60,45},{COLOR,-100,100}}},{"Swell",{{ATTACK,-90,100},{FLUTTER,0,-80},{COMB,-60,40}}},{"Grit",{{BUZZ,0,100},{FOCUS,90,0},{COLOR,-90,0}}}},
 /* contrabass */ {{"Body",{{SIZE,-100,70},{RING,-50,60},{FOCUS,40,70}}},{"Bow point",{{POINT,100,-100},{COLOR,-100,100},{COMB,-90,60}}},{"Growl",{{FLUTTER,-80,90},{NOISE,-40,50}}},{"Rattle",{{BUZZ,0,100},{FOCUS,-100,40}}}},
 /* sitar */ {{"Sympathy",{{SPREAD,-100,100},{DETUNE,-60,60},{FOCUS,-50,100}}},{"Mizrab",{{POINT,90,-80},{COLOR,-70,80},{CHIFF,-80,60}}},{"Sustain",{{RING,-65,90}}},{"Jawari",{{BUZZ,-100,80},{STIFF,-60,60},{COLOR,-50,30}}}},
 /* mandolin */ {{"Courses",{{DETUNE,-60,100},{SPREAD,-100,100},{SIZE,40,-30}}},{"Pick",{{POINT,80,-90},{CHIFF,-100,80},{COLOR,-60,60}}},{"Sustain",{{RING,-65,90}}},{"Metal",{{STIFF,-100,100},{SIZE,30,-50}}}},
 /* viola */ {{"Wood",{{FOCUS,-100,90},{SIZE,40,-50}}},{"Bow point",{{POINT,100,-90},{COLOR,-100,80}}},{"Halo",{{COMB,-90,90},{RING,-60,100},{FLUTTER,0,-80}}},{"Husk",{{NOISE,-100,80},{SIZE,80,0},{BUZZ,0,40}}}},
 /* boombass */ {{"Mass",{{STIFF,-100,65},{SIZE,-70,60}}},{"Hammer",{{COLOR,-100,100},{CHIFF,-100,100},{POINT,50,-90}}},{"Decay",{{RING,-65,80}}},{"Rumble",{{BUZZ,-100,100},{SIZE,-100,50},{FOCUS,80,-40}}}},
 /* singing bowl */ {{"Alloy",{{ALLOY,-100,100}}},{"Mallet",{{COLOR,-100,100},{CHIFF,-100,100}}},{"Ring",{{RING,-65,60}}},{"Beat",{{DETUNE,-100,100}}}},
 /* gravity harp */ {{"Gravity",{{STIFF,-100,100},{SIZE,-60,60}}},{"Pluck",{{POINT,60,-90},{COLOR,-90,60}}},{"Sustain",{{RING,-65,70}}},{"Shimmer",{{DETUNE,-90,90},{SPREAD,-100,100},{FOCUS,-60,100}}}},
 /* kick */ {{"Depth",{{BG_S_SHELL,-80,100},{BG_S_ROOM,-40,60}}},{"Beater",{{BG_S_HARD,-100,100},{BG_S_CLICK,-100,100}}},{"Decay",{{BG_S_RING,-90,100}}},{"Punch",{{BG_S_GLIDE,-100,100},{BG_S_AIR,0,30}}}},
 /* snare */ {{"Drum",{{BG_S_SHELL,-80,80},{BG_S_WHERE,-60,60}}},{"Stick",{{BG_S_HARD,-100,100},{BG_S_CLICK,-100,60},{BG_S_BRIGHT,-60,60}}},{"Ring",{{BG_S_RING,-80,90}}},{"Wires",{{BG_S_WIRES,-100,100}}}},
 /* tom */ {{"Shell",{{BG_S_SHELL,-90,90},{BG_S_ROOM,-60,90}}},{"Mallet",{{BG_S_HARD,-80,100},{BG_S_WHERE,-50,100}}},{"Ring",{{BG_S_RING,-90,90}}},{"Bend",{{BG_S_GLIDE,-100,100}}}},
 /* tabla */ {{"Paste",{{BG_S_LOAD,100,-100}}},{"Finger",{{BG_S_WHERE,-80,80},{BG_S_HARD,-90,90}}},{"Ring",{{BG_S_RING,-90,80}}},{"Palm",{{BG_S_GLIDE,-100,100},{BG_S_BRIGHT,-50,30}}}},
 /* crash */ {{"Alloy",{{BG_S_BRIGHT,-100,80},{BG_S_AIR,-80,40}}},{"Stick",{{BG_S_HARD,-100,80},{BG_S_WHERE,-100,20}}},{"Swell",{{BG_S_RING,-90,30},{BG_S_ROLL,0,100}}},{"Sizzle",{{BG_S_GLIDE,-100,60},{BG_S_WIRES,0,80}}}},
 /* ride */ {{"Bell",{{BG_S_ROOM,-100,100},{BG_S_SHELL,60,-40}}},{"Stick",{{BG_S_HARD,-100,80},{BG_S_CLICK,-100,60}}},{"Ring",{{BG_S_RING,-100,40},{BG_S_BRIGHT,-60,20}}},{"Rivets",{{BG_S_WIRES,0,100},{BG_S_GLIDE,-100,60}}}},
 /* tam tam */ {{"Bronze",{{BG_S_BRIGHT,-90,100},{BG_S_AIR,-60,80},{BG_S_HARD,0,60}}},{"Mallet",{{BG_S_HARD,-60,100},{BG_S_WHERE,-40,90}}},{"Swell",{{BG_S_RING,-90,20},{BG_S_ROLL,0,90}}},{"Crawl",{{BG_S_GLIDE,-100,100}}}},
 /* steel sheet */ {{"Flex",{{BG_S_GLIDE,-100,100}}},{"Hand",{{BG_S_HARD,-60,100},{BG_S_WHERE,-80,30}}},{"Thunder",{{BG_S_RING,-80,30},{BG_S_ROLL,0,100}}},{"Rattle",{{BG_S_WIRES,0,100},{BG_S_SHELL,50,-50}}}},
 /* anvil */ {{"Block",{{BG_S_SHELL,-90,90},{BG_S_ROOM,-80,90}}},{"Hammer",{{BG_S_HARD,-100,80},{BG_S_CLICK,-100,60}}},{"Ring",{{BG_S_RING,-90,80},{BG_S_BRIGHT,-80,60}}},{"Chain",{{BG_S_WIRES,0,100},{BG_S_WHERE,-90,0}}}},
 /* coil */ {{"Winding",{{BG_S_STIFF,-100,100}}},{"Pluck",{{BG_S_WHERE,-90,20},{BG_S_HARD,-90,90}}},{"Sway",{{BG_S_RING,-90,60},{BG_S_ROLL,0,60}}},{"Slap",{{BG_S_WIRES,0,100},{BG_S_GLIDE,-100,60}}}}
};
const char *bg_wind_knob_name(unsigned model,unsigned knob){
    return model<BG_ALL_MODELS&&knob<BG_KNOBS?macros[model][knob].name:0;
}
void bg_panel_center(bg_panel *p){
    for(unsigned i=0;i<BG_KNOBS;++i){p->knob[i]=i==BG_KNOB_BITE?0:16384;p->cv[i]=0;}
    p->timbre_amount=p->morph_amount=0;p->patched=0;p->level=23500;
}
/* 2^x for |x| < 8, both Q12; within 0.3%. */
static int32_t exp2_q12(int32_t x){
    int32_t whole=(x+32768)/4096-8,f=x-whole*4096;
    const int32_t y=4096+((f*(2687+((1409*f)>>12)))>>12);
    return whole>=0?y<<whole:y>>-whole;
}
static int32_t amount(const bg_wind *w,unsigned mod,int32_t scale){return mul(w->mod[mod],scale);}
static uint16_t spread_of(const bg_wind *w){return (uint16_t)clip(16384+amount(w,SPREAD,16384),0,32767);}
/* Solids only have a name and a pitch here; their physics is in dsp/solid.c. */
#define SOLID_INFO(n,p) {n,p,PLUCK,0,0,0,0,0,0,0,0,0,4096,7,10,32767}
static const bg_wind_preset solid_info[BG_SOLID_MODELS]={
    SOLID_INFO("Kick",52000),SOLID_INFO("Snare",185000),SOLID_INFO("Tom",110000),SOLID_INFO("Tabla",146832),SOLID_INFO("Crash",98000),
    SOLID_INFO("Ride",103826),SOLID_INFO("Tam tam",62000),SOLID_INFO("Steel Sheet",123000),SOLID_INFO("Anvil",392000),SOLID_INFO("Coil",98000)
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
    {{3072,2048,0},{ 1800,  900,0},28200,4400}, /* tuba */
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
 {29500,-9000, 9000, 6500, 2200, 9, 9000,2351,{{1150,700,22000},{2300,1100,26000},{3600,1800,17000},{480,500,9000}}}, /* trumpet */
 {27000,-9000, 7000, 8200, 1800,10,11000,2437,{{520,260,26000},{1050,500,22000},{1900,900,14000},{240,180,12000}}}, /* trombone */
 { 9000,-4000, 3000,10000, 3000,11,19000,1368,{{400,240,24000},{760,420,14000},{1500,900,5000},{0,0,0}}}, /* flugelhorn */
 {26500,-9000, 6000, 7000, 1600,11,11000,1952,{{115,80,20000},{235,130,26000},{430,240,20000},{800,500,9000}}}, /* tuba */
 /* Air jets: open pipes keep their octave, stopped pipes only odd partials. */
 {15000,12000,-7000,14500,15000,10,24000,1892,{{1100,900,8000},{2700,900,9000},{4800,1600,12000},{620,400,6000}}}, /* recorder */
 { 4000, 9000,    0, 8000,30000,11,22000,1680,{{900,700,7000},{2100,1500,15000},{4200,3000,15000},{0,0,0}}}, /* panflute */
 {24000,-6000, 2500, 5000, 1000, 9,12000,1802,{{1500,600,24000},{3100,1200,18000},{380,300,16000},{0,0,0}}}, /* clarinet */
 {21000, 6000,-9000,16384, 9000,10,18000,1808,{{750,500,16000},{1500,900,12000},{6000,3500,14000},{0,0,0}}}, /* transverse flute */
 {29000,-3000,12000, 4000, 3000, 9, 3000,8756,{{980,520,24000},{2850,600,30000},{620,400,14000},{4200,900,12000}}}, /* brass reed: nasal shawm */
 {27000, 4000,    0, 8000, 9000,12, 1500,15196,{{690,110,30000},{1180,130,26000},{2600,200,20000},{3400,280,14000}}}, /* breath prism: sung vowel */
 /* Strings: air mode, wood modes and a broad upper hill per body size. */
 {    0,    0, 9000, 7300,14000, 7,16000,2878,{{105,28,22000},{205,40,24000},{410,90,15000},{2300,1800,18000}}}, /* guitar */
 {    0,    0,17000, 3900, 9000,11, 7000,5199,{{280,60,26000},{460,70,30000},{560,80,26000},{2600,1500,25000}}}, /* violin */
 {    0,    0,15000, 4200, 8000,12, 9000,9184,{{98,30,24000},{175,40,28000},{225,60,24000},{1500,900,14000}}}, /* cello */
 {    0,    0,11000, 6000, 7000,12,12000,5894,{{62,24,24000},{102,34,28000},{165,60,20000},{650,500,12000}}}, /* contrabass */
 {    0,    0,14000, 3000,16000, 6, 9000,8676,{{140,60,12000},{520,140,18000},{1300,400,26000},{3600,1600,28000}}}, /* sitar */
 {    0,    0,12000, 4100,18000, 6,11000,8288,{{210,60,14000},{480,90,22000},{980,220,26000},{3000,1500,26000}}}, /* mandolin */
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
    const int32_t ring=exp2_q12(amount(w,RING,16384)),stretch=4096+amount(w,ALLOY,2200),split=4096+(w->mod[DETUNE]>0?amount(w,DETUNE,28000):amount(w,DETUNE,4096));
    for(unsigned i=0;i<BG_VOICE_MODES;++i){
        /* Smaller, higher bowls ring for less time. */
        uint32_t t=(uint32_t)((uint64_t)bowl_t60[i]*416000u/(pitch+220000u));
        t=(uint32_t)clip((int32_t)(((int64_t)t*ring)>>12),40,60000);
        /* The first mode stays the note; alloy moves the others, beat the pairs. */
        const unsigned base=i==1||i==3?i-1u:i;
        const uint32_t ratio=(uint32_t)(4096+((bowl_ratio[base]-4096)*stretch>>12)+((bowl_ratio[i]-bowl_ratio[base])*split>>12));
        bg_resonator_mode(&w->modes[w->bank][i],w->rate,(uint32_t)((uint64_t)pitch*ratio/4096u),t,MALLET_AREA);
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
       PEARWOOD, GRENADILLA, BAMBOO, GLASS, SPRUCE, CEDAR, MAPLE, GOURD, BIRCH };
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
 [GLASS]          ={"glass",           110,   0,  0,190,  0},
 [SPRUCE]         ={"spruce",          256,   0,  0,150,  0},
 [CEDAR]          ={"cedar",           256,   0,  0,240,  0},
 [MAPLE]          ={"maple",           256,   0,  0,120,  0},
 [GOURD]          ={"gourd",           256,   0,  0,360,  0},
 [BIRCH]          ={"birch",           256,   0,  0,210,  0},
};
/* String or bore, then body. Winds use one material for both. */
static const uint8_t made_of[BG_MODEL_COUNT][2]={
    {YELLOW_BRASS,YELLOW_BRASS},{NICKEL_SILVER,YELLOW_BRASS},{GOLD_BRASS,GOLD_BRASS},{NICKEL_SILVER,NICKEL_SILVER},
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
    return (int16_t)clip(presets[model].loss*(int32_t)wave_material(model)->damping/256,900,16384);
}
/* Loop loss per round trip for a ring time, Q15; higher notes ring shorter. */
static int32_t ring_loss(const bg_wind *w,const material *m,uint32_t pitch){
    const uint64_t t60=((uint64_t)m->t60_ms*660000u/(pitch+440000u)*(uint32_t)exp2_q12(amount(w,RING,16384)))>>12;
    return (int32_t)(UINT64_C(226354000000)/((t60?t60:1u)*pitch));
}
int32_t bg_wind_knob_value(const bg_wind *w,unsigned k){
    const bg_panel *p=&w->panel;
    if(k>=BG_KNOBS)return 0;
    int32_t x=k==BG_KNOB_BITE?p->knob[k]:clip(2*((int32_t)p->knob[k]-16384),-32767,32767);
    const int patched=(p->patched>>k)&1u;
    if(k==BG_KNOB_HARMONICS)x+=p->cv[k];
    else if(k==BG_KNOB_BITE){if(patched)x=2*mul(p->cv[k],p->knob[k]);}
    /* Twice over: one source can sweep from one end of the knob to the other. */
    else x+=2*mul(patched?p->cv[k]:w->envelope/256,k==BG_KNOB_TIMBRE?p->timbre_amount:p->morph_amount);
    return clip(x,-32767,32767);
}
/* Sum of all knob positions that reach one target, -32767..32767. */
static int32_t macro_goal(const bg_wind *w,unsigned target){
    int32_t sum=0;
    for(unsigned k=0;k<BG_KNOBS;++k){
        const macro *m=&macros[w->model][k];
        for(unsigned i=0;i<3u;++i)if(m->to[i].target==target&&(m->to[i].low||m->to[i].high)){
            const int32_t x=bg_wind_knob_value(w,k);
            sum+=x<0?-x*m->to[i].low/100:x*m->to[i].high/100;
        }
    }
    return clip(sum,-32767,32767);
}
static void body_tune(bg_wind *w){
    const voice_profile *v=&voices[w->model];
    const uint32_t size=(uint32_t)exp2_q12(-amount(w,SIZE,9216)),width=(uint32_t)exp2_q12(-amount(w,FOCUS,14336));
    for(unsigned i=0;i<BG_VOICE_BODY;++i)if(v->body[i].hz){
        const uint32_t hz=(uint32_t)clip((int32_t)(((uint64_t)v->body[i].hz*1000u*size)>>12),20000,14000000);
        const uint32_t bw=v->body[i].bandwidth*1000u*materials[made_of[w->model][1]].body/256u;
        bg_resonator_band(&w->body[i],w->rate,hz,(uint32_t)clip((int32_t)(((((uint64_t)bw*size)>>12)*width)>>12),4000,12000000));
    }
}
static void voice_select(bg_wind *w){
    w->envelope=0;w->flutter_phase=0;w->panel_count=0;
    for(unsigned i=0;i<BG_MODS;++i)w->mod[i]=w->panel_on?(int16_t)macro_goal(w,i):0;
    w->onset=0;w->loss=loop_loss(w->model);
    for(unsigned c=0;c<2;++c)for(unsigned i=0;i<2;++i)w->stiff_x[c][i]=w->stiff_y[c][i]=0;
    for(unsigned n=0;n<BG_STRING_NOTES;++n)for(unsigned i=0;i<BG_VOICE_MODES;++i)bg_resonator_clear(&w->modes[n][i]);
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)w->tail[n].courses=0;
    w->declick=0;w->bank=0;
    for(unsigned i=0;i<BG_VOICE_BODY;++i)bg_resonator_clear(&w->body[i]);
    body_tune(w);
}
static int32_t voice_body(bg_wind *w,const voice_profile *v,int32_t x){
    int32_t y=mul(x,v->direct);
    for(unsigned i=0;i<BG_VOICE_BODY;++i)
        if(v->body[i].hz)y+=mul(clip(bg_resonator_band_tick(&w->body[i],x),-32767,32767),v->body[i].gain);
    const int64_t made=(int64_t)y*v->level/4096;
    /* A note can land on a formant: bend smoothly toward full scale. */
    const int32_t m=(int32_t)(made>1000000?1000000:made<-1000000?-1000000:made);
    const int32_t over=(m<0?-m:m)-24000;
    if(over<=0)return m;
    const int32_t bent=24000+(int32_t)((int64_t)over*8000/(over+8000));
    return m<0?-bent:bent;
}
static int32_t roughness(const bg_wind *w,const bg_wind_preset *p){
    const int32_t base=p->noise+wave_material(w->model)->grain;
    return base+amount(w,NOISE,w->mod[NOISE]>0?30000:base);
}
static int32_t chiff_of(const bg_wind *w,const voice_profile *v){
    return clip(v->chiff+amount(w,CHIFF,w->mod[CHIFF]>0?28000:v->chiff),0,32767);
}
static int32_t comb_of(const bg_wind *w,const voice_profile *v){return clip(v->comb+amount(w,COMB,30000),-30000,30000);}
/* Flutter tongue near 23 Hz above centre, slow swell near 5 Hz below. Loudness
 * only: no knob but FREQ moves the pitch. */
static int32_t flutter(const bg_wind *w,int32_t breath){
    const int32_t d=w->mod[FLUTTER];
    if(!d)return breath;
    const int32_t depth=d<0?-d*2/3:d,dip=(bg_sine_q15(w->flutter_phase)+32767)/2;
    return breath-mul(mul(breath,depth),dip*7/8);
}
/* Singing into the horn: a second voice a fifth (above noon) or an octave below
 * the note opens and closes the lips. The played pitch stays. */
static int32_t hum(bg_wind *w,int32_t breath){
    const int32_t d=w->mod[ALLOY];
    if(!d)return breath;
    w->hum_phase+=d>0?(uint32_t)(((uint64_t)w->step*2u)/3u):w->step/2u;
    return breath-mul(mul(breath,d<0?-d:d),(bg_sine_q15(w->hum_phase)+32767)/2*7/8);
}
static int32_t attack_shift(const bg_wind *w,const bg_wind_preset *p){return clip(p->attack_shift+amount(w,ATTACK,6),4,14);}
/* Decaying articulation envelope, Q15. */
static int32_t voice_onset(bg_wind *w,const voice_profile *v){
    if(w->onset)w->onset-=(w->onset>>v->decay)+1;
    return w->onset/256;
}
/* Two-segment phase distortion of the sine. A smaller knee moves energy into
 * even and odd harmonics; it never gets shorter than three samples. */
static int32_t pd_sine(uint32_t phase,uint32_t step,int32_t depth){
    const uint32_t x=phase>>16;
    uint32_t knee=(uint32_t)(32768-clip(depth,0,31000));
    const uint32_t least=3u*(step>>16)+1u;
    if(knee<least)knee=least<32768u?least:32768u;
    const uint32_t bent=x<knee?x*32768u/knee:32768u+(x-knee)*32768u/(65536u-knee);
    return bg_sine_q15(bent<<16);
}
/* Bending both half cycles alike keeps the wave half-wave symmetric: only odd
 * harmonics, as a pipe closed at one end supports. */
static int32_t pd_odd(uint32_t phase,uint32_t step,int32_t depth){
    const uint32_t x=(phase>>16)&32767u;
    uint32_t knee=(uint32_t)(16384-clip(depth,0,31000)/2);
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
static uint64_t round_trip(uint32_t rate,uint32_t pitch,int closed,uint16_t ratio){
    uint64_t period=((uint64_t)rate*1000u<<16)/(pitch*(closed?2u:1u));
    return (period*ratio+2048u)>>12;
}
static uint32_t delay_for(uint64_t period,uint16_t capacity,int16_t loss){
    const uint32_t correction=(uint32_t)loss*2u;
    if(period>correction)period-=correction;
    if(period<(2u<<16))period=2u<<16;
    if(period>((uint32_t)(capacity-2u)<<16))period=(uint32_t)(capacity-2u)<<16;
    return (uint32_t)period;
}
static int layout(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];const vector_profile *v=&vectors[w->model];
    const unsigned primary=principals(p),count=primary+2u+(v->ratio[2]!=0);
    uint32_t sum=0;for(unsigned i=0;i<count;++i)sum+=ratio_for(p,v,i);
    /* Reserve guards, then distribute the same 4096 samples by maximum
     * round-trip ratio. Never allocate a second resonator arena. */
    uint32_t base=(BG_VECTOR_POOL_DEFAULT-5u*count)*4096u/sum;
    if(base>BG_WIND_CAPACITY-3u)base=BG_WIND_CAPACITY-3u;
    bg_vector_port_config cfg[BG_VECTOR_PORTS];
    bg_vector_edge_config edge[BG_VECTOR_EDGES];
    for(unsigned i=0;i<count;++i){
        const uint16_t r=ratio_for(p,v,i);
        const uint16_t cap=(uint16_t)((base*r+4095u)/4096u+4u);
        const uint64_t period=round_trip(w->rate,p->pitch_millihz,p->closed,r);
        if(period>((uint32_t)(cap-2u)<<16))return 0;
        cfg[i]=(bg_vector_port_config){cap,delay_for(period,cap,w->loss),
            (uint16_t)(i<primary?(uint16_t)p->reflection:v->gain-600u*(i-primary)),(uint16_t)w->loss};
        if(i)edge[i-1]=(bg_vector_edge_config){0,(uint8_t)i,angle_for(p,v,i)};
    }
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
    return w->mod[POINT]?clip((point*(exp2_q12(amount(w,POINT,12288))>>2))>>10,500,16384):point;
}
static int tuning(const bg_wind *w,uint32_t pitch,bg_wind_tuning *t){
    if(w->model>=BG_MODEL_COUNT||w->rate<32000u||w->rate>48000u||pitch<30000u||pitch>4000000u)return 0;
    const bg_wind_preset *p=&presets[w->model];
    const vector_profile *v=&vectors[w->model];
    for(unsigned i=0;i<w->mesh.count;++i){
        uint64_t period=round_trip(w->rate,pitch,p->closed,ratio_for(p,v,i));
        if(period>((uint32_t)(w->mesh.port[i].capacity-2u)<<16))return 0;
        /* Only the second course moves, up to about half a semitone. */
        if(p->secondary&&i==1u)period-=(uint64_t)((int64_t)(period>>12)*amount(w,DETUNE,240));
        if(i<2u)t->stiff[i]=0;
        const uint32_t base=wave_material(w->model)->stiffness;
        const uint32_t share=base?(uint32_t)clip((int32_t)base+amount(w,STIFF,w->mod[STIFF]>0?1000:(int32_t)base),1,1100):0;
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
        t->gain[0]=(int16_t)clip(32768-loss,23000,32740);
        t->gain[1]=(int16_t)clip(32768-(int32_t)(((uint64_t)loss*p->ratio_q12)>>12),22000,32740);
        const material *m=wave_material(w->model);
        if(m->t60_ms){
            /* The scattering network is contractive, so coupled courses need no
             * extra margin here. */
            /* A bowed note keeps a finger on the string: a third of the open ring. */
            const int32_t ring=ring_loss(w,m,pitch)*(p->exciter==BOW?3:1);
            t->ring[0]=(int16_t)clip(32768-ring,20000,32750);
            t->ring[1]=(int16_t)clip(32768-(int32_t)(((int64_t)ring*p->ratio_q12)>>12),20000,32750);
        }
        if(p->exciter==PLUCK){t->gain[0]=t->ring[0];t->gain[1]=t->ring[1];}
    }
    return 1;
}
/* Equal loudness for all models over seven octaves, C1 to C7: gain in eighths of
 * a decibel, from tools/level_models.py (ITU-R BS.1770 weighting, loudest 200
 * ms, all knobs at noon). The one ceiling comes after this. */
static const int8_t loudness[BG_ALL_MODELS][7]={
    { 120, 100,  68,  45,  21,  -4, -11},
    { 120,  73,  44,  13,  -5,  -5,   2},
    { 120,  81,  57,  31,  14,  23,  22},
    { 118,  53,  12,   0,  15,  34,  49},
    { 120,  88,  68,  58,  43,  32,  24},
    { 120,  83,  60,  51,  39,  17, -12},
    { 120,  92,  61,  36,  18,  21,   5},
    { 120,  90,  69,  57,  42,  32,  30},
    { 120, 107,  60,  23, -34, -70,  12},
    { 119, 119,  82,  43,   1,  13,  56},
    { 120, 120, 104, 113, 120, 120, 120},
    { 120, 120, 120,  91,  54,  35,  14},
    { 120, 100,  58,   8,   7,  19,  16},
    { 117,  60,  45,  29,  27,  44,  65},
    { 120, 100,  81, 105,  76, 100, 120},
    {  91,  91,  83,  79,  72,  71, 120},
    { 120, 120,  83,  44,   7,  -9,  37},
    { 113, 113, 107, 119, 120, 120, 120},
    { 103,  82,  74,  83, 103, 115, 110},
    { 120, 120, 102, 107, 119, 120, 120},
    { 107,  84, 111, 107, 120, 120, 120},
    { 102,  79,  93, 102, 120, 120, 120},
    {  67,  71,  78, 120, 120, 120, 120},
    {  53,  58,  82, 120, 120, 120, 120},
    {  22,   1,   1,   1,   1,   1,   1},
    {  48,  31,  31,  31,  31,  31,  31},
    {  61,  63,  63,  63,  63,  63,  63},
    {  33,  45,  45,  45,  45,  45,  45},
    {  23,  38,  46,  71,  81,  -5, 110},
    {  45,  35,  73,  73,  73,  73,  73},
};
static void level_for(bg_wind *w,uint32_t pitch){
    uint32_t octave=0,low=32703u;
    while(octave<6u&&pitch>=low*2u){low*=2u;++octave;}
    if(pitch<low)pitch=low;
    const int32_t f=octave==6u?0:(int32_t)(((uint64_t)(pitch-low)<<12)/low),a=loudness[w->model][octave],b=loudness[w->model][octave<6u?octave+1u:6u];
    /* 1/8 dB is 0.02076 octaves of gain; 85 in Q12. */
    w->gain_goal=exp2_q12((a*4096+(b-a)*f)/4096*85);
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
        if(n>32u)n=32u;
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
    /* Every 32 samples the reciprocal delay is recalculated, but all paths
     * interpolate sample by sample. Rounding error at endpoints is <32 LSBs. */
    if(--g->left==0){
        apply_tuning(w,&g->next);w->pitch_millihz=g->block_pitch;
        if(g->elapsed==g->total)g->total=0;
    }else{
        w->step=(uint32_t)((int32_t)w->step+g->delta[0]);
        for(unsigned i=0;i<w->mesh.count;++i)w->mesh.port[i].delay=(uint32_t)((int32_t)w->mesh.port[i].delay+g->delta[1+i]);
        w->string_tap_delay_q16=(uint32_t)((int32_t)w->string_tap_delay_q16+g->delta[1+BG_VECTOR_PORTS]);
        w->string_gain[0]=(int16_t)(w->string_gain[0]+g->delta[2+BG_VECTOR_PORTS]);
        w->string_gain[1]=(int16_t)(w->string_gain[1]+g->delta[3+BG_VECTOR_PORTS]);
    }
}
int bg_wind_select(bg_wind *w,unsigned m){
    if(m>=BG_ALL_MODELS||w->rate<32000u||w->rate>48000u)return 0;
    if(m>=BG_MODEL_COUNT){
        w->model=(uint8_t)m;w->envelope=0;w->panel_count=0;w->string_gate=0;w->pluck_pending=1;w->phase=0;
        for(unsigned i=0;i<BG_MODS;++i)w->mod[i]=w->panel_on?(int16_t)macro_goal(w,i):0;
        for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)w->tail[n].courses=0;
        bg_allpass_clear(&w->spatial);
        bg_solid_select(&w->solid,m-BG_MODEL_COUNT,w->rate,w->mod);
        (void)solid_pitch(w,bg_wind_info(m)->pitch_millihz);w->gain=w->gain_goal;
        return 1;
    }
    w->model=(uint8_t)m;w->color_q8=(int32_t)w->color*256;w->phase=0;w->breath_q8=0;w->exc_x=0;w->exc_y=0;w->dc_x=0;w->dc_y=0;w->previous_out=0;w->jet=0;
    w->body_low=0;w->body_mid=0;w->bridge_previous=0;for(unsigned c=0;c<2;++c){w->pluck_total[c]=0;w->pluck_remaining[c]=0;w->pluck_position[c]=0;}w->pluck_level=0;w->string_gate=0;w->pluck_pending=1;
    w->rng=UINT32_C(0xb61d2349)^(m*UINT32_C(0x9e3779b9));
    bg_allpass_clear(&w->spatial);
    voice_select(w);
    if(!layout(w)||!bg_wind_pitch(w,presets[m].pitch_millihz))return 0;
    w->gain=w->gain_goal;
    return !w->mod[SPREAD]||bg_wind_feedback(w,32768u,spread_of(w),0);
}
int bg_wind_init(bg_wind *w,uint32_t rate){
    bg_panel_center(&w->panel);w->panel_on=0;
    w->rate=rate;w->pressure=23500;w->color=16384;w->gate=1;
    if(rate<32000u||rate>48000u||!bg_allpass_init(&w->spatial,rate,BG_DEFAULT_PHASE_CORNER_MILLIHZ))return 0;
    return bg_wind_select(w,BG_TRUMPET);
}
/* Hand the ringing string to a Karplus-Strong loop, then start clean. */
static void release_string(bg_wind *w){
    const unsigned primary=principals(&presets[w->model]);
    unsigned slot=0;
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n){
        if(!w->tail[n].courses){slot=n;break;}
        if(w->tail[n].peak<w->tail[slot].peak)slot=n;
    }
    bg_string_tail *t=&w->tail[slot];
    unsigned c=0;
    for(;c<primary&&bg_tail_capture(t,&w->mesh,c);++c){
        bg_tail_course *d=&t->course[c];
        /* Crossing to another string leaves this one open to ring. */
        d->gain=presets[w->model].exciter==BOW?(int16_t)(32768-(32768-w->ring_gain[c])/3):w->ring_gain[c];
        d->stiff=w->stiff[c];d->dispersive=wave_material(w->model)->stiffness!=0;
        /* The driven string retunes for tone at every read. */
        d->delay+=(uint32_t)(2*(w->loss-d->damping));
        for(unsigned i=0;i<2u;++i){d->x[i]=w->stiff_x[c][i];d->y[i]=w->stiff_y[c][i];}
    }
    t->scale=4096;t->courses=(uint8_t)c;t->pickup=w->string_tap_delay_q16;t->peak=32767*256;
    for(unsigned i=0;i<primary;++i){
        bg_vector_port *p=&w->mesh.port[i];
        for(unsigned n=0;n<p->capacity;++n)w->arena[p->offset+n]=0;
        p->previous=p->carry=0;
        w->stiff_x[i][0]=w->stiff_x[i][1]=w->stiff_y[i][0]=w->stiff_y[i][1]=0;
    }
    w->declick=INT32_MAX; /* measured at the next sample */
}
int bg_wind_note(bg_wind *w,uint32_t pitch){
    if(is_solid(w)){if(!solid_pitch(w,pitch))return 0;w->pluck_pending=1;return 1;}
    bg_wind_tuning t;
    if(!tuning(w,pitch,&t))return 0;
    if(presets[w->model].exciter==MALLET){
        w->bank=(uint8_t)((w->bank+1u)%BG_STRING_NOTES); /* oldest bowl */
        for(unsigned i=0;i<BG_VOICE_MODES;++i)bg_resonator_clear(&w->modes[w->bank][i]);
        w->declick=INT32_MAX;
    }else if(w->model>=BG_WIND_MODELS)release_string(w);
    if(!bg_wind_pitch(w,pitch))return 0;
    /* The level correction belongs to a pitch: older notes keep their own. */
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n)
        w->tail[n].scale=clip((int32_t)((int64_t)w->tail[n].scale*w->gain/(w->gain_goal?w->gain_goal:1)),0,65536);
    w->gain=w->gain_goal;
    bg_wind_retrigger(w);
    return 1;
}
int bg_wind_fits(const bg_wind *w,uint32_t pitch){
    if(is_solid(w))return pitch>=16000u&&pitch<=4200000u; /* octaves fold inside */
    bg_wind_tuning t;return tuning(w,pitch,&t);}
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
    w->pressure=(int16_t)clip(pressure,0,32767);w->color=(int16_t)clip(color,0,32767);w->gate=(uint8_t)!!gate;
}
int bg_wind_feedback(bg_wind *w,uint16_t master,uint16_t spread,uint16_t frames){
    if(w->model>=BG_MODEL_COUNT||master>32768u||spread>32767u)return 0;
    const bg_wind_preset *p=&presets[w->model];const vector_profile *v=&vectors[w->model];
    bg_vector_feedback_config feedback[BG_VECTOR_PORTS];
    int16_t angle[BG_VECTOR_EDGES];
    for(unsigned i=0;i<w->mesh.count;++i){
        feedback[i]=(bg_vector_feedback_config){w->mesh.port[i].decay,w->mesh.port[i].damping};
        if(i)angle[i-1]=(int16_t)clip((int32_t)angle_for(p,v,i)*spread/16384,-32767,32767);
    }
    return bg_vector_feedback(&w->mesh,master,feedback,frames)&&bg_vector_morph_angles(&w->mesh,angle,frames);
}
/* Both model families share the same return vector and fractional reads.
 * Timbre controls convex damping; reciprocal tuning compensates the
 * associated first-order fractional delay. */
static int32_t open_gain(const bg_wind *w,int32_t gain){
    if(!w->mod[RING])return gain;
    return clip(32768-(((32768-gain)*exp2_q12(-amount(w,RING,6144)))>>12),18000,32300);
}
static void wave_read(bg_wind *w,const bg_wind_preset *p,int32_t loss,int16_t *taps){
    int32_t correction[BG_VECTOR_PORTS];
    const unsigned primary=principals(p);
    for(unsigned i=0;i<w->mesh.count;++i){
        w->mesh.port[i].damping=(uint16_t)loss;
        correction[i]=2*(w->loss-loss);
        if(i<primary){
            /* A lifted bow no longer damps the string: it rings by itself. */
            int32_t gain=w->model<BG_WIND_MODELS?open_gain(w,p->reflection-(i?1600:0)):
                p->exciter==BOW&&!w->gate?w->ring_gain[i]:w->string_gain[i];
            w->mesh.port[i].decay=(int16_t)(p->closed?-gain:gain);
        }
    }
    bg_vector_read(&w->mesh,correction,taps);
    if(wave_material(w->model)->stiffness)
        for(unsigned i=0;i<primary;++i)taps[i]=(int16_t)bg_string_disperse(w->stiff_x[i],w->stiff_y[i],w->stiff[i],taps[i]);
}
static int32_t radiation_vector(const bg_wind *w,const bg_wind_preset *p,const int16_t *taps){
    unsigned first=principals(p);int32_t sum=0;
    for(unsigned i=first;i<w->mesh.count;++i)sum+=taps[i];
    return mul(sum/(int32_t)(w->mesh.count-first),vectors[w->model].radiation);
}
static int32_t noise(bg_wind *w){
    uint32_t x=w->rng;x^=x<<13;x^=x>>17;x^=x<<5;w->rng=x;
    return (int32_t)(x>>16)-32768;
}
/* Nonlinear, pressure-dependent boundary drive. Remove DC at injection
 * and radiation. A shared phase seed keeps
 * the pitch predictable at this early stage instead of pretending that lip
 * and jet frequencies have been acoustically calibrated. */
static int32_t lip(int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s+mul(back,3800),-32767,32767);
    int32_t opening=clip(x+mul(drive,11000),0,32767);
    int32_t pulse=mul(opening,opening);
    return mix(x,clip(2*pulse-9000,-32767,32767),drive);
}
static int32_t reed(int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s-mul(back,4200),-32767,32767);
    int32_t closure=clip(x+mul(x,drive),-28000,28000);
    return mix(x,closure,drive);
}
static int32_t jet(bg_wind *w,int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s+mul(back,4500),-32767,32767);
    /* Delayed jet-edge response; odd cubic saturation, pressure controls jet thickness. */
    int32_t cubic=mul(mul(x,x),x);
    int32_t v=x-mul(cubic,drive/2);
    w->jet=(int16_t)mix(w->jet,v,16500);
    return w->jet;
}
static int32_t buzzing_bridge(bg_wind *w,int32_t x,int32_t amount,int32_t rattle);
static bg_frame pipe_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    const voice_profile *voice=&voices[w->model];
    if(w->gate&&(!w->string_gate||w->pluck_pending))w->envelope=w->onset=32767*256;
    w->string_gate=w->gate;w->pluck_pending=0;
    const int32_t onset=voice_onset(w,voice);
    int32_t target=w->gate?(int32_t)w->pressure*256:0;
    int32_t diff=target-w->breath_q8;
    w->breath_q8+=diff>=0?(diff>>attack_shift(w,p)):-((-diff)>>p->release_shift);
    if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    const int32_t breath=hum(w,flutter(w,w->breath_q8/256));
    const int32_t color=w->color_q8/256;
    const int32_t loss=clip(w->loss-(color-16384)*2/3,900,16384);
    int16_t taps[BG_VECTOR_PORTS],injection[BG_VECTOR_PORTS]={0};
    wave_read(w,p,loss,taps);
    int32_t a=taps[0],b=p->secondary?taps[1]:0;
    const int32_t depth=mul(clip(voice->pd+amount(w,PD,30000),0,32767),breath)+mul(voice->pd_onset,onset)+(w->color-16384)/3;
    int32_t s=p->closed?pd_odd(w->phase,w->step,depth):pd_sine(w->phase,w->step,depth);
    w->phase+=w->step;
    const int32_t drive=clip(p->pulse+(color-16384)/2+breath/8,1500,30000);
    int32_t exc;
    if(p->exciter==LIP)exc=lip(s,a,drive);
    else if(p->exciter==REED)exc=reed(s,a,drive);
    else if(p->exciter==JET)exc=jet(w,s,a,drive);
    else if(p->exciter==LIP_REED)exc=mix(lip(s,a,drive),reed(s,b,drive),14000);
    else exc=mix(jet(w,s,a,drive),reed(s,b,drive),11000);
    exc=clip(exc+mul(noise(w),clip(roughness(w,p)+mul(chiff_of(w,voice),onset),0,60000)),-32767,32767);
    /* Prevent DC from accumulating in the closed feedback path. */
    int32_t exc_ac=clip(exc-w->exc_x+mul(w->exc_y,32725),-32767,32767);
    w->exc_x=exc;w->exc_y=exc_ac;
    int32_t inject=mul(mul(exc_ac,breath),p->drive);
    injection[0]=sample(inject);
    if(p->secondary)injection[1]=sample(inject/3);
    bg_vector_write(&w->mesh,taps,injection);
    a=clip(a-mul(bg_vector_tap(&w->mesh,0,(uint32_t)(((uint64_t)w->mesh.port[0].delay*(uint32_t)moved(w,voice->comb_pos))>>15)),comb_of(w,voice)),-32767,32767);
    /* Radiation is predominantly returned bore pressure; direct breath supplies
     * the attack and bell radiation emphasizes short-scale pressure changes. */
    int32_t bore=clip((p->secondary?mix(a,b,9800):a)+radiation_vector(w,p,taps),-32767,32767);
    int32_t raw=mul(bore,22000)+mul(inject,10500)+mul(bore-w->previous_out,p->radiation);
    w->previous_out=(int16_t)bore;
    raw=clip(raw,-32767,32767);
    if(w->mod[BUZZ]>0)raw=buzzing_bridge(w,raw/2,0,w->mod[BUZZ])*2;
    raw=voice_body(w,voice,clip(raw,-32767,32767));
    /* DC blocker 0.995; normalized headroom for the phase-only stereo path. */
    int32_t hp=clip(raw-w->dc_x+mul(w->dc_y,32604),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,bg_allpass_tick(&w->spatial,dry)};
}

/* Original reduced traveling-string models. A pluck is a finite triangular
 * displacement/noise burst (no continuous seed); bow drive uses relative
 * string velocity and a nonlinear stick-slip approximation, with a weak
 * periodic phase seed for tuning during this uncalibrated preview. */
static int32_t tone(const bg_wind *w){return clip(w->color+amount(w,COLOR,16384),0,32767);}
static void begin_pluck(bg_wind *w,const string_profile *p){
    for(unsigned c=0;c<principals(&presets[w->model]);++c){
        const uint32_t len=w->mesh.port[c].delay>>16;
        w->pluck_total[c]=(uint16_t)clip((int32_t)len,4,BG_WIND_CAPACITY-3u);
        w->pluck_remaining[c]=w->pluck_total[c];
        /* Tone selects the physical pluck location; latch at the attack. */
        const int32_t point=clip(moved(w,p->pluck_pos)-(tone(w)-16384)/3,600,16000);
        w->pluck_position[c]=(uint16_t)clip((int32_t)((uint32_t)w->pluck_total[c]*(uint32_t)point/32768u),1,w->pluck_total[c]-1);
    }
    w->pluck_level=w->pressure;
}
static int32_t pluck_tick(bg_wind *w,const bg_wind_preset *p,unsigned c){
    if(!w->pluck_remaining[c])return 0;
    const unsigned n=w->pluck_total[c]-w->pluck_remaining[c];
    const int32_t tri=n<w->pluck_position[c]?(int32_t)(n*32767u/w->pluck_position[c])
        :(int32_t)((w->pluck_total[c]-n)*32767u/(w->pluck_total[c]-w->pluck_position[c]));
    const int32_t pick=mul(noise(w),mul(p->noise,(int32_t)((uint32_t)w->pluck_remaining[c]*32767u/w->pluck_total[c])));
    --w->pluck_remaining[c];
    return mul(mul(clip((tri-16384)*2+pick,-32767,32767),w->pluck_level),p->drive);
}
static int32_t bow_tick(bg_wind *w,const bg_wind_preset *p,int32_t returned,int32_t breath){
    /* Bow/friction force changes sign with relative velocity; high speed
     * reduces adhesion. Seed is deliberately retained for reliable pitch. */
    const int32_t velocity=mul(returned,21000);
    const int32_t seed=(int32_t)(w->phase>>16)-32768;
    const int32_t relative=clip(6000+breath/5+(w->color_q8/256)/4-velocity+mul(seed,12500),-32767,32767);
    const int32_t mag=relative<0?-relative:relative;
    const int32_t friction=mul(relative,32767-mul(mag,24000));
    const int32_t contact=clip(mul(seed,p->pulse)+mul(friction,23000-p->pulse/3)+mul(noise(w),roughness(w,p)),-32767,32767);
    const int32_t exc=clip(contact-w->exc_x+mul(w->exc_y,32725),-32767,32767);
    w->exc_x=contact;w->exc_y=exc;
    return mul(mul(exc,breath),p->drive);
}
/* Felt mallet: a half-sine-squared force pulse, shorter for harder strokes. */
static int32_t mallet_tick(bg_wind *w,const bg_wind_preset *p,const voice_profile *v,int32_t onset){
    int32_t force=0;
    if(w->pluck_remaining[0]){
        const uint32_t n=(uint32_t)(w->pluck_total[0]-w->pluck_remaining[0]);
        const int32_t s=bg_sine_q15((n*32768u/w->pluck_total[0])<<16);
        /* Equal impulse for every contact time: harder is brighter, not weaker. */
        force=mul(mul(s,s),w->pluck_level)*(int32_t)(2u*MALLET_AREA)/(int32_t)w->pluck_total[0];
        --w->pluck_remaining[0];
    }
    int32_t bowl=0;
    for(unsigned i=0;i<BG_VOICE_MODES;++i)
        for(unsigned n=0;n<BG_STRING_NOTES;++n){
            bg_resonator *m=&w->modes[n][i];
            const int32_t x=n==w->bank?force:0;
            if(x|m->y1|m->y2)bowl+=mul(clip(bg_resonator_mode_tick(m,x),-32767,32767),bowl_gain[i]);
        }
    const int32_t knock=mul(mul(mul(noise(w),chiff_of(w,v)),onset),w->pluck_level);
    return clip(mul(bowl/2,p->drive)*2+knock,-65000,65000);
}
static int32_t buzzing_bridge(bg_wind *w,int32_t x,int32_t amount,int32_t rattle){ /* x at half scale */
    /* Unilateral soft contact: jawari-like asymmetry, not a sampled buzz. */
    const int32_t contact=x>0?x-2*mul(mul(x,x),21000):x;
    int32_t y=mix(x,contact,amount);
    /* The knob adds a string that slaps the bridge once per swing, at any level. */
    if(rattle>0)y=clip(y+2*mul(((x>0?x/4+mul(noise(w),x):3*x/2)-y)/2,rattle),-32767,32767);
    return y;
}
static bg_frame string_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    const string_profile *s=&strings[w->model-BG_WIND_MODELS];
    const voice_profile *voice=&voices[w->model];
    if(w->gate && (!w->string_gate || w->pluck_pending)){
        if(p->exciter==PLUCK)begin_pluck(w,s);
        if(p->exciter==MALLET){
            /* About 1.6 ms soft to 0.3 ms hard at 220 Hz, shorter on small bowls;
             * tone selects a harder mallet too. */
            const int32_t hard=(w->pressure+tone(w))/2;
            w->pluck_total[0]=w->pluck_remaining[0]=(uint16_t)clip(
                (int32_t)((uint64_t)w->rate*(uint32_t)(((1600-hard*1300/32768)*exp2_q12(-amount(w,COLOR,5000)))>>12)*320u/((uint64_t)(w->pitch_millihz+100000u)*1000u)),6,200);
            w->pluck_level=w->pressure;
        }
        w->envelope=w->onset=32767*256;
    }
    const int32_t onset=voice_onset(w,voice);
    w->string_gate=w->gate;w->pluck_pending=0;
    const int32_t target=w->gate?(int32_t)w->pressure*256:0;
    const int32_t diff=target-w->breath_q8;
    w->breath_q8+=diff>=0?(diff>>attack_shift(w,p)):-((-diff)>>p->release_shift);
    if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    const int32_t color=w->color_q8/256;
    const int32_t loss=clip(w->loss-(color-16384)/4,900,16384);
    int16_t taps[BG_VECTOR_PORTS],injection[BG_VECTOR_PORTS]={0};
    wave_read(w,p,loss,taps);
    int32_t a=taps[0],b=p->secondary?taps[1]:0;
    int32_t inject=p->exciter==PLUCK?pluck_tick(w,p,0):p->exciter==MALLET?mallet_tick(w,p,voice,onset)
        :bow_tick(w,p,a,flutter(w,w->breath_q8/256));
    /* Bow hair scrape while the string locks to the bow. */
    if(p->exciter==BOW)inject+=mul(mul(mul(noise(w),chiff_of(w,voice)),onset),w->breath_q8/256)/4;
    const int32_t bowl=p->exciter==MALLET?inject:0;
    if(bowl)inject=clip(inject/20,-32767,32767); /* the air cavity only picks up part of the motion */
    w->phase+=w->step;
    injection[0]=sample(inject);
    if(p->secondary){
        const int32_t excitation2=p->exciter==PLUCK?mul(pluck_tick(w,p,1),s->second_drive):mul(inject,s->second_drive);
        injection[1]=sample(excitation2);
    }
    bg_vector_write(&w->mesh,taps,injection);
    const int32_t pickup=bg_vector_tap(&w->mesh,0,w->string_tap_delay_q16);
    /* Pick or finger noise knocks on the body, not on the string. */
    const int32_t tap=p->exciter==PLUCK&&onset?mul(mul(mul(noise(w),chiff_of(w,voice)),onset),w->pluck_level)/2:0;
    const int32_t comb=comb_of(w,voice);
    int32_t sum=a-mul(pickup,comb)+bowl+tap;
    for(unsigned n=0;n<BG_STRING_NOTES-1u;++n){
        if(!w->tail[n].courses)continue;
        int32_t wave[BG_TAIL_COURSES],second;
        bg_tail_tick(&w->tail[n],wave,&second);
        const int32_t scale=w->tail[n].scale;
        sum+=(int32_t)((int64_t)(wave[0]-mul(second,comb))*scale/4096);b+=(int32_t)((int64_t)wave[1]*scale/4096);
    }
    /* All notes share one bridge and body. Half scale from here leaves room for
     * chords; the voice level restores it. */
    const int32_t main=clip(sum,-65000,65000);
    b=clip(b,-65000,65000);
    int32_t body=clip((p->secondary?main+mul((b-main)/2,s->second_mix)*2:main)+radiation_vector(w,p,taps),-65000,65000)/2;
    if(w->declick){
        if(w->declick==INT32_MAX)w->declick=(w->bridge_previous-body)*256;
        body=clip(body+w->declick/256,-32767,32767);
        w->declick-=w->declick/64+(w->declick>0)-(w->declick<0);
    }
    const int32_t radiated=buzzing_bridge(w,body,clip(s->buzz+(w->mod[BUZZ]<0?amount(w,BUZZ,s->buzz):0),0,32767),w->mod[BUZZ]);
    /* Body/radiation filters are outside the feedback path. */
    w->body_low=mix(w->body_low,radiated,s->body_a);
    w->body_mid=mix(w->body_mid,radiated,s->body_b);
    const int32_t low=mix(radiated,w->body_low,s->body_mix);
    const int32_t band=w->body_mid-w->body_low;
    int32_t raw=clip(low+mul(band,9500)+mul(inject,1500)
                         +mul(radiated-w->bridge_previous,p->radiation),-32767,32767);
    raw=voice_body(w,voice,raw);
    w->bridge_previous=radiated;
    const int32_t hp=clip(raw-w->dc_x+mul(w->dc_y,32700),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    const int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,bg_allpass_tick(&w->spatial,dry)};
}
void bg_wind_panel(bg_wind *w,const bg_panel *p){
    w->panel=*p;w->pressure=(int16_t)clip(p->level,0,32767);
    if(!w->panel_on){w->panel_on=1;w->panel_count=0;}
}
/* Every 32 samples: move the macros and retune only what changed. */
static void panel_tick(bg_wind *w){
    w->flutter_phase+=(uint32_t)((UINT64_C(4294967296)*(w->mod[FLUTTER]>0?23u:5u))/w->rate);
    if(w->panel_count){--w->panel_count;return;}
    w->panel_count=31;
    w->envelope-=w->envelope>>8;
    uint32_t moved_now=0;
    for(unsigned i=0;i<BG_MODS;++i){
        const int32_t d=macro_goal(w,i)-w->mod[i];
        if(!d)continue;
        w->mod[i]=(int16_t)(w->mod[i]+(d/8?d/8:d));moved_now|=UINT32_C(1)<<i;
    }
    if(is_solid(w)){if(moved_now)(void)bg_solid_tune(&w->solid,w->pitch_millihz,w->mod);return;}
    if(moved_now&((1u<<SIZE)|(1u<<FOCUS)))body_tune(w);
    if(moved_now&(1u<<SPREAD))(void)bg_wind_feedback(w,32768u,spread_of(w),32u);
    if(!w->glide.total&&(moved_now&((1u<<RING)|(1u<<STIFF)|(1u<<DETUNE)|(1u<<ALLOY)|(1u<<POINT)))){
        bg_wind_tuning t;
        if(tuning(w,w->pitch_millihz,&t))apply_tuning(w,&t);
    }
}
static int16_t ceiling(int64_t x){
    const int32_t v=(int32_t)(x>4000000?4000000:x<-4000000?-4000000:x),over=(v<0?-v:v)-12000;
    if(over<=0)return (int16_t)v;
    const int32_t bent=12000+(int32_t)((int64_t)over*4300/(over+4300));
    return (int16_t)(v<0?-bent:bent);
}
static void model_tick(bg_wind *w,int32_t wide[2]);
bg_frame bg_wind_tick(bg_wind *w){
    int32_t wide[2];
    model_tick(w,wide);
    w->gain+=(w->gain_goal-w->gain)/64+(w->gain_goal>w->gain)-(w->gain_goal<w->gain);
    for(unsigned c=0;c<2u;++c){const int64_t x=(int64_t)wide[c]*w->gain/4096;wide[c]=(int32_t)(x>4000000?4000000:x<-4000000?-4000000:x);}
    if(w->space)bg_space_tick(w->space,wide); /* before the one ceiling */
    return (bg_frame){ceiling(wide[0]),ceiling(wide[1])};
}
static void model_tick(bg_wind *w,int32_t wide[2]){
    if(w->glide.total)glide_tick(w);
    /* Smooth timbre continuously (~2.7 ms at 48k), not the pluck event. */
    if(w->panel_on)panel_tick(w);
    if(is_solid(w)){
        if(w->gate&&(!w->string_gate||w->pluck_pending)){w->envelope=32767*256;bg_solid_strike(&w->solid,w->pressure,w->mod);}
        w->string_gate=w->solid.gate=w->gate;w->pluck_pending=0;w->phase+=w->step;
        bg_solid_tick(&w->solid,w->mod,wide); /* two pickup points */
        return;
    }
    const int32_t diff=tone(w)*256-w->color_q8;
    if(diff)w->color_q8+=diff/128+(diff>0?1:-1);
    const bg_frame f=w->model<BG_WIND_MODELS?pipe_tick(w):string_tick(w);
    wide[0]=f.out1;wide[1]=f.out2;
}
