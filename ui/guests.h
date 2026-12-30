/* SPDX-License-Identifier: GPL-3.0-only
 * Now and then one comes to have a look, in three dimensions: whoever lives where
 * the model lives. Once in two minutes, for some ten seconds, on top of the
 * picture. A pure function of model and time. */
#ifndef BG_GUESTS_H
#define BG_GUESTS_H
#include <stdint.h>
void bg_guests_draw(uint8_t frame[1024],unsigned model,uint32_t ms);
#endif
