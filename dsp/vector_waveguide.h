/* SPDX-License-Identifier: GPL-3.0-only
 * Experimental vector waveguide network. External caller-owned sample arena.
 * Shared by the model engine and the host vector laboratory. */
#ifndef BG_VECTOR_WAVEGUIDE_H
#define BG_VECTOR_WAVEGUIDE_H
#include <stdint.h>
#define BG_VECTOR_PORTS 8u
#define BG_VECTOR_EDGES 14u
#define BG_VECTOR_POOL_MAX 16384u
#define BG_VECTOR_POOL_DEFAULT 8192u
typedef struct {
    uint16_t capacity;       /* allocated samples, including interpolation guard */
    uint32_t delay_q16;      /* base round trip, 16 fractional bits */
    uint16_t decay_q15;      /* [0,32767] */
    uint16_t damping_q15;    /* weight of the sample two back, [0,32767] */
} bg_vector_port_config;
typedef struct {
    uint8_t a,b;             /* distinct port indices */
    int16_t angle_q15;       /* -32767..32767 -> -90..90 degrees */
} bg_vector_edge_config;
typedef struct {
    int16_t return_q15;      /* -32767..32767: signed round-trip reflection */
    uint16_t damping_q15;    /* weight of the sample two back, 0..32767 */
} bg_vector_feedback_config;
typedef struct {int32_t increment,remainder,error;} bg_vector_ramp;
typedef struct {
    uint16_t offset,capacity,write,damping,contact;
    int16_t decay,previous,older,carry; /* carry: sub-LSB remainder of the last write, Q8 */
    uint32_t base,delay,target;
    int32_t increment,remainder,error;
    int16_t *line;           /* its part of the pool */
} bg_vector_port;
typedef struct {
    uint8_t a,b;
    int16_t angle;
    int32_t cosine,sine;     /* Q31, 16 bits of it used */
} bg_vector_edge;
typedef struct {
    int16_t *pool;
    bg_vector_port port[BG_VECTOR_PORTS];
    bg_vector_edge edge[BG_VECTOR_EDGES];
    bg_vector_ramp return_ramp[BG_VECTOR_PORTS],damping_ramp[BG_VECTOR_PORTS];
    bg_vector_ramp angle_ramp[BG_VECTOR_EDGES],master_ramp;
    uint16_t used,shift_total,shift_left;
    uint16_t feedback_q15,feedback_total,feedback_left,angle_total,angle_left,turned;
    uint8_t count,edges;
} bg_vector_mesh;
/* Configures and clears only the allocated portion of the arena.
 * Invalid calls leave existing configuration and pool unchanged. */
int bg_vector_init(bg_vector_mesh *m,int16_t *pool,uint16_t pool_samples,
                   const bg_vector_port_config *p,unsigned count);
int bg_vector_set_edges(bg_vector_mesh *m,const bg_vector_edge_config *e,unsigned count);
int bg_vector_set_angle(bg_vector_mesh *m,unsigned edge,int16_t angle_q15);
/* Samplewise angle-space morph (not coefficient crossfade). The topology
 * stays fixed. Zero frames is immediate; an individual immediate angle
 * update cancels that edge's ramp without interrupting the other edges. */
int bg_vector_morph_angles(bg_vector_mesh *m,const int16_t *angle_q15,uint16_t frames);
/* Control the single closed return loop: signed per-path feedback and
 * damping before scattering, master feedback [0,32768] after scattering.
 * All values validated atomically; positive duration ramps from live state.
 * At master zero only external excitation enters the delay lines. */
int bg_vector_feedback(bg_vector_mesh *m,uint16_t master_q15,
                       const bg_vector_feedback_config *p,uint16_t frames);
/* Absolute delay vector or global frequency scaling of the configured base
 * geometry. A ratio of 65536 is unity; 98304 is +perfect fifth (3:2).
 * Frames zero applies immediately. Positive duration uses samplewise ramps.
 * Reject the entire request if any destination would exceed its allocation. */
int bg_vector_delays(bg_vector_mesh *m,const uint32_t *delay_q16,uint16_t frames);
int bg_vector_shift(bg_vector_mesh *m,uint32_t ratio_q16,uint16_t frames);
/* Contractive vector rotation. out has at least count signed 32-bit entries;
 * input has count int16 values. */
void bg_vector_scatter(const bg_vector_mesh *m,const int16_t *input,int32_t *out);
/* Split one sample into read and write for nonlinear exciters that depend
 * on the returned wave. correction may be null; signed Q16 offsets otherwise.
 * Advance exactly once: call read, then write, for each sample. */
void bg_vector_read(bg_vector_mesh *m,const int32_t *correction,int16_t *taps);
void bg_vector_write(bg_vector_mesh *m,const int16_t *taps,const int16_t *excitation);
int16_t bg_vector_tap(const bg_vector_mesh *m,unsigned port,uint32_t delay_q16);
/* One sample. Both arrays have count entries; either may be null.
 * Taps are incoming travelling samples. All lines read before any writes. */
void bg_vector_tick(bg_vector_mesh *m,const int16_t *excitation,int16_t *taps);
#endif
