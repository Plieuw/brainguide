/* SPDX-License-Identifier: GPL-3.0-only
 * Struck solids as grids of masses and springs (explicit finite differences in
 * time): membranes, plates, a free bar and a coil spring. One object at a time;
 * a new stroke adds to whatever still rings. Integer only. */
#ifndef BG_SOLID_H
#define BG_SOLID_H
#include "resonator.h"
#define BG_SOLID_MODELS 10u
#define BG_SOLID_WIDTH 24u
#define BG_SOLID_NODES (BG_SOLID_WIDTH*BG_SOLID_WIDTH)
#define BG_SOLID_WIRES 10u
/* Signed macro amounts around the plain instrument, -32767..32767. */
enum { BG_S_GLIDE, BG_S_RING, BG_S_BRIGHT, BG_S_HARD, BG_S_WHERE, BG_S_CLICK, BG_S_WIRES, BG_S_SHELL,
       BG_S_ROOM, BG_S_ROLL, BG_S_STIFF, BG_S_LOAD, BG_S_AIR, BG_S_COUNT };
typedef struct {const char *name;uint32_t pitch_millihz;const char *material,*body;} bg_solid_info;
typedef struct {
    int32_t u[BG_SOLID_NODES],v[BG_SOLID_NODES],w[BG_SOLID_NODES],m[BG_SOLID_NODES];
    uint8_t first[BG_SOLID_WIDTH],last[BG_SOLID_WIDTH]; /* node span of each row; empty when first > last */
    uint8_t core0[BG_SOLID_WIDTH],core1[BG_SOLID_WIDTH]; /* loaded middle of a membrane */
    int32_t stiffness,bend,loss,creep,wt,most; /* most: stability limit of the tension */
                                               /* per grid step: Q30 (creep Q20) */
    int32_t load,brake,tension,force,dc[2],dx[2],click,air[2];
    int32_t wire[BG_SOLID_WIRES],wire_v[BG_SOLID_WIRES];
    int32_t now[2],next[2];
    int32_t bright,shell_room;                 /* radiation and body, from the knobs at every grid step */
    bg_resonator shell[3];
    uint32_t rate,pitch,rng,roll;
    uint16_t strike_left,strike_total,strike_at,pick[3];
    int16_t level,over;                        /* over: played past the limit, 0..32767 */
    int32_t push,poke[3];                      /* forces from outside, about 16 bits: at one point, and at each pickup */
    int32_t low,pace;                          /* feedback filter and speed */
    uint16_t bounce_in,bounce_gap;
    uint8_t bounces;
    uint8_t model,kind,divider,phase,rows,gate,quiet;
} bg_solid;
const bg_solid_info *bg_solid_about(unsigned model);
/* mod holds BG_S_COUNT amounts and must outlive the calls that use it. */
void bg_solid_select(bg_solid *s,unsigned model,uint32_t rate,const int16_t *mod);
/* Octaves outside the grid's range fold back; returns the pitch in use. */
/* The octave in which this one can really sound. */
uint32_t bg_solid_range(unsigned model,uint32_t millihz);
uint32_t bg_solid_tune(bg_solid *s,uint32_t millihz,const int16_t *mod);
void bg_solid_strike(bg_solid *s,int32_t level,const int16_t *mod);
/* Current shape for a display: 9 x 9 heights, or 81 along a bar or coil. */
void bg_solid_shape(const bg_solid *s,int8_t to[81]);
/* One sample at two pickup points, usually within +-8000 but not limited. */
void bg_solid_tick(bg_solid *s,const int16_t *mod,int32_t out[2]);
#endif
