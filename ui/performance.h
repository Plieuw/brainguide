/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BG_PERFORMANCE_H
#define BG_PERFORMANCE_H
#include "vector_display.h"
#include "../core/wind.h"
/* Sample at display rate. Ringing players carry much larger oscillator
 * states than sustained players. Compress both to seven pixels. */
static inline void bg_ui_listen(bg_ui *u,const bg_wind *w){
    const bg_section *s=&w->section;
    const unsigned modal=w->model==BG_SINGING_BOWL||w->model==BG_MANDOLIN||w->model==BG_STEEL_SHEET;
    u->patched=w->panel.patched;
    u->transfer=(uint8_t)(w->exchange>32767?31:w->exchange>0?w->exchange/1024:0);
    for(unsigned i=0;i<3;++i){
        unsigned level=s->active&&i<s->count?(unsigned)s->player[i].level:0;
        level=(level>>(modal?8:0))*((unsigned)s->mix>>8)/128;
        u->voice[i]=(uint8_t)(8*level/(level+1800));
    }
}
#endif
