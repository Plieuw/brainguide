/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BG_TANH_H
#define BG_TANH_H
#include <stdint.h>
/* Nonnegative Q14 magnitude. Linear interpolation to tanh(4). */
static inline int32_t bg_tanh_q14(int32_t y){
    static const uint16_t curve[65]={
        0,1023,2037,3036,4013,4960,5871,6743,7571,8353,
        9087,9771,10406,10993,11533,12027,12478,12888,13260,13595,
        13898,14171,14415,14634,14830,15005,15161,15300,15423,15533,
        15631,15718,15795,15863,15923,15977,16024,16066,16103,16136,
        16165,16190,16213,16233,16251,16266,16280,16292,16303,16312,
        16321,16328,16335,16341,16346,16350,16354,16358,16361,16363,
        16366,16368,16370,16372,16373,
    };
    const int32_t i=y>>10;
    int32_t out=curve[64];
    if(i<64)out=curve[i]+((curve[i+1]-curve[i])*(y&1023)+512)/1024;
    return out;
}
#endif
