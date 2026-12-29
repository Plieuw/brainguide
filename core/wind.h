/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BRAINGUIDE_WIND_H
#define BRAINGUIDE_WIND_H
#include "sine.h"
#ifdef __cplusplus
extern "C" {
#endif
#define BG_WIND_RATE UINT32_C(48000)
#define BG_WIND_CAPACITY 2048u
#define BG_WIND_MODELS 10u
enum bg_wind_model {
    BG_TRUMPET, BG_TROMBONE, BG_FLUGELHORN, BG_TUBA,
    BG_RECORDER, BG_PANFLUTE, BG_CLARINET, BG_TRANSVERSE_FLUTE,
    BG_BRASS_REED, BG_BREATH_PRISM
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
    int16_t ring[BG_WIND_CAPACITY];
    uint32_t delay_q16;
    uint16_t write;
    int16_t previous, filtered;
} bg_wind_bore;
typedef struct {
    bg_wind_bore bore[2];
    bg_allpass spatial;
    uint32_t phase, step, rng, rate, pitch_millihz;
    int32_t breath_q8;
    int32_t exc_x, exc_y;
    int32_t dc_x, dc_y;
    int16_t pressure, color, previous_out, jet;
    uint8_t model, gate;
} bg_wind;
const bg_wind_preset *bg_wind_info(unsigned model);
int bg_wind_init(bg_wind *w, uint32_t rate);
int bg_wind_select(bg_wind *w, unsigned model);
int bg_wind_pitch(bg_wind *w, uint32_t millihz);
void bg_wind_controls(bg_wind *w, int16_t pressure, int16_t color, int gate);
bg_frame bg_wind_tick(bg_wind *w);
#ifdef __cplusplus
}
#endif
#endif
