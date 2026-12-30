/* SPDX-License-Identifier: GPL-3.0-only
 * Host-only, original model auditions. One articulated test tone per model.
 * WAVE PCM16 little endian, interleaved direct/all-pass stereo. */
#include "../core/wind.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static bg_wind w;
static void u16(FILE *f,uint16_t v){fputc(v&255,f);fputc(v>>8,f);}
static void u32(FILE *f,uint32_t v){u16(f,(uint16_t)v);u16(f,(uint16_t)(v>>16));}
int main(int argc,char **argv){
    if(argc!=2&&argc!=3)return 2;
    const int expressive=argc==3&&!strcmp(argv[2],"expressive");
    if(argc==3&&!expressive)return 2;
    const unsigned frames=BG_WIND_RATE*2u;
    const char *names[]={"stentor","earthworm","jellyfish","anemone","diatom","xylem","paramecium","tadpoles","lamprey","vocal-folds","fern","neuron","tree-rings","roots","cochlea","feather","moth","amoeba","mitosis","mycelium","heart","fishbone","tortoise","flytrap","dandelion","toadstool","sunflower","manta","beetle","tendril"};
    if(!bg_wind_init(&w,BG_WIND_RATE))return 2;
    for(unsigned m=0;m<(expressive?BG_MODEL_COUNT:BG_ALL_MODELS);++m){
        char path[512];
        if(snprintf(path,sizeof path,"%s/%02u-%s.wav",argv[1],m+1,names[m])>=(int)sizeof path)return 2;
        FILE *f=fopen(path,"wb");if(!f)return 2;
        fwrite("RIFF",1,4,f);u32(f,36+frames*4);fwrite("WAVEfmt ",1,8,f);u32(f,16);u16(f,1);u16(f,2);
        u32(f,BG_WIND_RATE);u32(f,BG_WIND_RATE*4u);u16(f,4);u16(f,16);fwrite("data",1,4,f);u32(f,frames*4);
        bg_panel p;bg_panel_center(&p);p.alive=1;bg_wind_panel(&w,&p); /* as in the module: the creature moves */
        bg_wind_select(&w,m);
        const uint32_t pitch=bg_wind_info(m)->pitch_millihz;
        const int plucked=m==BG_GUITAR||m==BG_SITAR||m==BG_MANDOLIN||m==BG_HOLLYWOOD_BOOMBASS||m==BG_GRAVITY_HARP||m==BG_SINGING_BOWL;
        const unsigned bend=plucked?BG_WIND_RATE/16u:BG_WIND_RATE/3u;
        for(unsigned n=0;n<frames;++n){
            if(expressive){
                if(n==0)bg_wind_controls(&w,18000,6500,1);
                if(n==bend&&!bg_wind_glide(&w,pitch*3u/2u,180u))return 2;
                if(n==BG_WIND_RATE/2u)bg_wind_controls(&w,27000,27000,1);
                if(n==BG_WIND_RATE*3u/4u)bg_wind_retrigger(&w);
                if(n==BG_WIND_RATE&&!bg_wind_glide(&w,pitch,220u))return 2;
                if(n==BG_WIND_RATE*3u/2u)bg_wind_controls(&w,22000,12000,0);
            }else if((n&255u)==0){
                unsigned t=n<BG_WIND_RATE?n:BG_WIND_RATE;
                int pressure=m<BG_WIND_MODELS?15000+(int)(8500u*t/BG_WIND_RATE):23500;
                bg_wind_controls(&w,(int16_t)pressure,16384,n<BG_WIND_RATE*5u/4u);
            }
            bg_frame b=bg_wind_tick(&w);u16(f,(uint16_t)b.out1);u16(f,(uint16_t)b.out2);
        }
        int failed=ferror(f);failed|=fclose(f)!=0;if(failed)return 2;
    }
    puts(expressive?"Rendered twenty expressive waveguide auditions.":"Rendered thirty original model test tones.");
}
