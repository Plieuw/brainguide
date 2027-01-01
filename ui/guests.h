/* SPDX-License-Identifier: GPL-3.0-only
 * Now and then one comes to have a look, in three dimensions: whoever lives where
 * the model lives. It passes either behind the picture or in front of it, never
 * through it: call it with 0 for work before the picture is drawn, and after
 * that with 2048 bytes to work in. A pure function of model and time. */
#ifndef BG_GUESTS_H
#define BG_GUESTS_H
#include <stdint.h>
void bg_guests_draw(uint8_t frame[1024],unsigned model,uint32_t ms,uint8_t *work);
/* The same at a chosen moment t of a visit. luck: bit 0 in front, 1 to the right, from 2 who of
 * three, from 4 how high, and whether a beetle has its ball. */
void bg_guests_pass(uint8_t frame[1024],unsigned model,unsigned luck,int32_t t,uint8_t *work);
#endif
