/* SPDX-License-Identifier: GPL-3.0-only
 * From converter readings to playing: tuning, triggers, knobs, CV and models.
 * Portable and integer only; it never touches hardware. */
#ifndef BG_CONTROLS_H
#define BG_CONTROLS_H
#include "../core/wind.h"
/* 16-bit readings, 0..65535. */
enum { BG_IN_FREQ, BG_IN_TIMBRE, BG_IN_MORPH, BG_IN_TIMBRE_AMOUNT, BG_IN_FM_AMOUNT, BG_IN_MORPH_AMOUNT,
       BG_IN_FM_CV, BG_IN_HARMONICS_CV, BG_IN_TIMBRE_CV, BG_IN_MORPH_CV, BG_IN_LEVEL_CV, BG_IN_TRIG,
       BG_IN_MODEL_CV, BG_IN_VOCT, BG_IN_HARMONICS, BG_INPUTS };
/* Plug detection, as bits. MODEL, V/OCT and HARMONICS CV have none. */
enum { BG_JACK_TRIG=1, BG_JACK_LEVEL=2, BG_JACK_TIMBRE=4, BG_JACK_FM=8, BG_JACK_MORPH=16 };
/* Order of the module's own calibration record. */
enum { BG_CAL_MODEL, BG_CAL_VOCT, BG_CAL_FM, BG_CAL_HARMONICS, BG_CAL_TIMBRE, BG_CAL_MORPH, BG_CAL_TRIG, BG_CAL_LEVEL, BG_CALS };
#define BG_CAL_BYTES 80u
#define BG_POTS 7u /* the first six inputs and HARMONICS */
#define BG_ROOM 5u /* the values behind MODEL */
typedef struct {
    int32_t offset[BG_CALS],slope[BG_CALS];  /* Q12; semitones for V/OCT and FM */
    int32_t input[BG_INPUTS];                /* smoothed, Q8 */
    int32_t held,base,applied,previous;      /* semitones, Q12 */
    int32_t at,goal,pace,lift;               /* the glissando: where it is, where it goes, how far per update, octaves folded away */
    int16_t dial[7];                         /* knobs without CV; [4] is FREQ, then the TIMBRE and MORPH attenuverters while unpatched */
    uint8_t started,calibrated,anchor,wanted,gate,queued,settle,steady,model_wait;
    int8_t model_offset,model_seen;
    uint8_t hold;
    /* How hard TRIG is hit, Q12: 4096 is an ordinary 5 V gate, 8192 the most.
     * peak: of the current stroke; last: previous reading; since: updates ago. */
    int32_t touch,peak,last;
    uint8_t since,late;
    /* What a knob is read through, see turn() in controls.c. All Q8. */
    struct {int32_t one,two,rough,fast,rest,goal;} pot[BG_POTS];
    uint8_t pot_turn;
    /* While MODEL is held four knobs set the space, and FREQ the glissando. Both layers keep their values;
     * a knob that comes back to a layer moves the value it finds there. */
    int32_t value[2][BG_ROOM],was[BG_ROOM],pressed[BG_ROOM];
    int16_t space[BG_ROOM];                  /* size, tone, decay, mix, glissando */
    uint16_t waiting;
    uint8_t shift,touched,slides,skipped;
    uint32_t tide;int32_t air;               /* of the reverb: a breath, and what the others have instead of it, Q27 */
    int32_t ring[4],from[4];uint8_t home,move,choose,restless; /* what the reverb is told, and the move from one home to the next */
} bg_controls;
void bg_controls_init(bg_controls *c);
/* Starts where it was switched off: the model and what was set with MODEL held. */
void bg_controls_resume(bg_controls *c,unsigned model,const int16_t space[BG_ROOM]);
/* How this model gets from note to note: 0 it does not, 1 it slides, 2 in half tones. */
unsigned bg_controls_gliss(unsigned model);
/* Eight records of two little-endian floats (offset, slope) in ten bytes each.
 * Returns zero and keeps the defaults if any value is not believable. */
int bg_controls_calibrate(bg_controls *c,const uint8_t raw[BG_CAL_BYTES]);
/* Buttons: BANK keeps the slot, MODEL steps in the bank, both strike a note. */
void bg_controls_bank(bg_controls *c);
void bg_controls_model(bg_controls *c);
void bg_controls_strike(bg_controls *c);
/* MODEL held (1) or let go (0). Letting go returns nonzero if a knob was used,
 * in which case the press should not also change the model. */
int bg_controls_shift(bg_controls *c,int held);
/* Call every 2/3 ms, before rendering. Returns the model that should play. The
 * caller fades out, selects it and calls bg_controls_selected; notes wait. */
unsigned bg_controls_update(bg_controls *c,bg_wind *w,const uint16_t in[BG_INPUTS],unsigned jacks);
void bg_controls_selected(bg_controls *c,bg_wind *w);
/* C3 is note 0; semitones in Q12. */
uint32_t bg_pitch_millihz(int32_t semitones_q12);
#endif
