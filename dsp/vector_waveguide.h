/* SPDX-License-Identifier: GPL-3.0-only
 * Experimental vector waveguide network. External caller-owned sample arena.
 * Not linked to the active BRAINS firmware. */
#ifndef BG_VECTOR_WAVEGUIDE_H
#define BG_VECTOR_WAVEGUIDE_H
#include <stdint.h>
#define BG_VECTOR_PORTS 8u
#define BG_VECTOR_EDGES 14u
#define BG_VECTOR_POOL_MAX 16384u
#define BG_VECTOR_POOL_DEFAULT 4096u
typedef struct {
    uint16_t capacity;       /* allocated samples, including interpolation guard */
    uint32_t delay_q16;      /* base round trip, 16 fractional bits */
    uint16_t decay_q15;      /* [0,32767] */
    uint16_t damping_q15;    /* previous returned-sample weight [0,32767] */
} bg_vector_port_config;
typedef struct {
    uint8_t a,b;             /* distinct port indices */
    int16_t angle_q15;       /* -32767..32767 -> -90..90 degrees */
} bg_vector_edge_config;
typedef struct {
    uint16_t offset,capacity,write,decay,damping;
    int16_t previous;
    uint32_t base,delay,target;
    int32_t increment,remainder,error;
} bg_vector_port;
typedef struct {
    uint8_t a,b;
    int16_t cosine,sine;
} bg_vector_edge;
typedef struct {
    int16_t *pool;
    bg_vector_port port[BG_VECTOR_PORTS];
    bg_vector_edge edge[BG_VECTOR_EDGES];
    uint16_t used,shift_total,shift_left;
    uint8_t count,edges;
} bg_vector_mesh;
/* Configures and clears only the allocated portion of the arena.
 * Invalid calls leave existing configuration and pool unchanged. */
int bg_vector_init(bg_vector_mesh *m,int16_t *pool,uint16_t pool_samples,
                   const bg_vector_port_config *p,unsigned count);
int bg_vector_set_edges(bg_vector_mesh *m,const bg_vector_edge_config *e,unsigned count);
int bg_vector_set_angle(bg_vector_mesh *m,unsigned edge,int16_t angle_q15);
/* Absolute delay vector or global frequency scaling of the configured base
 * geometry. A ratio of 65536 is unity; 98304 is +perfect fifth (3:2).
 * Frames zero applies immediately. Positive duration uses samplewise ramps.
 * Reject the entire request if any destination would exceed its allocation. */
int bg_vector_delays(bg_vector_mesh *m,const uint32_t *delay_q16,uint16_t frames);
int bg_vector_shift(bg_vector_mesh *m,uint32_t ratio_q16,uint16_t frames);
/* Contractive vector rotation. out has at least count signed 32-bit entries;
 * input has count int16 values. */
void bg_vector_scatter(const bg_vector_mesh *m,const int16_t *input,int32_t *out);
/* One sample. Both arrays have count entries; either may be null.
 * Taps are incoming travelling samples. All lines read before any writes. */
void bg_vector_tick(bg_vector_mesh *m,const int16_t *excitation,int16_t *taps);
#endif
