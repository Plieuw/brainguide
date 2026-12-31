/* SPDX-License-Identifier: GPL-3.0-only
 * Now and then one comes to have a look, in three dimensions: whoever lives where
 * the model lives. Once in two minutes, past behind the picture and back in front of
 * it, never through it: call it with 0 for work before the picture is drawn, and after
 * that with 2048 bytes to work in. A pure function of model and time. */
#ifndef BG_GUESTS_H
#define BG_GUESTS_H
#include <stdint.h>
void bg_guests_draw(uint8_t frame[1024],unsigned model,uint32_t ms,uint8_t *work);
#endif
