/* SPDX-License-Identifier: GPL-3.0-only
 * The little film at power on: gnats make a brain, ants carry the name in, a
 * bumblebee brings the maker, and the rest of the garden comes to look.
 * A pure function of time; it keeps nothing and owns nothing. */
#ifndef BG_SPLASH_H
#define BG_SPLASH_H
#include <stdint.h>
/* 128 x 64 pixels in page order, bit 0 on top. Returns zero once it is over. */
int bg_splash_draw(uint8_t frame[1024],uint32_t ms);
/* The small ones who live with a model, on top of its picture. loud 0..65535. */
void bg_guests_draw(uint8_t frame[1024],unsigned model,uint32_t ms,uint32_t loud);
#endif
