/* SPDX-License-Identifier: GPL-3.0-only
 * Extended Karplus-Strong loops that keep earlier notes ringing. A tail takes
 * over the travelling wave of a waveguide string, so it is the same string
 * without the coupling network: fractional delay, two-point loss filter, loop
 * gain and two dispersive all-pass sections per course. Tails run at half the
 * rate of the driven string: what still rings has little left up there. */
#ifndef BG_STRING_TAIL_H
#define BG_STRING_TAIL_H
#include "vector_waveguide.h"
#define BG_TAIL_COURSES 2u
#define BG_TAIL_SAMPLES 4096u
#define BG_TAIL_RUN 8u
typedef struct {int32_t wave[BG_TAIL_COURSES],pickup;} bg_tail_wave;
typedef struct {
    uint32_t delay;                       /* Q16 */
    uint16_t offset,capacity,write,damping;
    int16_t gain,previous,carry,stiff;    /* gains Q15 */
    uint8_t dispersive;
    int32_t x[2],y[2];                    /* all-pass history, Q8; x[1] is y[0] */
} bg_tail_course;
typedef struct {
    bg_tail_course course[BG_TAIL_COURSES];
    uint32_t pickup;                      /* second pickup position, Q16 */
    int32_t scale;                        /* Q12, set by the caller */
    int32_t loudest;                      /* of the run at hand */
    int32_t peak;                         /* slowly falling level, Q8 */
    uint8_t courses;                      /* zero: free */
    uint8_t used,ready;                   /* of ahead */
    bg_tail_wave ahead[BG_TAIL_RUN];
    int16_t line[BG_TAIL_SAMPLES];
} bg_string_tail;
/* One dispersive section pair, shared with the driven string. */
int32_t bg_string_disperse(int32_t *x,int32_t *y,int16_t stiff,int32_t input);
/* Copies every other sample of mesh port c into course c. Returns zero if it won't fit;
 * the caller then sets gain, stiffness and the all-pass history. */
int bg_tail_capture(bg_string_tail *t,const bg_vector_mesh *m,unsigned c);
/* The next sample: the returned waves of the courses and the wave at the second
 * position of course 0. Nothing feeds a tail, so it works eight ahead, which
 * costs far less. Frees itself when silent; zero when it has nothing left. */
int bg_tail_run(bg_string_tail *t);     /* the next eight; zero when there are none */
static inline const bg_tail_wave *bg_tail_next(bg_string_tail *t){
    return t->used!=t->ready||bg_tail_run(t)?&t->ahead[t->used++]:0;
}
#endif
