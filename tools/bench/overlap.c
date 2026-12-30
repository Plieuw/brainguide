/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: every model at noon, at each knob end and at 32 random settings,
 * at the pitch (mHz) in argv[1], from model argv[2] up to argv[3], averaged to 48 kHz, to stdout. Read by overlap.py. */
#include <stdio.h>
#include <stdlib.h>
#include "core/wind.h"
static bg_wind w;static int16_t x[52800];
int main(int c,char**v){unsigned f=atoi(v[1]);srand(getenv("BG_SEED")?(unsigned)atoi(getenv("BG_SEED")):5);static int16_t S[41][4];
for(int s=1;s<41;s++)for(int k=0;k<4;k++){double u=s<9?((s-1)/2==k?((s-1)&1?1:-1):0):rand()/(double)RAND_MAX*2-1;S[s][k]=k==3?u*32767:16384+u*16383;}
S[0][0]=S[0][1]=S[0][2]=16384;S[0][3]=0;
for(int m=atoi(v[2]);m<atoi(v[3]);m++)for(int s=0;s<(c>4?atoi(v[4]):41);s++){bg_wind_init(&w,96000);bg_panel p;bg_panel_center(&p);p.alive=getenv("BG_LIVE")!=NULL;for(int k=0;k<4;k++)p.knob[k]=S[s][k];bg_wind_panel(&w,&p);bg_wind_select(&w,m);if(!bg_wind_note(&w,f))return 3;
for(int i=0;i<52800;i++){if(i==40800)bg_wind_controls(&w,23500,16384,0);const int a=bg_wind_tick(&w).out1;x[i]=(a+bg_wind_tick(&w).out1)/2;}fwrite(x,2,52800,stdout);}}
