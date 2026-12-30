/* SPDX-License-Identifier: GPL-3.0-only
 * Polynomial band-limited step (polyBLEP, the usual two-sample form of
 * Valimaki and Huovilainen). A jump that falls between two samples otherwise
 * folds back as tones that belong to no note. */
#ifndef BG_BLEP_H
#define BG_BLEP_H
#include <stdint.h>
/* What to subtract from a saw that climbs from -32768 to 32767 and drops as the
 * phase wraps. For a rising step of a square: add it. Divides only next to a step. */
static inline int32_t bg_blep(uint32_t phase,uint32_t step){
    if(step<UINT32_C(65536)||step>UINT32_C(0x40000000))return 0;
    if(phase<step){const int32_t t=32768-(int32_t)(phase/(step>>15));return t<0?0:-((t*t)>>15);}
    const uint32_t left=0u-phase;
    if(left<step){const int32_t t=32768-(int32_t)(left/(step>>15));return t<0?0:(t*t)>>15;}
    return 0;
}
#endif
