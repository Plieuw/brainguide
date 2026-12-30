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
typedef struct {
    uint32_t delay;                       /* Q16 */
    uint16_t offset,capacity,write,damping;
    int16_t gain,previous,carry,stiff;    /* gains Q15 */
    uint8_t dispersive;
    int32_t x[2],y[2];                    /* all-pass history, Q8 */
} bg_tail_course;
typedef struct {
    bg_tail_course course[BG_TAIL_COURSES];
    uint32_t pickup;                      /* second pickup position, Q16 */
    int32_t scale;                        /* Q12, set by the caller */
    int32_t peak;                         /* slowly falling level, Q8 */
    uint8_t courses;                      /* zero: free */
    int16_t line[BG_TAIL_SAMPLES];
} bg_string_tail;
/* One dispersive section pair, shared with the driven string. */
int32_t bg_string_disperse(int32_t *x,int32_t *y,int16_t stiff,int32_t input);
/* Copies every other sample of mesh port c into course c. Returns zero if it won't fit;
 * the caller then sets gain, stiffness and the all-pass history. */
int bg_tail_capture(bg_string_tail *t,const bg_vector_mesh *m,unsigned c);
/* One sample: out[0], out[1] are the returned waves of the courses, pickup is
 * the wave at the second position of course 0. Frees itself when silent. */
void bg_tail_tick(bg_string_tail *t,int32_t out[BG_TAIL_COURSES],int32_t *pickup);
#endif
