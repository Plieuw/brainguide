/* SPDX-License-Identifier: GPL-3.0-only
 * Grey on a display that only knows on and off, as a newspaper prints it: the
 * threshold of a dot, 0..63. Every bit of its place counts, the lowest most. */
#ifndef BG_RASTER_H
#define BG_RASTER_H
#include <stdint.h>
static inline int32_t bg_raster(int32_t x,int32_t y){
    const int32_t q=x^y;
    return (q&1)<<5|(y&1)<<4|(q&2)<<2|(y&2)<<1|(q&4)>>1|(y&4)>>2;
}
#endif
