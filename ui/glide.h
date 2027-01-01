/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BG_GLIDE_H
#define BG_GLIDE_H
#include <stdint.h>
#define BG_GLIDE_MIN 1600
static inline int32_t bg_glide_ticks(int32_t value){
    return 30+value*(value/128)/2796;
}
#endif
