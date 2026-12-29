/* SPDX-License-Identifier: GPL-3.0-only */
#include "allpass.h"
#include <limits.h>

#define ONE INT64_C(1073741824)
#define PI_Q30 UINT64_C(3373259426)
#define SCALE INT64_C(65536)

void bg_allpass_clear(bg_allpass *ap)
{
    ap->x1_q16 = 0;
    ap->y1_q16 = 0;
}

/* H(z) = (a + z^-1) / (1 + a z^-1).
 * Prewarp k=tan(pi*fc/fs), using a 5th-order expansion on [0,pi/8].
 * This runs only at init/control rate; no libm or floating point. */
int bg_allpass_set_corner(bg_allpass *ap, uint32_t fs_hz, uint32_t corner_millihz)
{
    if (fs_hz < 8000u || fs_hz > 192000u ||
        corner_millihz < 10000u || corner_millihz > fs_hz * 125u)
        return 0;
    const uint64_t denominator = (uint64_t)fs_hz * 1000u;
    const uint64_t t = ((uint64_t)corner_millihz * PI_Q30 + denominator/2u) / denominator;
    const uint64_t t2 = (t*t + ONE/2) >> 30;
    const uint64_t t3 = (t*t2 + ONE/2) >> 30;
    const uint64_t t5 = (t3*t2 + ONE/2) >> 30;
    const int64_t k = (int64_t)(t + t3/3u + 2u*t5/15u);
    ap->coefficient_q30 = (int32_t)(((k-ONE)*ONE)/(k+ONE));
    return 1;
}

int bg_allpass_init(bg_allpass *ap, uint32_t fs_hz, uint32_t corner_millihz)
{
    ap->coefficient_q30 = 0;
    bg_allpass_clear(ap);
    return bg_allpass_set_corner(ap, fs_hz, corner_millihz);
}

int16_t bg_allpass_tick(bg_allpass *ap, int16_t input)
{
    /* y = x[n-1] + a (x[n] - y[n-1]).
     * 64-bit intermediates prevent overflow with full-range input;
     * clamp only on actual out-of-range feedback transients. */
    const int32_t x = (int32_t)((int64_t)input*SCALE);
    const int64_t product = (int64_t)ap->coefficient_q30*((int64_t)x-ap->y1_q16);
    int64_t y = ap->x1_q16 + (product + (product >= 0 ? ONE/2 : -ONE/2))/ONE;
    if (y > INT32_MAX) y = INT32_MAX;
    if (y < INT32_MIN) y = INT32_MIN;
    ap->x1_q16 = x;
    ap->y1_q16 = (int32_t)y;
    int64_t out = (y+(y>=0 ? SCALE/2 : -SCALE/2))/SCALE;
    if (out > INT16_MAX) out = INT16_MAX;
    if (out < INT16_MIN) out = INT16_MIN;
    return (int16_t)out;
}
