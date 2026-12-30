/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/vector_display.h"
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bg_ui u;
static uint8_t keep[BG_ALL_MODELS][1024];
static unsigned lit(const uint8_t *f){unsigned n=0;for(unsigned i=0;i<1024;++i)for(unsigned k=0;k<8;++k)n+=(f[i]>>k)&1u;return n;}
static unsigned differ(const uint8_t *a,const uint8_t *b){unsigned n=0;for(unsigned i=0;i<1024;++i)for(unsigned k=0;k<8;++k)n+=((a[i]^b[i])>>k)&1u;return n;}
static int roam;   /* zero: hold the travellers in the middle, to compare pictures */
static void frames(bg_ui_input *in,unsigned n){while(n--){if(!roam)u.path=u.spin=0;bg_ui_begin(&u,in,33);while(bg_ui_raster(&u,8)){}}}
int main(void){
    unsigned most=0,least=9999,moved=9999,turned=9999;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_ui_input in={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0};
        bg_ui_init(&u);frames(&in,1);
        assert(u.label==5&&u.count>u.scene);          /* model name first */
        frames(&in,60);assert(!u.label_ms&&u.count==u.scene);
        memcpy(keep[m],u.frame,1024);
        const unsigned n=lit(u.frame);assert(n>120&&n<5500);
        if(n<least)least=n;
        frames(&in,8);unsigned d=differ(keep[m],u.frame);assert(d>60);if(d<moved)moved=d;
        for(unsigned k=0;k<4;++k){                    /* each knob reshapes the scene */
            bg_ui_input a={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0},b=a;static uint8_t plain[1024];
            b.knob[k]=b.dial[k]=26000;
            bg_ui_init(&u);frames(&a,75);memcpy(plain,u.frame,1024);
            bg_ui_init(&u);frames(&a,1);frames(&b,1);assert(u.label==k&&u.label_ms);frames(&b,73);
            d=differ(plain,u.frame);if(d<=25)printf("%s knob %u only %u pixels\n",bg_wind_info(m)->name,k,d);
            assert(d>25);if(d<turned)turned=d;
        }
        in.dial[4]=9000;frames(&in,1);assert(u.label==4&&u.label_ms); /* FREQ says Tune */
        in.knob[0]=20000;frames(&in,60);assert(!u.label_ms);          /* CV moves the picture, not the label */
        bg_ui_notice(&u,"NO CAL");frames(&in,2);assert(u.label==6&&u.count>u.scene);
        frames(&in,70);assert(!u.label_ms&&!u.notice);
        in.shift=1;in.space[0]=9000;frames(&in,2);assert(u.label==7);in.space[0]=20000;frames(&in,2);assert(u.label==8);in.space[4]=9000;in.gliss=1;frames(&in,2);assert(u.label==14);
        in.shift=0;frames(&in,70);assert(!u.label_ms);
        for(unsigned c=0;c<64;++c){                   /* corners stay inside the buffers */
            for(unsigned k=0;k<4;++k)in.knob[k]=(int16_t)((c>>k)&1u?32767:-32767);
            in.energy=(uint16_t)(c&16u?65535:0);in.notes=(uint8_t)(c&32u?255:0);frames(&in,6);
            assert(u.scene<=BG_UI_SEGMENTS&&u.count<=BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS);
            if(u.scene>most)most=u.scene;
        }
    }
    /* What is rooted keeps its foot still, however LEVEL is moved. */
    {
        static const struct {uint8_t model,x,y,w,h;} foot[]={{3,40,58,48,3},{10,48,58,12,3},{13,0,9,128,1},{23,54,58,18,3},{24,59,59,10,2},{25,59,58,9,3},{29,14,26,6,16}};
        for(unsigned r=0;r<sizeof foot/sizeof foot[0];++r){
            bg_ui_input in={{0,0,0,0},{0,0,0,0,0},0,foot[r].model,1,0,{0,0,0,0},0,0,0,0,0};
            bg_ui_init(&u);frames(&in,70);memcpy(keep[0],u.frame,1024);unsigned on=0,off=0;
            for(unsigned i=0;i<400;++i){
                in.energy=(uint16_t)(i%40<20?16000:0);in.effort=(int16_t)((int)(i*5000%65534)-32767);frames(&in,1);
                for(unsigned y=foot[r].y;y<foot[r].y+(unsigned)foot[r].h;++y)for(unsigned x=foot[r].x;x<foot[r].x+(unsigned)foot[r].w;++x){
                    const unsigned n=y/8*128+x,b=y%8;on+=(keep[0][n]>>b)&1u;off+=((keep[0][n]^u.frame[n])>>b)&1u;
                }
            }
            printf("%s: foot %u pixels, %u changed in 400 frames\n",bg_wind_info(foot[r].model)->name,on/400u,off);
            assert(on>400u*2u&&off*20u<on);
        }
    }
    /* Whoever can move goes round and is never quite gone; the rest stays put. */
    unsigned travellers=0,spinners=0;roam=1;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_ui_input in={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0};unsigned fewest=9999,rounds=0,turns=0;
        bg_ui_init(&u);frames(&in,60);
        for(unsigned i=0;i<6000;++i){
            const uint32_t was=u.path,then=u.spin;frames(&in,1);
            const unsigned n=lit(u.frame);if(n<fewest)fewest=n;
            rounds+=u.path<was;turns+=u.spin<then;
        }
        if(!rounds)continue;
        ++travellers;printf("%s: %u rounds, %u turns, %u pixels at least\n",bg_wind_info(m)->name,rounds,turns,fewest);
        spinners+=turns>1;assert(rounds>2&&fewest>12);
    }
    assert(travellers==12&&spinners==12);
    for(unsigned a=0;a<BG_ALL_MODELS;++a)for(unsigned b=0;b<a;++b)assert(differ(keep[a],keep[b])>250);
    /* Grey: a big round body has light and dark sides and much in between; louder is lighter. */
    {
        unsigned quiet=0,loud=0,shades=0;uint8_t had[65]={0};
        for(int k=0;k<2;++k){
            bg_ui_input in={{0,0,0,0},{0,0,0,0,0},(uint16_t)(k?14000:0),18,1,0,{0,0,0,0},0,0,0,0,0};
            bg_ui_init(&u);frames(&in,90);*(k?&loud:&quiet)=lit(u.frame);
            for(unsigned y=1;y<7;++y)for(unsigned x=2;x<14;++x){unsigned n=0;for(unsigned i=0;i<8;++i)for(unsigned b=0;b<8;++b)n+=(u.frame[y*128+x*8+i]>>b)&1u;had[n]=1;}
        }
        for(unsigned i=1;i<50;++i)shades+=had[i];
        printf("Grey: %u different tiles, %u dots quiet, %u loud\n",shades,quiet,loud);assert(shades>15&&loud>quiet+100);
    }
    printf("Vector display: up to %u lines; at least %u pixels lit, %u moving, %u per knob. Passed.\n",most,least,moved,turned);
}
