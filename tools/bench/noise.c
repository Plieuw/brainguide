/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: every model as the module plays it (alive), at noon, with one knob half
 * way and at its end, with random knobs, played hard, and with the attenuverters open.
 * Models argv[1] up to argv[2], to stdout at 48 kHz. Read by noise.py. */
#include <stdio.h>
#include <stdlib.h>
#include "core/wind.h"
#define SETS 51
static bg_wind w;static int16_t x[28800];
int main(int c,char**v){
    static int S[SETS][7];srand(5);(void)c;
    for(int s=0;s<SETS;s++){
        for(int k=0;k<7;k++)S[s][k]=0;
        S[s][6]=23500;
        if(s>=1&&s<17)S[s][(s-1)/4]=((s-1)&1?32767:-32767)/((s-1)&2?1:2);
        else if(s>=17&&s<33)for(int k=0;k<4;k++)S[s][k]=(int)((rand()/(double)RAND_MAX*2-1)*24000);
        else if(s>=33&&s<36)S[s][6]=(const int[]){27000,30000,32767}[s-33];
        else if(s>=36&&s<40)S[s][4+(s-36)/2]=(s&1?24000:-24000);
        else if(s>=40){for(int k=0;k<6;k++)S[s][k]=(int)((rand()/(double)RAND_MAX*2-1)*(k<4?20000:12000));S[s][6]=24000+rand()%7000;}
    }
    for(int m=atoi(v[1]);m<atoi(v[2]);m++)for(int s=0;s<SETS;s++){
        bg_wind_init(&w,96000);bg_panel p;bg_panel_center(&p);p.alive=1;
        for(int k=0;k<3;k++)p.knob[k]=16384+S[s][k]/2;
        p.knob[3]=S[s][3];p.timbre_amount=S[s][4];p.morph_amount=S[s][5];
        bg_wind_panel(&w,&p);bg_wind_select(&w,m);bg_wind_controls(&w,S[s][6],16384,1);if(!bg_wind_note(&w,146832))return 3;
        for(int i=0;i<4800;i++)bg_wind_tick(&w),bg_wind_tick(&w);
        for(int i=0;i<28800;i++){const int a=bg_wind_tick(&w).out1;x[i]=(int16_t)((a+bg_wind_tick(&w).out1)/2);}
        fwrite(x,2,28800,stdout);
    }
    return 0;
}
