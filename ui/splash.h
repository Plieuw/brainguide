/* SPDX-License-Identifier: GPL-3.0-only
 * The little film at power on: what floats in the water makes a brain, which swims
 * like a jellyfish, and the name comes up below it. Five seconds, in the same greys
 * and with the same visitors as the models.
 * A pure function of time; it keeps nothing and owns nothing. */
#ifndef BG_SPLASH_H
#define BG_SPLASH_H
#include <stdint.h>
/* 128 x 64 pixels in page order, bit 0 on top. Returns zero once it is over. */
int bg_splash_draw(uint8_t frame[1024],uint32_t ms);
#endif
