/* SPDX-License-Identifier: GPL-3.0-only */
#include "solid.h"
#include "fixed.h"
#define W BG_SOLID_WIDTH
#define Q30 (INT32_C(1)<<30)
#define V0 (INT32_C(1)<<20)            /* node speed of a full stroke */
enum { SKIN, PLATE, BAR, COIL };
static int32_t mq(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>30);}
static int32_t part(const int16_t *mod,unsigned i,int32_t scale){return mod[i]*scale/32767;} /* scale within +-65536 */
typedef struct {uint16_t hz,width;int16_t gain;} shell;
typedef struct {
    uint8_t kind,rows,columns;
    uint16_t low_ms,high_ms;         /* 60 dB times of the lowest mode and at 2 kHz */
    int16_t glide;                   /* tension from loudness, Q12 */
    uint16_t contact_us;             /* stick or beater contact */
    uint8_t where;                   /* stroke point, percent from middle to rim */
    int16_t click,wires,air,direct;  /* Q15 */
    uint16_t level;                  /* Q12 */
    shell body[3];
} solid;
static const bg_solid_info about[BG_SOLID_MODELS]={
    {"Heart",          52000,"felt on skin","poplar"},
    {"Fishbone",      185000,"coated skin","steel"},
    {"Tortoise",      110000,"skin","maple"},
    {"Flytrap",       146832,"loaded skin","copper"},
    {"Dandelion",      98000,"thin bronze","air"},
    {"Toadstool",     103826,"thick bronze","air"},
    {"Sunflower",      62000,"hammered bronze","air"},
    {"Manta",         123000,"sheet steel","air"},
    {"Beetle",        392000,"forged iron","oak"},
    {"Tendril",        98000,"spring steel","tin"}
};
static const solid solids[BG_SOLID_MODELS]={
 {SKIN, 18,18, 420,  60,5200,5200, 6, 9000,    0,    0,20000,8000,{{62,40,16000},{190,120,7000},{2600,1800,5000}}},
 {SKIN, 18,18, 380,  90,1500, 900,22,12000,22000, 6000,17000,4096,{{330,120,14000},{820,300,12000},{4300,2600,16000}}},
 {SKIN, 18,18, 900, 110,3000,1600,30, 9000,    0, 2000,18000,4096,{{140,60,15000},{310,140,12000},{1500,1100,7000}}},
 {SKIN, 18,18,1100, 220, 900, 700,48, 7000,    0, 5000,20000,4096,{{260,90,10000},{640,220,9000},{1900,900,9000}}},
 {PLATE,12,13,2900,2400,3600, 160,86, 7000,    0,32000,30000,4096,{{0,0,0},{0,0,0},{7000,6000,12000}}},
 {PLATE, 9,16,7500, 900, 150,  90,34,20000,    0,11000,16000,4096,{{740,22,16000},{1830,40,18000},{3900,300,12000}}},
 {PLATE,11,13,9000,2200,5200,2600,35, 1500,    0,12000,30000,4096,{{0,0,0},{0,0,0},{0,0,0}}},
 {PLATE, 7,22,4200, 700,7000,1500,70, 3000,    0,14000,26000,4096,{{95,60,9000},{420,300,7000},{0,0,0}}},
 {BAR,   1, 0,2600, 700,   0, 130,92,16000,    0,12000,24000,4096,{{240,90,9000},{1250,500,9000},{4800,2400,8000}}},
 {COIL,  1,60,3400, 500,2500, 420,80, 5000,    0, 9000,22000,4096,{{180,90,9000},{950,400,11000},{2700,900,9000}}}
};
const bg_solid_info *bg_solid_about(unsigned m){return m<BG_SOLID_MODELS?&about[m]:0;}
/* Exact lowest eigenvalues of the discrete grids, Q30: a free bar of 6 to 40
 * nodes, and the round skin with its middle at 1/8 to 8/8 of the normal ease. */
static const int32_t bar_low[35]={423536093,227709509,133051183,82856989,54258318,37003866,26096447,18928843,14062229,10664237,8233601,6457815,5136082,4135917,3367825,2770075,2299271,1924388,1622898,1378213,1177957,1012792,875589,760856,664316,582615,513097,453647,402563,358472,320256,287000,257951,232487,210088};
static const int32_t skin_low[8]={13598249,25509028,35859790,44808948,52527578,59184416,64935889,69920961};
/* Save firmware space in grid setup, outside the audio-rate solver. */
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("Os")
#endif
static int32_t sine(int64_t x){           /* x in Q30 radians, below 1.6 */
    const int64_t q=(x*x)>>30;
    int64_t s=Q30-q/72;s=Q30-((q*s)>>30)/42;s=Q30-((q*s)>>30)/20;s=Q30-((q*s)>>30)/6;
    return (int32_t)((x*s)>>30);
}
static int32_t load_of(const solid *p,const int16_t *mod){
    if(p!=&solids[3])return 4096;
    return lim(820-part(mod,BG_S_LOAD,mod[BG_S_LOAD]>0?300:3200),520,4096);
}
static int32_t strings_low(unsigned n){const int64_t s=sine(INT64_C(1686629713)/(n+1u));return (int32_t)((4*s*s)>>30);}
/* Lowest eigenvalue of the stiffness operator, for unit stiffness. */
static int32_t lowest(const bg_solid *s,const solid *p){
    if(p->kind==SKIN){
        const int32_t i=lim(s->load/512-1,0,6),f=s->load-(i+1)*512;
        return skin_low[i]+(int32_t)((int64_t)(skin_low[i+1]-skin_low[i])*f/512);
    }
    if(p->kind==PLATE){const int32_t a=strings_low(p->rows)+strings_low(p->columns);return mq(a,a);}
    return strings_low(p->columns);
}
static void shape(bg_solid *s,const solid *p,unsigned bar){
    for(unsigned y=0;y<W;++y){s->first[y]=1;s->last[y]=0;s->core0[y]=1;s->core1[y]=0;}
    s->rows=p->rows;
    for(unsigned y=1;y<=p->rows;++y){
        if(p->kind==SKIN){
            const int32_t dy=2*(int32_t)y-19;
            for(unsigned x=1;x<=18u;++x){
                const int32_t dx=2*(int32_t)x-19,r=dx*dx+dy*dy;
                if(r<=323){if(s->first[y]>s->last[y])s->first[y]=(uint8_t)x;s->last[y]=(uint8_t)x;}
                if(r<=64){if(s->core0[y]>s->core1[y])s->core0[y]=(uint8_t)x;s->core1[y]=(uint8_t)x;}
            }
        }else s->last[y]=(uint8_t)(p->kind==BAR?bar:p->kind==COIL?0:p->columns);
    }
}
/* One-dimensional objects are longer than a row, so they use the arrays flat. */
static unsigned length(const bg_solid *s){return s->kind==COIL?60u:s->last[1];}
static void clear(bg_solid *s){
    for(unsigned i=0;i<BG_SOLID_NODES;++i)s->u[i]=s->v[i]=s->w[i]=s->m[i]=0;
    for(unsigned i=0;i<BG_SOLID_WIRES;++i)s->wire[i]=s->wire_v[i]=0;
    for(unsigned c=0;c<2;++c)s->now[c]=s->next[c]=s->dc[c]=s->dx[c]=s->air[c]=0;
    s->tension=s->click=s->force=s->brake=0;s->low=s->pace=0;s->bounces=0;s->strike_left=0;s->phase=0;
}
static unsigned node(const bg_solid *s,const solid *p,int32_t percent,int32_t turn){
    /* turn: eighths of a circle, away from symmetry lines */
    static const int8_t cx[8]={100,64,-17,-87,-94,-34,50,98},cy[8]={17,77,98,50,-34,-94,-87,-17};
    percent=lim(percent,0,96);
    if(s->kind>=BAR){const int32_t n=(int32_t)length(s);return (unsigned)(1+(n-1)*(100+(turn&1?-percent:percent))/200);}
    const int32_t rx=p->columns*50,ry=p->rows*50;
    const int32_t x=(p->columns+1)*5000+rx*cx[turn&7]*percent/100,y=(p->rows+1)*5000+ry*cy[turn&7]*percent/100;
    unsigned yi=(unsigned)lim((y+5000)/10000,1,p->rows),xi=(unsigned)lim((x+5000)/10000,1,p->columns);
    if(xi<s->first[yi])xi=s->first[yi];
    if(xi>s->last[yi])xi=s->last[yi];
    return yi*W+xi;
}
uint32_t bg_solid_range(unsigned model,uint32_t f){
    const solid *p=&solids[model];
    const uint32_t top=p->kind==SKIN?(model==3u?225000u:430000u):p->kind==BAR?2400000u:p->kind==COIL?210000u:
        p->rows==7u?127000u:model==4u?99000u:107000u; /* below the note where the grid blows up */
    while(f>top)f/=2u;
    /* Long thin objects this low would swing further than the numbers reach. */
    while(f<(p->kind==BAR?90000u:p->kind==COIL?45000u:24000u))f*=2u;
    return f;
}
uint32_t bg_solid_tune(bg_solid *s,uint32_t f,const int16_t *mod){
    const solid *p=&solids[s->model];
    if(!f)return s->pitch;
    f=bg_solid_range(s->model,f);
    s->pitch=f;s->load=load_of(p,mod);
    /* A skin at 24 kHz took all the time there is, so it goes no faster than 16.
     * Grid steps at 12 to 48 kHz; the points between are interpolated. */
    s->divider=(uint8_t)(p->kind==SKIN?(s->model==3u?f<150000u?8u:6u:f<300000u?8u:6u):p->kind==PLATE?4u:2u);
    const uint32_t rate=s->rate/s->divider;
    const int32_t half=(int32_t)(UINT64_C(3373259426)*f/((uint64_t)rate*1000u)); /* w T / 2 */
    const int64_t sn=sine(half);const int64_t want=(4*sn*sn)>>30;                /* Q30 */
    s->wt=2*half;s->bend=0;
    if(p->kind==BAR){
        /* As many nodes as stay stable: more nodes, more partials. */
        unsigned n=6;while(n<40u&&((want<<30)/bar_low[n-5u])<Q30/5)++n;
        if(s->last[1]!=n){s->last[1]=(uint8_t)n;clear(s);}
        s->stiffness=(int32_t)lim((int32_t)((want<<30)/bar_low[n-6u]),0,Q30/4);
    }else if(p->kind==COIL){
        /* want = a L + b L^2, with b set by the stiffness knob */
        const int32_t low=lowest(s,p),b=lim((int32_t)(Q30/64*(int64_t)pow2(part(mod,BG_S_STIFF,24576))/4096),0,Q30/9);
        s->bend=(int32_t)lim((int32_t)((want<<30)/low),0,Q30/3)>0?b:0;
        const int64_t rest=want-mq(mq(low,low),b);
        s->stiffness=(int32_t)((rest>0?rest:1)*Q30/low);
        if(s->stiffness>Q30/3)s->stiffness=Q30/3;
    }else s->stiffness=(int32_t)((want<<30)/lowest(s,p));
    /* Losses: a constant one, and a creep that grows with frequency squared. */
    const int32_t ring=pow2(part(mod,BG_S_RING,24576)),dull=pow2(part(mod,BG_S_BRIGHT,24576));
    const int64_t low_ms=((int64_t)p->low_ms*ring)>>12,high_ms=((((int64_t)p->high_ms*dull)>>12)*ring)>>12;
    s->loss=(int32_t)(INT64_C(14834258000000)/((low_ms>20?low_ms:20)*rate));
    const int64_t at=(int64_t)(INT64_C(6746518852)*2000/rate);                   /* w T at 2 kHz, Q30 */
    const int64_t per=(INT64_C(14834258000000)/((high_ms>8?high_ms:8)*rate));
    int64_t creep=(per<<20)/((((at*at)>>30)>1000)?((at*at)>>30):1000);
    /* Keep the fastest mode stable: k L (creep + 1/2) < 2. */
    const int64_t fast=p->kind==PLATE?(int64_t)s->stiffness*64:p->kind==BAR?(int64_t)s->stiffness*16:
        p->kind==COIL?(int64_t)s->stiffness*4+(int64_t)s->bend*16:(int64_t)s->stiffness*8;
    const int64_t room=((int64_t)Q30*2*9/10<<20)/(fast?fast:1)-(1<<19);
    if(creep>room)creep=room>0?room:0;
    if(creep>(50<<20))creep=50<<20;
    s->creep=(int32_t)creep;
    /* Largest stiffness (plate: extra pull) the explicit step survives. */
    const int64_t half2=(1<<19)+creep,all=(((int64_t)Q30*19/10)<<20)/half2;
    if(p->kind==PLATE){
        const int64_t left=(all-(int64_t)s->stiffness*64)/8;
        s->most=(int32_t)(left<0?0:left>Q30/10?Q30/10:left);
    }else{
        const int64_t top=p->kind==SKIN?all/8:p->kind==BAR?all/16:(all-(int64_t)s->bend*16)/4;
        s->most=(int32_t)(top<s->stiffness?s->stiffness:top>Q30-1?Q30-1:top);
    }
    return f;
}
static void shell_tune(bg_solid *s,const int16_t *mod){
    const solid *p=&solids[s->model];const int32_t size=pow2(-part(mod,BG_S_SHELL,18000));
    for(unsigned i=0;i<3u;++i)if(p->body[i].hz)
        bg_resonator_band(&s->shell[i],s->rate,(uint32_t)lim((int32_t)(((int64_t)p->body[i].hz*1000*size)>>12),25000,12000000),
            (uint32_t)(((int64_t)p->body[i].width*1000*size)>>12));
}
void bg_solid_select(bg_solid *s,unsigned m,uint32_t rate,const int16_t *mod){
    if(m>=BG_SOLID_MODELS)return;
    const solid *p=&solids[m];
    s->model=(uint8_t)m;s->kind=p->kind;s->rate=rate;s->rng=UINT32_C(0x2545f491)+m;s->gate=0;s->roll=0;s->level=s->over=0;
    shape(s,p,12);clear(s);
    for(unsigned i=0;i<3u;++i)bg_resonator_clear(&s->shell[i]);
    shell_tune(s,mod);
    (void)bg_solid_tune(s,about[m].pitch_millihz,mod);
    s->pick[0]=(uint16_t)node(s,p,38,1);s->pick[1]=(uint16_t)node(s,p,66,3);s->pick[2]=(uint16_t)node(s,p,66,6);
    s->strike_at=(uint16_t)node(s,p,p->where,0);
}
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
static int32_t noise(bg_solid *s){
    uint32_t x=s->rng;x^=x<<13;x^=x>>17;x^=x<<5;s->rng=x;
    return (int32_t)(x>>16)-32768;
}
static void hit(bg_solid *s,int32_t level,const int16_t *mod){
    const solid *p=&solids[s->model];
    s->level=(int16_t)lim(level,0,32767);
    /* A harder stroke is a shorter one. */
    const int32_t hard=pow2(-part(mod,BG_S_HARD,24576)-(level-23500)/8);
    uint32_t us=(uint32_t)(((int64_t)p->contact_us*hard)>>12);
    /* A push longer than half a swing would undo itself. */
    const uint32_t swing_us=420000000u/(s->pitch?s->pitch:1u);
    if(us>swing_us)us=swing_us;
    const uint32_t step=1000000u*s->divider/s->rate;
    s->strike_total=s->strike_left=(uint16_t)lim((int32_t)(us/(step?step:1u)),2,1200);
    s->pick[0]=(uint16_t)node(s,p,38,1);s->pick[1]=(uint16_t)node(s,p,66,3);s->pick[2]=(uint16_t)node(s,p,66,6);
    s->strike_at=(uint16_t)node(s,p,p->where+part(mod,BG_S_WHERE,90),(int32_t)(s->rng>>8)&(s->kind==SKIN?7:0));
    s->click=s->level*2;
}
void bg_solid_strike(bg_solid *s,int32_t level,const int16_t *mod){
    hit(s,level,mod);shell_tune(s,mod);
    /* Far too hard: the stick rebounds and lands again, ever faster. */
    s->bounces=(uint8_t)(level>28000?(level-28000)/900:0);
    s->bounce_gap=s->bounce_in=(uint16_t)(s->rate/(s->divider*(s->kind==PLATE?9u:14u)));
}
/* ----------------------------------------------------------- one step --- */
/* Factors are Q32, see fixed.h. */
static int32_t q32(int32_t q30){return q30>=Q30/2?INT32_MAX:q30*4;}
/* Where every node will be if it keeps its speed for a moment: using that in
 * the springs gives losses that grow with frequency. */
static void ahead(bg_solid *s,unsigned y,int32_t c){
    const unsigned a=y*W+s->first[y];const int n=(int)s->last[y]-(int)s->first[y]+1;
    const int32_t *restrict u=s->u+a,*restrict v=s->v+a;int32_t *restrict w=s->w+a;
    for(int i=0;i<n;++i)w[i]=bg_hi_add(u[i],v[i],c);
}
static void pull_row(int32_t *restrict u,int32_t *restrict v,const int32_t *restrict q,int n,int32_t k,int32_t loss){
    int32_t left=q[-1],here=q[0];
    for(int i=0;i<n;++i){
        const int32_t right=q[i+1],lap=left+right+q[i+(int)W]+q[i-(int)W]-4*here,speed=v[i];
        const int32_t now=bg_hi_add(speed,lap,k)-bg_hi(speed,loss);
        v[i]=now;u[i]+=now;left=here;here=right;
    }
}
static void skin(bg_solid *s,int32_t k){
    const int32_t c=(int32_t)lim(s->creep,0,(1<<19)-1)*4096,loss=q32(s->loss+s->brake),hard=q32(k),soft=q32((int32_t)((int64_t)k*s->load/4096));
    for(unsigned y=1;y<=s->rows;++y)ahead(s,y,c);
    for(unsigned y=1;y<=s->rows;++y){
        /* Rim, loaded middle, rim. */
        const int f=s->first[y],l=s->last[y],a=s->core0[y],b=s->core1[y],r=(int)(y*W);
        if(a>b){pull_row(s->u+r+f,s->v+r+f,s->w+r+f,l-f+1,hard,loss);continue;}
        pull_row(s->u+r+f,s->v+r+f,s->w+r+f,a-f,hard,loss);
        pull_row(s->u+r+a,s->v+r+a,s->w+r+a,b-a+1,soft,loss);
        pull_row(s->u+r+b+1,s->v+r+b+1,s->w+r+b+1,l-b,hard,loss);
    }
}
static void plate(bg_solid *s,int32_t k,int32_t pull){
    const int32_t c=(int32_t)lim(s->creep,0,(1<<19)-1)*4096,loss=q32(s->loss+s->brake),bend=q32(k),tight=q32(pull);
    const int n=s->last[1];
    for(unsigned y=1;y<=s->rows;++y)ahead(s,y,c);
    for(unsigned y=1;y<=s->rows;++y){
        const int32_t *restrict q=s->w+y*W+1u;int32_t *restrict m=s->m+y*W+1u;
        int32_t left=q[-1],here=q[0];
        for(int i=0;i<n;++i){const int32_t right=q[i+1];m[i]=left+right+q[i+(int)W]+q[i-(int)W]-4*here;left=here;here=right;}
    }
    for(unsigned y=1;y<=s->rows;++y){
        const int32_t *restrict q=s->m+y*W+1u;int32_t *restrict v=s->v+y*W+1u,*restrict u=s->u+y*W+1u;
        int32_t left=q[-1],here=q[0];
        for(int i=0;i<n;++i){
            const int32_t right=q[i+1],lap=left+right+q[i+(int)W]+q[i-(int)W]-4*here,speed=v[i];
            const int32_t now=bg_hi_add(speed,here,tight)-bg_hi(lap,bend)-bg_hi(speed,loss);
            v[i]=now;u[i]+=now;left=here;here=right;
        }
    }
}
static void rod(bg_solid *s,int32_t k,int32_t b){
    const int n=(int)length(s),fixed=s->kind==COIL;
    const int32_t c=(int32_t)lim(s->creep,0,(1<<19)-1)*4096,loss=q32(s->loss+s->brake),tight=q32(k),bend=q32(fixed?b:k);
    int32_t *restrict u=s->u,*restrict v=s->v,*restrict w=s->w,*restrict m=s->m;
    for(int i=1;i<=n;++i)w[i]=bg_hi_add(u[i],v[i],c);
    /* A free end carries no bending moment; a fixed end does not move. */
    for(int i=fixed?1:2;i<=(fixed?n:n-1);++i)m[i]=w[i-1]-2*w[i]+w[i+1];
    /* A free bar rests on something soft, or it would drift away. */
    const int32_t rest=fixed?0:67200,pull=fixed?tight:0;
    for(int i=1;i<=n;++i){
        const int32_t lap=m[i-1]-2*m[i]+m[i+1];
        const int32_t speed=v[i],now=bg_hi_add(speed,m[i],pull)-bg_hi(lap,bend)-bg_hi(speed,loss)-bg_hi(u[i],rest);
        v[i]=now;u[i]+=now;
    }
}
/* Displacement of a node scaled like a speed: 4096 for a full stroke. */
static int32_t swing(const bg_solid *s,unsigned i){return mq(s->u[i],s->wt)/(V0/4096);}
/* Loose masses that lie against the object: snare wires, rivets, a rattle. */
static int32_t wires(bg_solid *s,int32_t amount){
    int32_t hit=0;const int32_t row=s->kind>=BAR?0:(int32_t)(s->rows+1u)/2*(int32_t)W;
    const int32_t n=(int32_t)(s->kind>=BAR?length(s):solids[s->model].columns);
    for(int32_t i=0;i<(int32_t)BG_SOLID_WIRES;++i){
        const int32_t at=row+2+i*(n-3)/9,x=mq(s->u[at],s->wt);
        s->wire_v[i]-=(s->wire[i]+(V0>>9)*(1+(i&3)))/40+s->wire_v[i]/256;
        s->wire[i]+=s->wire_v[i];
        if(s->wire[i]>x){                      /* touching: bounce, with a little loss */
            const int32_t closing=s->wire_v[i]-s->v[at]/4;
            s->wire[i]=x;
            if(closing>0){hit+=closing;s->wire_v[i]-=closing*7/4;}
        }
    }
    return (int32_t)((int64_t)lim(hit,0,4*V0)*amount>>15);
}
static void step(bg_solid *s,const int16_t *mod){
    const solid *p=&solids[s->model];
    int32_t beat=0;
    if(s->strike_left){
        const int32_t n=s->strike_total-s->strike_left--,h=s->strike_total/2;
        const int32_t tri=n<h?n:s->strike_total-n;                    /* parabolic push */
        const int32_t x=(int32_t)((int64_t)tri*32767/(h?h:1));
        const int32_t push=(int32_t)((int64_t)x*(65534-x)/32767);
        beat=(int32_t)((int64_t)push*s->level/32767*V0/32767*6/s->strike_total);
        const unsigned at=s->strike_at;
        s->v[at]+=beat*2;
        if(s->kind<BAR){
            if(s->v[at+1u]||s->u[at+1u]||at%W<s->last[at/W])s->v[at+1u]+=beat;
            if(at%W>s->first[at/W])s->v[at-1u]+=beat;
            if(at/W<s->rows&&at%W>=s->first[at/W+1u]&&at%W<=s->last[at/W+1u])s->v[at+W]+=beat;
            if(at/W>1u&&at%W>=s->first[at/W-1u]&&at%W<=s->last[at/W-1u])s->v[at-W]+=beat;
        }
    }
    /* Stretching raises the tension: drums bend down as they fade, gongs crawl. */
    const int32_t a=swing(s,s->pick[0]),b=swing(s,s->pick[1]);
    const int32_t square=lim((int32_t)(((int64_t)a*a+(int64_t)b*b)>>12),0,24000);
    /* On a low skin or a coil tension that follows every swing would pump the swing up. */
    const int32_t rise=s->kind==SKIN||s->kind==COIL?lim((int32_t)(s->rate*250u/(s->divider*(s->pitch?s->pitch:1u))),16,120):16;
    s->tension+=(square-s->tension)/(square>s->tension?rise:64*(int32_t)(8u/s->divider)*(rise>32?2:1));
    const int32_t glide=lim(p->glide+part(mod,BG_S_GLIDE,mod[BG_S_GLIDE]>0?9000:p->glide),0,14000);
    if(s->kind==PLATE){
        /* Instant, not smoothed: this is what pumps energy into the shimmer. */
        const int32_t root=lim(s->stiffness/4,0,Q30/10);
        const int64_t pull=((int64_t)root*glide>>12)*square>>12;
        plate(s,s->stiffness,(int32_t)(pull>s->most?s->most:pull));
    }else{
        int64_t k=s->stiffness+(((int64_t)s->stiffness*glide>>12)*s->tension>>12);
        if(k>s->most)k=s->most;
        if(s->kind==SKIN)skin(s,(int32_t)k);else rod(s,(int32_t)k,s->bend);
    }
    const int32_t loose=lim(p->wires+part(mod,BG_S_WIRES,mod[BG_S_WIRES]>0?32767:p->wires),0,32767);
    if(loose)s->force=wires(s,loose);else s->force=0;
    const int32_t middle=s->v[s->pick[0]];
    /* A tension that swings with the sound can pump energy in. Beyond two (plate)
     * or three times a full stroke the object brakes itself, harder the faster it goes. */
    int32_t speed=0;
    const unsigned n=s->kind>=BAR?length(s):W*(s->rows+1u),pace=s->kind>=BAR?5u:13u;
    for(unsigned i=1u+s->rng%pace;i<n;i+=pace){const int32_t x=s->v[i]<0?-s->v[i]:s->v[i];if(x>speed)speed=x;}
    /* Held past the limit it feeds back: a filtered push along with the motion
     * at one point, which stops once the object moves fast enough. */
    if(s->push)s->v[s->pick[1]]+=s->push*(s->kind==SKIN?2:1);
    for(unsigned i=0;i<3u;++i)if(s->poke[i])s->v[s->pick[i]]+=s->poke[i]*(s->kind==SKIN?2:1);
    s->pace=speed>s->pace?speed:s->pace-s->pace/512;
    if(s->over>6000&&s->gate&&s->kind!=BAR){     /* a bar would only whistle at its very top */
        const int32_t most=V0/(s->kind==SKIN?s->pitch<80000u?24:12:3),room=most-s->pace;
        s->low+=(middle-s->low)/4;
        if(room>0)s->v[s->pick[0]]+=(int32_t)((int64_t)s->low*(s->over-6000)/32767*(room/64)/(most/64))/3;
    }
    if(s->kind==BAR){ /* a loose bar can also rock as a whole: far, but slowly */
        const int32_t p=s->u[1]<0?-(s->u[1]+1):s->u[1],q=s->u[length(s)]<0?-(s->u[length(s)]+1):s->u[length(s)];
        const int32_t far=(p>q?p:q)/(1<<20)-160;
        if(far>0)speed+=far*(V0/16);
    }
    const int32_t over=speed/(V0/64)-(s->kind==PLATE?128:192);
    const int32_t brake=over>0?lim(over,0,1024)*(Q30/4096):0;
    s->brake=brake>s->brake?brake:s->brake-s->brake/32;
    (void)noise(s);
    s->now[0]=s->next[0];s->now[1]=s->next[1];
    s->next[0]=(middle+s->v[s->pick[1]])/64;s->next[1]=(middle+s->v[s->pick[2]])/64;
    /* Something went far out of range: let it die instead of wrapping. */
    if(s->u[s->pick[0]]>(1<<29)||s->u[s->pick[0]]<-(1<<29))clear(s);
}
void bg_solid_tick(bg_solid *s,const int16_t *mod,int32_t out[2]){
    const solid *p=&solids[s->model];
    if(!s->phase){
        /* Roll: strokes keep coming while the gate is held. */
        if(mod[BG_S_ROLL]>400&&s->gate){
            const uint32_t gap=s->rate/(uint32_t)(5+part(mod,BG_S_ROLL,24));
            s->roll+=s->divider;
            if(s->roll>gap){
                const int16_t level=s->level;
                s->roll=(s->rng>>16)%(gap/5u+1u);
                hit(s,level*(24+(int32_t)((s->rng>>8)&7u))/40,mod);s->level=level;
            }
        }
        if(s->bounces&&!--s->bounce_in){
            const int16_t level=s->level;
            --s->bounces;s->bounce_in=s->bounce_gap=(uint16_t)(s->bounce_gap*3u/4u+1u);
            hit(s,level*3/4,mod);
        }
        step(s,mod);
        s->bright=lim(p->air+part(mod,BG_S_AIR,26000),0,32767);s->shell_room=lim(16384+part(mod,BG_S_ROOM,16384),0,32767);
    }
    const int32_t f=s->phase*4096/s->divider;
    if(++s->phase>=s->divider)s->phase=0;
    int32_t grit=0;
    if(s->click){
        const int32_t c=lim(p->click+part(mod,BG_S_CLICK,mod[BG_S_CLICK]>0?18000:p->click),0,32767);
        grit=(int32_t)((int64_t)noise(s)*(s->click/2)/32767*c/32767);
        if(s->phase&1u){s->click-=s->click/(s->kind==SKIN?110:60)+1;if(s->click<0)s->click=0;}
    }
    if(s->force)grit+=(int32_t)((int64_t)noise(s)*lim(s->force/32,0,32767)/32767);
    grit=grit*181/128; /* the same audible level of noise over twice the band */
    for(unsigned c=0;c<2u;++c){
        const int32_t x=s->now[c]+(((s->next[c]-s->now[c])*f)>>12)+grit;
        /* Radiation favours high frequencies. */
        const int32_t y=lim(x+bg_hi((x-s->air[c])*2048,s->bright*512),-300000,300000);
        s->air[c]=x;
        int32_t sum=bg_scale(y,p->direct);
        if(!c){
            const int32_t in=lim(y,-32767,32767);int32_t body=0;
            for(unsigned i=0;i<3u;++i)if(p->body[i].hz)body+=bg_scale(bg_resonator_band_tick(&s->shell[i],in),p->body[i].gain)*2;
            s->quiet=0;s->dx[1]=body; /* shared by both outputs */
        }
        sum+=bg_scale(s->dx[1],s->shell_room)*2;
        sum=(int32_t)lim(bg_hi(sum*256,p->level*4096),-400000,400000);
        /* Slow drift out. */
        s->dc[c]+=(sum*256-s->dc[c])/1024;
        sum-=s->dc[c]/256;
        out[c]=sum/2; /* the caller sets the level and the ceiling */
    }
}
void bg_solid_shape(const bg_solid *s,int8_t to[81]){
    const solid *p=&solids[s->model];
    for(unsigned i=0;i<81u;++i){
        unsigned at;
        if(s->kind>=BAR)at=1u+i*(length(s)-1u)/80u;
        else at=(1u+(i/9u)*(p->rows-1u)/8u)*W+1u+(i%9u)*(p->columns-1u)/8u;
        to[i]=(int8_t)lim(mq(s->u[at],s->wt)/(V0/160),-127,127);
    }
}
