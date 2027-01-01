/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: a model as it is played on the module, ten seconds at 48 kHz in stereo, to stdout.
 * Arguments: the model and the scene. 0: knobs at noon, two strokes a second; 1: at noon with nothing plugged in;
 * 2 and on: the knobs anywhere; 10 to 16: at noon, struck, on C1 to C7 only, four seconds. See level_models.py. */
#include "ui/controls.h"
#include "dsp/space.h"
#include <stdio.h>
#include <stdlib.h>
static bg_wind w;static bg_controls c;static bg_space sp;
int main(int n,char**v){const int m=atoi(v[1]),s=atoi(v[2]);(void)n;srand(s*77+5);bg_wind_init(&w,96000);bg_space_init(&sp);w.space=&sp;bg_controls_init(&c);c.anchor=c.wanted=m;
uint16_t in[BG_INPUTS];for(int i=0;i<BG_INPUTS;i++)in[i]=32768;if(s>1&&s<10){in[BG_IN_TIMBRE]=6000+rand()%53000;in[BG_IN_MORPH]=6000+rand()%53000;in[BG_IN_HARMONICS]=6000+rand()%53000;in[BG_IN_FM_AMOUNT]=6000+rand()%53000;}
static const int N[5]={0,-12,7,12,-5};
for(int b=0;b<(s<10?15000:6000)+300;b++){int q=b<300?0:b-300;in[BG_IN_VOCT]=(uint16_t)(46810-(s<10?N[q/3000%5]:(s-12)*12)*546);in[BG_IN_TRIG]=s!=1&&q%750<375&&b>=300?20000:60000;
unsigned x=bg_controls_update(&c,&w,in,s!=1?BG_JACK_TRIG:0);if(x!=w.model){bg_wind_select(&w,x);bg_controls_selected(&c,&w);}bg_frame o[64];bg_wind_run(&w,o,64);if(b<300)continue;
for(int i=0;i<64;i+=2){int16_t f[2]={(int16_t)((o[i].out1+o[i+1].out1)/2),(int16_t)((o[i].out2+o[i+1].out2)/2)};fwrite(f,2,2,stdout);}}
if(w.model!=(unsigned)m)return 1;}
