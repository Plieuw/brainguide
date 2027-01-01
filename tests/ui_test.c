/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/vector_display.h"
#include "../ui/guests.h"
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
static int on(const uint8_t *f,int x,int y){return x<0||x>127||y<0||y>63?-1:f[y/8*128+x]>>(y%8)&1;}
/* Dots lit in what lies in front, next to which something from behind shines through. */
static unsigned leaks(const uint8_t *alone,const uint8_t *over){
    unsigned n=0;
    for(int y=0;y<64;++y)for(int x=0;x<128;++x)if(on(alone,x,y)>0){
        int bad=!on(over,x,y);
        for(int k=0;k<9;++k)bad|=on(alone,x+k%3-1,y+k/3-1)==0&&on(over,x+k%3-1,y+k/3-1)==1;
        n+=(unsigned)bad;
    }
    return n;
}
/* Nobody is made of glass: the same scene before nothing, and before a white sheet. */
static void solid_(void){
    static uint8_t alone[1024],over[1024],work[2048];
    for(unsigned m=0;m<BG_ALL_MODELS;++m)for(int i=0;i<4;++i){
        const bg_ui_input in={{(int16_t)(i*9000-14000),(int16_t)(14000-i*9000),9000,0},{0},(uint16_t)(i*5000),(uint8_t)m,2,0,{0},0,0,0,0,0,0,{0}};
        for(int k=0;k<2;++k){
            bg_ui_init(&u);u.time=(uint32_t)i*7777u;for(int j=0;j<90;++j){u.path=u.spin=0;bg_ui_begin(&u,&in,33);if(j==89&&k)memset(u.frame,255,1024);while(bg_ui_raster(&u,32)){}}
            memcpy(k?over:alone,u.frame,1024);
        }
        const unsigned n=leaks(alone,over);if(n>lit(alone)/12)fprintf(stderr,"%s: %u of %u leak\n",bg_wind_info(m)->name,n,lit(alone));
        assert(n<=lit(alone)/12);
        if(m==7u)continue;                       /* the tadpoles are enough by themselves */
        const uint32_t ms=3000u+(uint32_t)i*1000u;const unsigned luck=(unsigned)i%3u*4u+3u-(unsigned)i%2u*2u; /* the visitor, in front */
        memset(alone,0,1024);bg_guests_pass(alone,m,luck,(int32_t)ms,work);memset(over,255,1024);bg_guests_pass(over,m,luck,(int32_t)ms,work);
        if(lit(alone)<6||leaks(alone,over))fprintf(stderr,"visitor of %s at %u: %u lit, %u leak\n",bg_wind_info(m)->name,ms,lit(alone),leaks(alone,over));
        assert(lit(alone)>5&&!leaks(alone,over));
    }
    /* The beetle has a ball one time, and then it has not. */
    const bg_ui_input in={{0},{0},5000,28,2,0,{0},0,0,0,0,0,0,{0}};static uint8_t with[1024];
    for(unsigned lap=0;lap<4u;++lap){
        bg_ui_init(&u);for(int j=0;j<60;++j){u.path=u.spin=0;u.lap=(uint8_t)lap;bg_ui_begin(&u,&in,33);while(bg_ui_raster(&u,32)){}}
        if(!lap)memcpy(with,u.frame,1024);
        assert(lap%3u?differ(with,u.frame)>600u:differ(with,u.frame)==0);
    }
}
/* Fern, tree, roots, amoeba, dividing cell, mycelium, liberty caps, sunflower, tendril. The flytrap
 * is a plant too, but it snaps. */
static int patient(unsigned m){return m==10u||m==12u||m==13u||m==17u||m==18u||m==19u||m==25u||m==26u||m==29u;}
/* Everything lives at its own pace, whatever is played: angle units a second. */
static uint32_t lived(unsigned m,uint16_t energy){
    bg_ui_input in={{0},{0},energy,(uint8_t)m,1,0,{0},0,0,0,0,0,0,{0}};bg_ui_init(&u);frames(&in,60);
    const uint32_t was=u.turn;frames(&in,300);return (u.turn-was)*10u/99u;
}
static void pace_(void){
    const uint32_t rest=lived(20,0)*240u/65536u,driven=lived(20,16384)*240u/65536u,day=65536u/lived(26,0);
    printf("Heart: %u beats a minute, %u when driven; sunflower: a day in %u seconds\n",(unsigned)rest,(unsigned)driven,(unsigned)day);
    assert(rest>=60u&&rest<=80u&&driven>120u&&driven<180u&&day>400u&&lived(26,0)==lived(26,16384));
    { /* a hit shuts the flytrap within a tenth of a second or two; the sunflower does not look up */
        static uint8_t open_[1024];unsigned d[2];
        for(int k=0;k<2;++k){
            bg_ui_input in={{0},{0},0,(uint8_t)(k?26:23),1,0,{0},0,0,0,0,0,0,{0}};bg_ui_init(&u);frames(&in,90);memcpy(open_,u.frame,1024);
            in.energy=16000;frames(&in,3);d[k]=differ(open_,u.frame);
        }
        printf("After a hit: flytrap %u pixels, sunflower %u\n",d[0],d[1]);assert(d[0]>300u&&d[0]>2u*d[1]);
    }
    for(unsigned m=0;m<BG_ALL_MODELS;++m)assert(lived(m,16384)>=lived(m,0)&&(!patient(m)||lived(m,16384)<3000u));
}
/* Tadpoles: silence is spawn, playing makes them grow up, MORPH pushes them on or holds them
 * back, and it runs both ways. Everybody is always there: the list never fills up. */
static void live(bg_ui_input *in,unsigned n){for(unsigned i=0;i<n;++i){frames(in,1);assert(u.scene<BG_UI_SEGMENTS);}}
static void pond_test(void){
    bg_ui_input in={0};in.model=BG_TRANSVERSE_FLUTE;bg_ui_init(&u);
    live(&in,300);assert(!u.grown);
    unsigned grown[3];
    for(int k=-1;k<2;++k){in.energy=9000;in.knob[2]=(int16_t)(k*32767);live(&in,600);grown[k+1]=u.grown;}
    assert(grown[0]>3000&&grown[0]<grown[1]&&grown[1]<grown[2]);
    in.knob[2]=0;in.energy=16384;live(&in,600);assert(u.grown>32000);
    in.shift=1;in.energy=0;live(&in,60);assert(u.grown>32000);in.shift=0;
    live(&in,600);assert(u.grown<100);
    in.energy=16384;live(&in,60);assert(u.grown>0);
    /* The dandelion goes round, faster when played, and lets go of all its seeds. */
    in.model=BG_CRASH;in.energy=0;frames(&in,1);live(&in,300);const unsigned rest=u.grown;assert(rest>1000&&rest<8000);
    in.energy=9000;live(&in,300);assert(u.grown-rest>rest*2);
    unsigned least=999,most=0,laps=0,was=u.grown;
    for(int i=0;i<2400;++i){live(&in,1);if(u.scene<least)least=u.scene;if(u.scene>most)most=u.scene;laps+=u.grown<was;was=u.grown;}
    assert(laps>0&&least<80&&most>250);
    /* Ten live a whole life, at any setting of the knobs, and it goes round. */
    unsigned lives=0;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_ui_input a={0};a.model=(uint8_t)m;bg_ui_init(&u);frames(&a,200);if(!u.grown||m==7u)continue;
        ++lives;static uint8_t at[4][1024];
        for(int k=-1;k<2;++k)for(unsigned loud=0;loud<2;++loud)for(unsigned i=0;i<128;++i){
            for(unsigned n=0;n<4;++n)a.knob[n]=(int16_t)(k*32767);
            a.energy=loud?16384:2000;if(!i)frames(&a,30);
            u.grown=(uint16_t)(i*512u);live(&a,1);if(!k&&loud&&i%32u==0)memcpy(at[i/32u],u.frame,1024);
        }
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<i;++j)assert(differ(at[i],at[j])>90);
        bg_ui_init(&u);a.energy=0;frames(&a,300);const unsigned calm=u.grown;bg_ui_init(&u);a.energy=12000;frames(&a,300);assert(u.grown>calm*3u);
    }
    assert(lives==10);
    in.model=BG_PANFLUTE;frames(&in,1);in.model=BG_TRANSVERSE_FLUTE;frames(&in,1);assert(u.grown<200);
}
int main(void){
    pond_test();
    solid_();pace_();
    unsigned most=0,least=9999,moved=9999,turned=9999;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_ui_input in={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0,0,{0}};
        bg_ui_init(&u);frames(&in,1);
        assert(u.label==5&&u.count>u.scene);          /* model name first */
        frames(&in,60);assert(!u.label_ms&&u.count==u.scene);
        memcpy(keep[m],u.frame,1024);
        const unsigned n=lit(u.frame);assert(n>120&&n<5500);
        if(n<least)least=n;
        frames(&in,8);unsigned d=differ(keep[m],u.frame);
        if(patient(m)){                               /* what grows takes its time, but it lives */
            const unsigned soon=d;assert(d<700);frames(&in,1800);d=differ(keep[m],u.frame);printf("%s: %u pixels in a quarter of a second, %u in a minute\n",bg_wind_info(m)->name,soon,d);
            assert(soon<d/2u);
        }
        assert(d>60);if(d<moved)moved=d;
        for(unsigned k=0;k<4;++k){                    /* each knob reshapes the scene */
            bg_ui_input a={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0,0,{0}},b=a;static uint8_t plain[1024];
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
        for(unsigned c=0;c<16;++c){                   /* the lungs and the tree, too */
            for(unsigned k=0;k<4;++k)in.space[k]=(int16_t)((c>>k)&1u?32767:0);
            frames(&in,3);assert(u.scene<BG_UI_SEGMENTS);
        }
        in.shift=0;frames(&in,70);assert(!u.label_ms);
        {   /* who has to be struck says so at the bottom right, and nobody else */
            static uint8_t was[1024];memcpy(was,u.frame,1024);in.beat=0;frames(&in,1);memcpy(was,u.frame,1024);bg_ui_sign(&u);
            const int signs=bg_wind_struck(m);for(unsigned i=0;i<1024;++i)assert((signs&&i>=1015)||u.frame[i]==was[i]);
            assert(!signs||(u.frame[1018]==0x7e&&u.frame[1019]==2&&!u.frame[1015]&&!u.frame[1023]));
            in.beat=1;frames(&in,1);bg_ui_sign(&u);assert(!signs||u.frame[1019]==0x7e);in.beat=0;
            in.shift=1;frames(&in,2);memcpy(was,u.frame,1024);bg_ui_sign(&u);assert(!memcmp(was,u.frame,1024));in.shift=0;frames(&in,70);
        }
        for(unsigned c=0;c<64;++c){                   /* corners stay inside the buffers */
            for(unsigned k=0;k<4;++k)in.knob[k]=(int16_t)((c>>k)&1u?32767:-32767);
            in.energy=(uint16_t)(c&16u?65535:0);in.notes=(uint8_t)(c&32u?255:0);frames(&in,6);
            assert(u.scene<=BG_UI_SEGMENTS&&u.count<=BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS);
            if(u.scene>most)most=u.scene;
        }
    }
    for(unsigned a=0;a<BG_ALL_MODELS;++a)for(unsigned b=0;b<a;++b){const unsigned d=differ(keep[a],keep[b]);if(d<=250){printf("%s and %s differ by %u\n",bg_wind_info(a)->name,bg_wind_info(b)->name,d);fflush(stdout);}assert(d>250);}
    /* Who has strings that nobody plays shows each of them: something of it shakes when that one rings, and only then. */
    {
        static const struct {uint8_t model,strings;uint16_t age;} who[]={{10,5,30000},{11,4,0},{12,4,30000},{13,4,0},{14,5,0},{15,4,0},{16,5,0},{16,5,20700},{16,5,33000},{16,5,50700},{19,5,0}};
        for(unsigned m=0;m<sizeof who/sizeof who[0];++m){
            printf("%s, dots that change more by a string:",bg_wind_info(who[m].model)->name);
            static uint8_t film[60][1024];
            for(unsigned k=0;k<=who[m].strings;++k){
                bg_ui_input in={{0},{0},0,who[m].model,1,0,{0},0,0,0,0,0,0,{0}};unsigned more=0;
                bg_ui_init(&u);if(k)in.ring[k-1u]=1200;frames(&in,60);
                for(unsigned i=0;i<60;++i){
                    u.grown=who[m].age;frames(&in,1);assert(u.scene<=BG_UI_SEGMENTS);
                    if(!k)memcpy(film[i],u.frame,1024);
                    else for(unsigned n=0;n<1024;++n)more+=(unsigned)__builtin_popcount(film[i][n]^u.frame[n]); /* against the same moment in silence */
                }
                if(k){printf(" %u",more/60);fflush(stdout);assert(more>60*12);}
            }
            puts("");
        }
        bg_ui_input in={{0},{0},0,0,1,0,{0},0,0,0,0,0,0,{40,40,40,40,40}};in.model=10;bg_ui_init(&u);frames(&in,60);for(unsigned k=0;k<5;++k)assert(!u.ring[k]); /* next to nothing is nothing */
    }
    /* What is rooted keeps its foot still, however LEVEL is moved. */
    {
        static const struct {uint8_t model,x,y,w,h;} foot[]={{3,40,61,48,3},{10,80,54,12,10},{13,0,9,128,1},{23,54,58,18,3},{24,59,61,10,2},{25,46,61,12,3},{29,14,26,6,16}};
        for(unsigned r=0;r<sizeof foot/sizeof foot[0];++r){
            bg_ui_input in={{0,0,0,0},{0,0,0,0,0},0,foot[r].model,1,0,{0,0,0,0},0,0,0,0,0,0,{0}};
            bg_ui_init(&u);frames(&in,70);memcpy(keep[0],u.frame,1024);unsigned on=0,off=0;
            for(unsigned i=0;i<400;++i){
                in.energy=(uint16_t)(i%40<20?16000:0);in.effort=(int16_t)((int)(i*5000%65534)-32767);u.grown=0;frames(&in,1); /* of this age */
                for(unsigned y=foot[r].y;y<foot[r].y+(unsigned)foot[r].h;++y)for(unsigned x=foot[r].x;x<foot[r].x+(unsigned)foot[r].w;++x){
                    const unsigned n=y/8*128+x,b=y%8;on+=(keep[0][n]>>b)&1u;off+=((keep[0][n]^u.frame[n])>>b)&1u;
                }
            }
            printf("%s: foot %u pixels, %u changed in 400 frames\n",bg_wind_info(foot[r].model)->name,on/400u,off);fflush(stdout);
            assert(on>400u*2u&&off*(foot[r].model==24u?10u:20u)<on); /* a loose seed may pass in front */
        }
    }
    /* Whoever can move goes round and is never quite gone; the rest stays put. */
    unsigned travellers=0,spinners=0;roam=1;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_ui_input in={{0,0,0,0},{0,0,0,0,0},4000,(uint8_t)m,1,0,{0,0,0,0},0,0,0,0,0,0,{0}};unsigned fewest=9999,rounds=0,turns=0;
        bg_ui_init(&u);frames(&in,60);
        for(unsigned i=0;i<6000;++i){
            const uint32_t was=u.path,then=u.spin;frames(&in,1);
            const unsigned n=lit(u.frame);if(n<fewest)fewest=n;
            rounds+=u.path<was;turns+=u.spin<then;
        }
        if(!rounds)continue;
        ++travellers;printf("%s: %u rounds, %u turns, %u pixels at least\n",bg_wind_info(m)->name,rounds,turns,fewest);
        spinners+=turns>1;assert(rounds>0&&fewest>(m==16u?3u:12u)); /* a moth flies off at the end */
    }
    assert(travellers==11&&spinners==11);
    /* Grey: a big round body has light and dark sides and much in between; louder is lighter. */
    {
        unsigned quiet=0,loud=0,shades=0;uint8_t had[65]={0};
        for(int k=0;k<2;++k){
            bg_ui_input in={{0,0,0,0},{0,0,0,0,0},(uint16_t)(k?14000:0),18,1,0,{0,0,0,0},0,0,0,0,0,0,{0}};
            bg_ui_init(&u);for(int i=0;i<90;++i){u.grown=0;frames(&in,1);} /* at the same age */
            *(k?&loud:&quiet)=lit(u.frame);
            for(unsigned y=1;y<7;++y)for(unsigned x=2;x<14;++x){unsigned n=0;for(unsigned i=0;i<8;++i)for(unsigned b=0;b<8;++b)n+=(u.frame[y*128+x*8+i]>>b)&1u;had[n]=1;}
        }
        for(unsigned i=1;i<50;++i)shades+=had[i];
        printf("Grey: %u different tiles, %u dots quiet, %u loud\n",shades,quiet,loud);assert(shades>15&&loud>quiet+100);
    }
    printf("Vector display: up to %u lines; at least %u pixels lit, %u moving, %u per knob. Passed.\n",most,least,moved,turned);
}
