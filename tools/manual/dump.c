/* SPDX-License-Identifier: GPL-3.0-only
 * Host only. Writes what the manual shows, straight from the firmware's own
 * tables and drawing code: JSON on stdout, screens (1024 bytes each) to argv[1]. */
#include "core/wind.c" /* for the static tables */
#include "ui/vector_display.h"
#include "ui/splash.h"
#include "ui/guests.h"
#include <stdio.h>
static bg_ui ui;static bg_wind wind;
static void screen(FILE *f,unsigned m,const int16_t knob[4],const int16_t *space,unsigned energy){
    bg_ui_input in={{0},{0},(uint16_t)energy,(uint8_t)m,2,0,{0},0,0,0,0};int8_t surface[81];
    for(unsigned k=0;k<4u;++k)in.knob[k]=in.dial[k]=knob[k];
    if(space){in.shift=1;for(unsigned k=0;k<4u;++k)in.space[k]=space[k];}
    if(m>=BG_MODEL_COUNT){
        bg_wind_init(&wind,96000);bg_wind_select(&wind,m);bg_wind_note(&wind,bg_wind_info(m)->pitch_millihz);
        for(unsigned i=0;i<3000u;++i)(void)bg_wind_tick(&wind);
        bg_solid_shape(&wind.solid,surface);in.surface=surface;
    }
    bg_ui_init(&ui);for(unsigned i=0;i<70u;++i){ui.path=ui.spin=0;bg_ui_begin(&ui,&in,33);while(bg_ui_raster(&ui,64)){}}
    fwrite(ui.frame,1,1024,f);
}
/* 0 asleep, 1 awake, 2 just hit far too hard. */
static void mood(FILE *f,unsigned m,int how){
    bg_ui_input in={{0},{0},0,(uint8_t)m,2,0,{0},0,0,0,0};static const int8_t still[81];static int8_t bent[81];in.surface=still;bg_ui_init(&ui);
    for(unsigned i=0;i<73u;++i){
        if(i==71u&&how==2){in.energy=65535;in.effort=32767;for(unsigned k=0;k<81u;++k)bent[k]=40;in.surface=bent;}
        if(i>=20u&&how==1)in.energy=9000;
        ui.path=ui.spin=0;bg_ui_begin(&ui,&in,33);while(bg_ui_raster(&ui,64)){}
    }
    fwrite(ui.frame,1,1024,f);
}
/* Out for a walk: so many pixels from the middle, so many ms into a turn. */
static void walk(FILE *f,unsigned m,unsigned pixels,unsigned spin,int gill){
    bg_ui_input in={{0},{0},7000,(uint8_t)m,2,0,{0},0,0,0,(int16_t)gill};bg_ui_init(&ui);
    for(unsigned i=0;i<62u;++i){ui.path=pixels*24000u;ui.spin=spin;bg_ui_begin(&ui,&in,i?33u:1u);while(bg_ui_raster(&ui,64)){}}
    fwrite(ui.frame,1,1024,f);
}
/* Somebody comes to have a look, so many ms after coming in. */
static void visit(FILE *f,unsigned m,unsigned when){
    bg_ui_input in={{0},{0},5000,(uint8_t)m,2,0,{0},0,0,0,0};bg_ui_init(&ui);
    for(unsigned i=0;i<62u;++i){ui.path=ui.spin=0;bg_ui_begin(&ui,&in,33);while(bg_ui_raster(&ui,64)){}}
    bg_guests_draw(ui.frame,m,40000u+when);
    fwrite(ui.frame,1,1024,f);
}
int main(int argc,char **argv){
    FILE *f=argc==2?fopen(argv[1],"wb"):0;if(!f)return 2;
    puts("{\"models\":[");
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        int16_t k4[4]={0,0,0,0};screen(f,m,k4,0,12000);
        printf("%s{\"name\":\"%s\",\"synced\":%d,\"hz\":%.1f,\"string\":\"%s\",\"body\":\"%s\",\"sources\":[",m?",":"",bg_wind_info(m)->name,bg_wind_synced(m),bg_wind_info(m)->pitch_millihz/1000.,bg_wind_material(m,0),bg_wind_material(m,1));
        for(unsigned i=0;i<2u;++i){const source *s=&sources[m][i];printf("%s[\"%s\",%u,%u]",i?",":"",bg_wind_source_name(m,i),s->a,s->b);}
        printf("],\"gill\":%u,\"fold\":[%d,%d,%d],\"bonds\":[",gills[m].kind,creases[m].left||creases[m].right?(int)creases[m].knob:-1,creases[m].left,creases[m].right);
        for(unsigned i=0;i<BG_KNOTS;++i)printf("%s%u",i?",":"",bonds[m][i].pair);
        printf("],\"climb\":[%d,%d],\"knobs\":[",worlds[m].to[2][2].target==W_SHIFT?worlds[m].to[2][2].low*tempers[m].drift/100:0,worlds[m].to[2][2].target==W_SHIFT?worlds[m].to[2][2].high*tempers[m].drift/100:0);
        for(unsigned k=0;k<BG_KNOBS;++k){
            printf("%s{\"name\":\"%s\",\"to\":[",k?",":"",macros[m][k].name);
            for(unsigned r=0,any=0;r<3u;++r)if(macros[m][k].to[r].low||macros[m][k].to[r].high)printf("%s[%u,%d,%d]",any++?",":"",macros[m][k].to[r].target,macros[m][k].to[r].low,macros[m][k].to[r].high);
            printf("]}");
            for(int end=-1;end<2;end+=2){k4[k]=(int16_t)(end*30000);screen(f,m,k4,0,12000);}
            k4[k]=0;
        }
        puts("]}");
    }
    puts("]}");
    static const int16_t rooms[3][4]={{4000,16384,4000,8000},{16384,16384,16384,16384},{30000,26000,31000,30000}};
    const int16_t none[4]={0,0,0,0};
    for(unsigned i=0;i<3u;++i)screen(f,0,none,rooms[i],9000);
    for(int i=0;i<3;++i)mood(f,28,i);
    static const uint16_t film[6]={2350,6500,7750,11500,15050,16500};
    for(unsigned i=0;i<6u;++i){static uint8_t frame[1024];(void)bg_splash_draw(frame,film[i]);fwrite(frame,1,1024,f);}
    static const uint8_t who[6]={2,27,28,1,3,25};static const uint16_t far[6]={8,0,30,40,0,0},turn[6]={0,6680,0,0,0,0};
    for(unsigned i=0;i<6u;++i)walk(f,who[i],far[i],turn[i],0);
    static const uint8_t organ[4]={6,23,1,20};
    for(unsigned i=0;i<4u;++i)for(int k=-1;k<2;k+=2)walk(f,organ[i],0,0,k*(i==1u?21000:27000));
    static const uint8_t host[8]={0,14,23,25,9,1,24,28};static const uint16_t when[8]={7600,6700,6900,7300,7300,6300,3400,9400};
    for(unsigned i=0;i<8u;++i)visit(f,host[i],when[i]);
    return fclose(f)!=0;
}
