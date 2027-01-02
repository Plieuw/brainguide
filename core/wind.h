/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BRAINGUIDE_WIND_H
#define BRAINGUIDE_WIND_H
#include "sine.h"
#include "organism.h"
#include "../dsp/lively.h"
#include "../dsp/vector_waveguide.h"
#include "../dsp/resonator.h"
#include "../dsp/string_tail.h"
#include "critter.h"
#include "../dsp/solid.h"
#include "../dsp/acid.h"
#include "../dsp/space.h"
#include "../dsp/warp.h"
#include "../dsp/twist.h"
#include "../dsp/cross.h"
#include "../dsp/sympathy.h"
#include "../dsp/knots.h"
#ifdef __cplusplus
extern "C" {
#endif
#define BG_WIND_RATE UINT32_C(96000)
#define BG_WIND_CAPACITY 4096u
#define BG_WIND_MODELS 10u
#define BG_STRING_MODELS 10u
#define BG_MODEL_COUNT (BG_WIND_MODELS + BG_STRING_MODELS)   /* waveguides */
#define BG_ALL_MODELS (BG_MODEL_COUNT + BG_SOLID_MODELS)     /* and struck solids */
enum bg_wind_model {
    BG_TRUMPET, BG_TROMBONE, BG_FLUGELHORN, BG_TUBA,
    BG_RECORDER, BG_PANFLUTE, BG_CLARINET, BG_TRANSVERSE_FLUTE,
    BG_BRASS_REED, BG_BREATH_PRISM,
    BG_GUITAR, BG_VIOLIN, BG_CELLO, BG_CONTRABASS, BG_SITAR,
    BG_MANDOLIN, BG_VIOLA, BG_HOLLYWOOD_BOOMBASS, BG_SINGING_BOWL, BG_GRAVITY_HARP,
    BG_KICK, BG_SNARE, BG_TOM, BG_TABLA, BG_CRASH, BG_RIDE, BG_TAM_TAM, BG_STEEL_SHEET, BG_ANVIL, BG_COIL
};
typedef struct {
    const char *name;
    uint32_t pitch_millihz;
    uint8_t exciter, closed, secondary;
    int16_t loss, reflection, drive, pulse, noise, radiation, coupling;
    uint16_t ratio_q12;
    uint8_t attack_shift, release_shift;
    int16_t trim;
} bg_wind_preset;
typedef struct {
    uint32_t step, delay[BG_VECTOR_PORTS], tap;
    int16_t gain[2], ring[2];   /* loop gain while driven, and after release */
    int16_t stiff[2];           /* dispersion coefficient per course, Q15 */
} bg_wind_tuning;
typedef struct {
    bg_wind_tuning next;
    uint32_t start, target, total, elapsed, block_pitch;
    int32_t delta[BG_VECTOR_PORTS+4u];
    uint8_t left;
} bg_wind_glide_state;
#define BG_VOICE_BODY 4u
#define BG_VOICE_MODES 6u
/* One played note plus four that keep ringing. */
#define BG_STRING_NOTES 5u
/* Front panel, normalized and independent of the converter. FREQ and V/OCT are
 * not here: they only ever set pitch. HARMONICS, TIMBRE and MORPH run from 0 to
 * 32767 with the natural instrument at 16384. BITE is the FM attenuverter,
 * -32767..32767 with 0 natural. What they do depends on the model. */
enum { BG_KNOB_HARMONICS, BG_KNOB_TIMBRE, BG_KNOB_MORPH, BG_KNOB_BITE, BG_KNOBS };
typedef struct {
    int16_t knob[BG_KNOBS];
    int16_t cv[BG_KNOBS];               /* signed input; HARMONICS goes that share of the way to the end */
    int16_t timbre_amount,morph_amount; /* attenuverters, signed */
    uint8_t patched;                    /* bit BG_KNOB_x: that CV jack is used */
    /* Breath, bow force or stroke. 0 to BG_NATURAL is normal playing, from there
     * to 32767 is more than the instrument can take. */
    int16_t level;
    int16_t sync;                       /* octaves Q12 for the synced oscillator, from the FM jack; see bg_wind_synced */
    uint8_t alive;                      /* the creature moves, see critter.h; 0 is the bare instrument */
    uint8_t beat;                       /* there is a cable in TRIG: Anemone turns its silver box on */
    int16_t harmonics_amount;           /* how far the source inside moves HARMONICS, signed */
} bg_panel;
#define BG_MODS 23u                      /* 16 inside the instrument, 7 around it */
#define BG_NATURAL 23500
/* What moves inside a blown or strung instrument; the struck ones have BG_S_... */
enum { BG_P_PD, BG_P_COLOR, BG_P_NOISE, BG_P_COMB, BG_P_POINT, BG_P_RING, BG_P_STIFF, BG_P_SIZE, BG_P_FOCUS, BG_P_SPREAD, BG_P_BUZZ,
       BG_P_ATTACK, BG_P_SPLIT /* two courses apart */, BG_P_ALLOY, BG_P_FLUTTER, BG_P_CHIFF };
typedef struct {
    int32_t last[BG_KNOBS],cv[BG_KNOBS],level,edge,body;
    int32_t pace[2];          /* of the hand and of the cables, a moment ago: what differs is a jerk */
    uint32_t pitch;
    uint8_t ready,armed,pressed,patched;
} bg_motion;
typedef struct {
    uint32_t phase,step,drift;
    int32_t level;
    /* Ringing: a turning pair and its next push. Sustained: x and y hold the air or
     * the hair, impulse is this player's own breath, cosine the way of the bow. */
    int32_t x,y,cosine,sine,delay,impulse,beat;
    uint32_t noise;
    bg_lip lip; /* coefficients change at control rate, state at half rate */
} bg_player;
typedef struct {
    bg_player player[3];
    uint32_t pitch,active;
    int32_t mix,colour,link,next[2],out[2];
    int32_t held,share;                     /* how loud the lead was while it played */
    uint8_t gate,count;
} bg_section;
typedef struct {
    bg_vector_mesh mesh;
    bg_allpass spatial;
    uint32_t phase, step, rng, rate, pitch_millihz;
    int32_t breath_q8, color_q8;
    bg_wind_glide_state glide;
    int32_t exc_x, exc_y;
    int32_t dc_x, dc_y;
    int16_t pressure, color, previous_out, jet;
    /* String articulation is independent of the shared geometry. */
    int32_t body_low, body_mid, bridge_previous;
    uint32_t string_tap_delay_q16;
    uint16_t pluck_total[2], pluck_remaining[2], pluck_position[2];
    int32_t pluck_rise[2], pluck_fall[2], pluck_fade[2]; /* slopes of the triangle and its scrape, Q15 */
    int16_t pluck_level, string_gain[2];
    /* Optional acoustic voice: fixed body resonances, struck-bowl modes and a
     * decaying onset. Unused (and free of cost) for models without a voice. */
    bg_resonator body[BG_VOICE_BODY], modes[BG_STRING_NOTES][BG_VOICE_MODES];
    int32_t onset;
    uint32_t link_phase,link_step;
    int32_t link_depth;
    bg_section section;
    uint32_t throat,gust,tremolo;
    int32_t flex[2];
    int32_t pull,exchange;
    int32_t strike,stroke;
    union {bg_lip lip;bg_grip grip;bg_jet jet;bg_resonator bridge;int32_t was;bg_acid acid;} own_way; /* what moves by itself, see dsp/lively.h; one per model */
    int32_t touch;            /* how far off the bridge the string of Cochlea hangs */
    int32_t woken;            /* how much of it is heard, Q15: 0 for the plain instrument */
    bg_motion motion;
    int32_t contact,residue; /* control-rate articulation */
    /* Material state: loop damping, released gain and string stiffness. */
    int32_t stiff_x[2][2], stiff_y[2][2];
    int16_t loss, ring_gain[2], stiff[2];
    /* tail: earlier notes. declick absorbs the step when the quietest is replaced. */
    int32_t declick;
    uint8_t bank;
    /* Panel macros: smoothed signed amounts, zero is the plain instrument. */
    bg_panel panel;
    int16_t mod[BG_MODS];
    int32_t envelope;
    uint32_t flutter_phase,flutter_unit,hum_phase;
    bg_critter critter;int32_t sway;  /* what the creature does, and what that does to the gain, Q12 */
    bg_organism life;         /* ties all parameters and the sound together */
    int32_t sum_level,sum_edge,last_out;
    int32_t under[2],band[3],overtone; /* what lies below 500 Hz and 2.5 kHz; energy below, between and above; what that does */
    uint32_t todo;            /* parameters that moved, still to be applied */
    struct {int32_t value,from,to,age;uint32_t phase;} source[3]; /* what moves TIMBRE, MORPH and HARMONICS from inside */
    uint32_t dice3;             /* HARMONICS has dice of its own, so that the others do not notice */
    uint32_t dice;
    bg_knots knots;           /* feedback points inside, see bonds[] */
    int32_t bus[5],bus_was[5],stamina; /* what goes back to each place, now and one step ago */
    uint16_t hush;uint8_t leaving;           /* on its way to another model: how much of it is gone, Q15 */
    bg_space *space;          /* optional reverb, owned by the caller; may be zero */
    int32_t gain,gain_goal,gain_note; /* measured loudness correction, Q12 */
    int32_t trim,trim_goal;   /* and what is left of it when it is played, after all feedback, Q28 */
    /* Effort: -32767 barely touched, 0 natural, 32767 far past the limit. */
    int16_t effort,strain[BG_MODS];
    int16_t split,split_goal,hit;     /* overblown partial; force of the last stroke */
    uint8_t partial,partial_goal,step_up,cycle;
    uint8_t thrift;                     /* 0: all of it. 1: at most two old notes ring on, 2: and no feedback points or partner, 3: and no network */
    bg_resonator howl;        /* the partial on which a string feeds back */
    uint32_t howl_step;
    int32_t howl_level;
    /* Slow movements, ringing earlier notes and bowls run on every other sample;
     * late holds their last four values, from which the ones between are made. */
    int32_t late[2][4];
    /* What the parameters come to, worked out when they move: see settle(). */
    struct {int32_t rough,chiff,comb,point,buzz,gain[2],pd,attack,index;} now;
    int32_t sync,sync_goal;   /* how far the FM jack pushes the synced oscillator up, Q20 */
    uint32_t second,bent;     /* the second oscillator, and the phase it bent last time */
    int32_t second_out,first_out;
    int32_t side_gain;        /* how much of each side resonator is heard */
    int32_t correction[BG_VECTOR_PORTS]; /* of each delay, for the loss filter and a hard pluck */
    uint8_t odd;
    uint8_t panel_on,panel_count,beat;
    uint8_t model, gate, string_gate, pluck_pending;
    uint8_t front,pairs;                /* of this model: folds in front of the body; plucked in pairs */
    /* What holds long lines comes last: everything above is then within reach of
     * one instruction. */
    /* No model has both. */
    union {bg_cross cross;bg_fold fold;} own;int32_t cross_depth; /* see crosses[] and creases[] */
    bg_sympathy open;         /* strings that ring along, see open_strings[] */
    bg_twist twist;           /* noise, ring, shift or phase partner: see sources[] */
    bg_warp warp;             /* the other world: see dsp/warp.h */
    bg_solid solid;
    bg_string_tail tail[BG_STRING_NOTES-1u];
    int16_t arena[BG_VECTOR_POOL_DEFAULT];
    bg_ear ear;               /* the all-pass of the second output, dsp/fold.h */
} bg_wind;
const bg_wind_preset *bg_wind_info(unsigned model);
/* Name of the string or bore material (body = 0) or of the body (body = 1). */
const char *bg_wind_material(unsigned model,int body);
int bg_wind_init(bg_wind *w, uint32_t rate);
int bg_wind_select(bg_wind *w, unsigned model);
/* Immediate pitch, or a phase-continuous legato ramp. Duration 0 is immediate.
 * Maximum glide duration is 2000 ms; invalid requests leave state untouched. */
int bg_wind_pitch(bg_wind *w, uint32_t millihz);
int bg_wind_glide(bg_wind *w, uint32_t millihz, uint32_t duration_ms);
/* Master (0..32768) and coupling spread (0..32767; 16384 nominal).
 * Frames are in model samples. The same feedback controls work for all models. */
int bg_wind_feedback(bg_wind *w,uint16_t master,uint16_t spread,uint16_t frames);
/* Start a new note. On the string bank earlier notes ring on, up to
 * BG_STRING_NOTES at once; then the quietest one gives way. Winds stay
 * monophonic. bg_wind_pitch and bg_wind_glide bend only the current note.
 * An invalid pitch returns zero and leaves the state untouched. */
int bg_wind_note(bg_wind *w, uint32_t millihz);
/* What the TIMBRE (0) or MORPH (1) attenuverter lets in while its jack is empty. */
const char *bg_wind_source_name(unsigned model,unsigned which);
/* Whether the current model can play this pitch, and whether a model is struck
 * or plucked rather than blown or bowed. */
int bg_wind_fits(const bg_wind *w,uint32_t millihz);
int bg_wind_struck(unsigned model);
/* Notes that still sound, including the current one. */
unsigned bg_wind_notes(const bg_wind *w);
/* All controls at the natural position. */
void bg_panel_center(bg_panel *p);
/* Use the panel from now on; it also sets the pressure. Without a patch cable
 * the TIMBRE and MORPH attenuverters set the depth of the source that suits
 * the model, see sources[] in wind.c, and the FM attenuverter is a direct BITE knob. */
void bg_wind_panel(bg_wind *w,const bg_panel *p);
/* Knob position after CV and envelope, -32767..32767. */
int32_t bg_wind_knob_value(const bg_wind *w,unsigned knob);
/* The same after everything else in the model has pulled at it, for a display. */
/* Nonzero for models whose source is a hard-synced oscillator. */
int bg_wind_synced(unsigned model);
/* Where it lives, and so what its reverb is: who breathes air has lungs, what grows is a wood. */
enum { BG_LUNGS, BG_TREE, BG_SEA, BG_COLONY, BG_DREAM };
unsigned bg_wind_home(unsigned model);
unsigned bg_wind_room(unsigned model);
/* Where the organ in the feedback stands, +-32767; 0 at rest or when there is none. */
int32_t bg_wind_gill(const bg_wind *w);
/* How loud the strings nobody plays may ring along, 0 to 32767; see dsp/sympathy.h. */
int32_t bg_wind_sympathy(const bg_wind *w);
/* How loud unplayed string i of them rings just now, 0 to 32767. */
int32_t bg_wind_string(const bg_wind *w,unsigned i);
/* How far the wave is folded inside its own cycle, 0 to 32767; see dsp/fold.h. */
int32_t bg_wind_fold(const bg_wind *w);
int32_t bg_wind_knob_alive(const bg_wind *w,unsigned knob);
/* Short label for the display, or zero. */
const char *bg_wind_knob_name(unsigned model,unsigned knob);
void bg_wind_retrigger(bg_wind *w);
void bg_wind_controls(bg_wind *w, int16_t pressure, int16_t color, int gate);
bg_frame bg_wind_tick(bg_wind *w);
/* The same samples, n at once: cheaper from 8 on. */
#define BG_WIND_RUN 64u
void bg_wind_run(bg_wind *w,bg_frame *out,unsigned n);
#ifdef __cplusplus
}
#endif
#endif
