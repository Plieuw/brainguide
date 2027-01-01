/* SPDX-License-Identifier: GPL-3.0-only
 * One moving plate per model, drawn as living things under a lens, on a 128 x 64 monochrome display.
 * Portable and integer only. A frame is built as a list of line segments and
 * drawn in small slices, so it fits between audio blocks. */
#ifndef BG_VECTOR_DISPLAY_H
#define BG_VECTOR_DISPLAY_H
#include <stdint.h>
#define BG_UI_WIDTH 128
#define BG_UI_HEIGHT 64
#define BG_UI_SEGMENTS 700u
#define BG_UI_LABEL_SEGMENTS 160u
typedef struct {
    int16_t knob[4];     /* HARMONICS, TIMBRE, MORPH, BITE; -32767..32767 */
    int16_t dial[7];     /* the same knobs without CV, FREQ, and two attenuverters, which are those of HARMONICS with MODEL held: these show labels */
    uint16_t energy;     /* output peak since the last frame, 0..16384 */
    uint8_t model,notes;
    uint8_t shift;       /* MODEL is held: show the space instead */
    int16_t space[5];    /* size, tone, decay, mix, glissando, 0..32767 */
    int16_t effort;      /* below zero barely touched, above it overblown; +-32767 */
    const int8_t *surface; /* 81 heights of a struck solid, or zero */
    uint8_t plain;       /* no time to spare: no small one */
    int16_t gill;        /* the organ in the feedback, see bg_wind_gill */
    uint8_t gliss;       /* what this model does for a glissando: nothing, slide, half tones */
    uint8_t beat;        /* a trigger came in, less than a tenth of a second ago */
    uint16_t ring[5];    /* the strings nobody plays, see bg_wind_string */
} bg_ui_input;
typedef struct {int16_t x0,y0,x1,y1;uint8_t gap,wide;} bg_ui_segment; /* 1/16 pixel; gap: 1, 2 dotted, 3 clears, from 4 on a row of grey, with the height in the body for y1, 254 a thread begins, 255 clears between two lines */
typedef struct {
    bg_ui_segment line[BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS];
    uint8_t frame[BG_UI_WIDTH*BG_UI_HEIGHT/8]; /* page order, bit 0 on top */
    uint16_t scene,count,drawn,stage,ball; /* ball: the first so many lines are what the beetle pushes */
    uint32_t turn,part,time; /* turn: how far it has lived, at its own pace; part: sixteenths of that */
    uint32_t path,spin;  /* how far a creature that can move has gone round, and since when it last turned */
    int32_t energy,hit;  /* smoothed level and onset flash, 0..16384 */
    int16_t knob[4],shown[7],room[5];
    const char *notice;
    int16_t box[4];      /* where the frame is not empty: left, right, top, bottom */
    int16_t reach[4];    /* the same of the scene, in 1/16 pixel */
    int8_t surface[81];
    int32_t sway[4];     /* what modulates the knobs, as far as the picture follows it */
    int32_t effort,gill,calm,flock; /* flock: how far the tadpoles have swum apart */
    uint16_t label_ms,grown; /* grown: how far the tadpoles are, spawn to frog, or how far in its life a model is */
    uint8_t model,label,ready,shift,plain,beat,lap; /* lap: times it has come round, or the years of the tree */
    uint8_t ring[5];     /* how far each unplayed string swings, percent */
    uint8_t year[9];     /* how wide the last rings of the tree are */
} bg_ui;
void bg_ui_init(bg_ui *u);
/* Advances the animation by ms and builds the line list; clears the frame. What is put
 * into the frame between this and the first raster call lies behind the scene. */
void bg_ui_begin(bg_ui *u,const bg_ui_input *in,unsigned ms);
/* Shows a short message for two seconds; the text must stay valid. */
void bg_ui_notice(bg_ui *u,const char *text);
/* Draws at most n segments. Returns nonzero while lines remain. */
int bg_ui_raster(bg_ui *u,unsigned n);
/* After everything else: a small pulse at the bottom right, for who only sounds when struck.
 * It fills up at every trigger, and gives way to the knobs when they show themselves there. */
void bg_ui_sign(bg_ui *u);
#endif
