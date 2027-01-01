/* SPDX-License-Identifier: GPL-3.0-only
 * Browser simulator: the firmware's own engine and display, as WebAssembly. */
#include "../ui/vector_display.h"
#include "../core/wind.h"
#define OUT(name) __attribute__((export_name(#name))) name
void *memset(void *to,int v,__SIZE_TYPE__ n);
void *memcpy(void *restrict to,const void *restrict from,__SIZE_TYPE__ n);
void *memset(void *to,int v,__SIZE_TYPE__ n){unsigned char *d=to;while(n--)*d++=(unsigned char)v;return to;}
void *memcpy(void *restrict to,const void *restrict from,__SIZE_TYPE__ n){unsigned char *d=to;const unsigned char *s=from;while(n--)*d++=*s++;return to;}
static bg_wind w;
static bg_panel p;
static bg_space space;static int room[4]={11000,21000,10000,6500},shifted;
static bg_ui ui,tile[BG_ALL_MODELS];
static float left[16384],right[16384];
static int loudest,tuned,turned[3];
/* As in ui/controls.c without cables: a wide middle is nothing. */
static int snapped(int v){const int m=v<0?-v:v;if(m<4915)return 0;const int y=(m-4915)*32767/(32767-4915);return v<0?-y:y;}
void OUT(start)(void);int OUT(choose)(unsigned m);void OUT(knob)(unsigned k,int v);
void OUT(amount)(unsigned k,int v);void OUT(level)(int v);int OUT(note)(unsigned millihz);
int OUT(bend)(unsigned millihz);void OUT(gate)(int on);void OUT(dial)(int v);void OUT(reverb)(unsigned k,int v);void OUT(shift)(int on);void OUT(render)(unsigned n);
float *OUT(out)(int c);const uint8_t *OUT(display)(unsigned ms);const uint8_t *OUT(thumb)(unsigned m,unsigned ms,unsigned energy);
const char *OUT(name)(unsigned m);const char *OUT(knobname)(unsigned m,unsigned k);const char *OUT(sourcename)(unsigned m,unsigned k);const char *OUT(material)(unsigned m,int body);
unsigned OUT(pitch)(unsigned m);unsigned OUT(notes)(void);
static void rooms(void){bg_space_set(&space,room[0],room[2],room[1],room[3]);}
void reverb(unsigned k,int v){if(k<4u){room[k]=v;rooms();}}
void shift(int on){shifted=on;}
void start(void){bg_wind_init(&w,96000);bg_space_init(&space);w.space=&space;rooms();bg_panel_center(&p);p.alive=1;bg_wind_panel(&w,&p);bg_ui_init(&ui);for(unsigned m=0;m<BG_ALL_MODELS;++m)bg_ui_init(&tile[m]);}
int choose(unsigned m){return bg_wind_select(&w,m);}
void knob(unsigned k,int v){if(k<BG_KNOBS){if(k==BG_KNOB_BITE){turned[2]=snapped(v);v=turned[2]/2;}p.knob[k]=(int16_t)v;bg_wind_panel(&w,&p);}}
void amount(unsigned k,int v){k=k!=0;v=turned[k]=snapped(v);v=(v<0?-1:1)*(int)((long long)v*v/32767/4);if(k)p.morph_amount=(int16_t)v;else p.timbre_amount=(int16_t)v;bg_wind_panel(&w,&p);}
void level(int v){p.level=(int16_t)v;bg_wind_panel(&w,&p);}
int note(unsigned f){return bg_wind_note(&w,f);}
int bend(unsigned f){return bg_wind_pitch(&w,f);}
void dial(int v){tuned=v;}
void gate(int on){bg_wind_controls(&w,p.level,16384,on);}
void render(unsigned n){
    if(n>16384u)n=16384u;
    for(unsigned i=0;i<n;++i){
        const bg_frame f=bg_wind_tick(&w);
        left[i]=(float)f.out1/20000.f;right[i]=(float)f.out2/20000.f;
        const int a=f.out1<0?-f.out1:f.out1;if(a>loudest)loudest=a;
    }
}
float *out(int c){return c?right:left;}
static const uint8_t *draw(bg_ui *u,const bg_ui_input *in,unsigned ms){bg_ui_begin(u,in,ms);while(bg_ui_raster(u,64)){}bg_ui_sign(u);return u->frame;}
const uint8_t *display(unsigned ms){
    bg_ui_input in;for(unsigned k=0;k<BG_KNOBS;++k){
        in.knob[k]=(int16_t)bg_wind_knob_alive(&w,k);
        const int d=k==BG_KNOB_BITE?turned[2]:2*(p.knob[k]-16384);in.dial[k]=(int16_t)(d>32767?32767:d<-32767?-32767:d);
    }
    in.dial[4]=(int16_t)tuned;in.dial[5]=(int16_t)turned[0];in.dial[6]=(int16_t)turned[1];
    static int8_t surface[81];in.effort=w.effort;in.gliss=0;in.beat=0;for(unsigned k=0;k<5u;++k)in.ring[k]=(uint16_t)bg_wind_string(&w,k);in.space[4]=0;in.surface=0;in.gill=(int16_t)bg_wind_gill(&w);in.shift=(uint8_t)shifted;for(unsigned k=0;k<4u;++k)in.space[k]=(int16_t)room[k];
    if(w.model>=BG_MODEL_COUNT){bg_solid_shape(&w.solid,surface);in.surface=surface;}
    in.energy=(uint16_t)loudest;loudest=0;in.model=w.model;in.notes=(uint8_t)bg_wind_notes(&w);
    return draw(&ui,&in,ms);
}
const uint8_t *thumb(unsigned m,unsigned ms,unsigned energy){
    if(m>=BG_ALL_MODELS)m=0;
    const bg_ui_input in={{0,0,0,0},{0,0,0,0,0,0,0},(uint16_t)energy,(uint8_t)m,2,0,{0,0,0,0},0,0,0,0,0,0,{0}};
    const uint8_t *f=draw(&tile[m],&in,ms);tile[m].label_ms=0;return f;
}
const char *name(unsigned m){const bg_wind_preset *i=bg_wind_info(m);return i?i->name:"";}
const char *knobname(unsigned m,unsigned k){return bg_wind_knob_name(m,k);}
const char *sourcename(unsigned m,unsigned k){return bg_wind_source_name(m,k);}
const char *material(unsigned m,int body){return bg_wind_material(m,body);}
unsigned pitch(unsigned m){const bg_wind_preset *i=bg_wind_info(m);return i?i->pitch_millihz:0;}
unsigned notes(void){return bg_wind_notes(&w);}
