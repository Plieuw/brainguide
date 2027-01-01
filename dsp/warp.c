/* SPDX-License-Identifier: GPL-3.0-only */
#include "warp.h"
#include "../core/sine.h"
#include "fixed.h"
#define MASK (BG_WARP_LINE-1u)
#define AJAR 8192
#define HELD 16384                   /* resonance of a gate that a held note keeps ajar: 6 dB */
static int32_t mq(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>15);}
static int32_t fast(int32_t a,int32_t q){return bg_scale(a,q);} /* q within +-32767 */
void bg_warp_clear(bg_warp *w){
    bg_wipe(w,sizeof *w-sizeof w->late_line);
    w->length[0]=w->length[1]=w->goal[0]=w->goal[1]=w->next[0]=w->next[1]=200<<12;w->stretch=1;w->lift=w->raise=4096;w->stay=32767;
}
/* The nearest place to rest, once it is well past the middle between two. A loop
 * that is a simple part or multiple of the note sings along with it; anywhere else
 * it only smears. */
static int32_t rest_on(int32_t x,int32_t was,const int16_t *at,unsigned n){
    int32_t best=was,near=mag(x-was)-350;
    for(unsigned i=0;i<n;++i)if(mag(x-at[i])<near){near=mag(x-at[i]);best=at[i];}
    return best;
}
static int32_t fit(uint64_t q12){ /* octaves that do not fit fold back */
    while(q12>(uint64_t)(BG_WARP_LINE-40u)<<12)q12/=2u;
    while(q12<12u<<12)q12*=2u;
    return (int32_t)q12;
}
/* The knob and cutoff have separate clocks. Refresh at either change. */
static void set_key_gain(bg_warp *w){
    w->key_gain=lim(9200+w->turn/13,6600,12000-w->cut/8);
}
void bg_warp_set(bg_warp *w,unsigned kind,unsigned stretch,uint32_t ratio,uint32_t step,const int16_t amount[BG_W_COUNT],const bg_gill *gill,int32_t turn){
    const int32_t feed=amount[BG_W_FEED],x=mag(feed);
    const int32_t wet=lim(x*(gill->kind==BG_GILL_GATE?12:3)/2,0,gill->kind==BG_GILL_GATE?32767:29500);
    if(!wet&&!w->running)return;
    if(!w->running){bg_warp_clear(w);w->running=1;w->open=gill->rest;if(gill->kind>=BG_GILL_ECHO)bg_silence(w->late_line,w->late_line+BG_WARP_ECHO);}
    w->gill=gill;w->note=step;w->turn=turn;
    if(gill->kind==BG_GILL_KEY)set_key_gain(w);
    w->wet_goal=wet;
    w->kind=(uint8_t)kind;w->stretch=(uint8_t)lim((int32_t)stretch,1,15);
    const int32_t left=32767-x,g=32560-mq(mq(mq(left,left),left),32560); /* quickly strong, never quite one */
    w->feed_goal=feed<0?-g:g;
    w->bend_goal=mq(amount[BG_W_BEND],30000);
    w->fold_goal=mag(amount[BG_W_FOLD]);
    w->back_goal=amount[BG_W_BACK];
    static const int16_t steps[5]={-4096,-1700,0,2396,4096},spans[9]={-8192,-6492,-4096,-2396,0,2396,4096,6492,8192};
    w->glide=pow2(rest_on(mq(amount[BG_W_SHIFT],4096),0,steps,5u))-4096; /* a fourth below or a fifth above, or an octave */
    w->rung=rest_on(mq(amount[BG_W_SPAN],8192),w->rung,spans,9u);
    const uint64_t period=(UINT64_C(1)<<44)/(step?step:1u);
    const uint64_t span=(period*(uint32_t)pow2(w->rung))>>12;
    /* A low-pass holds the sound up a little; the line is that much shorter. */
    const int32_t held=gill->kind==BG_GILL_LOW||gill->kind==BG_GILL_KEY?(int32_t)((period*(uint32_t)pow2(-16*(gill->low+(gill->high-gill->low)*gill->rest/32767)))>>12)*2/9:0;
    w->goal[0]=fit(span);if(w->goal[0]>held*2)w->goal[0]-=held;
    w->goal[1]=fit((span*ratio)>>12);
}
void bg_warp_fold(bg_warp *w,const bg_crease *how,int32_t depth){
    if(!w->running)return;
    if(!w->crease){if(!depth)return;bg_crest_clear(&w->crest);w->crease=how;}
    w->crest.goal=lim(depth,0,32767);
}
/* The first line again, folded inside one cycle of the note. */
__attribute__((noinline)) static int32_t folded(bg_warp *w,int32_t dry){
    bg_crest *const c=&w->crest;
    if(!(w->at&15u)){bg_crest_slow(c);if(!c->depth&&!c->goal){w->crease=0;return 0;}}
    bg_crest_step(c,w->note,dry);
    if(w->crease->kind==BG_FOLD_CREASE)return 0;
    c->point+=(lim(bg_hi(dry*256,c->inverse),-32767,32767)-c->point)/4;
    const uint32_t period=(UINT32_MAX/(w->note?w->note:1u))*1024u;                      /* Q12 of a quarter of it */
    return bg_scale((int32_t)(period>4000000u?4000000u:period),bg_crest_place(c,w->crease));
}
static int32_t tap(const int16_t *line,unsigned at,int32_t q12){
    const unsigned d=(unsigned)q12>>12;const int32_t f=q12&4095;
    const int32_t x=line[(at-d)&MASK],y=line[(at-d-1u)&MASK];
    return x+(((y-x)*f)>>12);
}
/* Two crossfaded read heads that run away from or toward the write head. */
static int32_t heads(bg_warp *w,const int16_t *line,int32_t length){
    if(!w->glide)return tap(line,w->at,length);
    const int32_t window=1200;
    const uint32_t p=w->grain>>16,q=(p+32768u)&65535u;
    const int32_t fade=p<32768u?(int32_t)p:(int32_t)(65535u-p);                   /* 0..32767 */
    const int32_t one=tap(line,w->at,lim(length+(int32_t)(p*(uint32_t)window>>4),4<<12,(int32_t)(BG_WARP_LINE-2u)<<12));
    const int32_t two=tap(line,w->at,lim(length+(int32_t)(q*(uint32_t)window>>4),4<<12,(int32_t)(BG_WARP_LINE-2u)<<12));
    return two+fast(one-two,fade);
}
/* All-pass over several samples; the coefficient may follow the signal. */
static int32_t stage(bg_warp *w,unsigned n,int32_t x,int32_t c){
    int32_t *cell=&w->ring[n][w->at&15u];
    const int32_t old=w->ring[n][(w->at-w->stretch-(n&1u))&15u],v=lim(x-fast(old,c),-900000,900000);
    *cell=v;return old+fast(v,c);
}
/* Once in 16 steps: how far the organ is open now. */
static BG_SELDOM void breathe(bg_warp *w){
    const bg_gill *const g=w->gill;
    w->swing+=(uint32_t)g->rate*1432u;       /* 2^32 / 3000 Hz / 1000 */
    int32_t loud=w->size*2;
    if(g->kind==BG_GILL_GATE){ /* only what is louder than just before lights the lamp */
        w->heard_echo+=(w->heard-w->heard_echo)/256+(w->heard>w->heard_echo);
        loud=(w->heard-w->heard_echo)*6;
    }
    const int32_t goal=lim(g->rest+fast(lim(loud,0,32767),g->follow)+fast(bg_sine_q15(w->swing),g->sway)+fast(w->turn,g->turn),0,32767);
    /* The cell sees light at once, and forgets it fast at first and then slower and slower. */
    if(g->kind==BG_GILL_GATE)w->open+=goal>w->open?(goal-w->open)/4:fast((goal-w->open)/90,w->open*7/8+4096);
    else w->open+=(goal-w->open)/(g->kind==BG_GILL_BUCKET?400:64); /* a clock does not jump */
    int32_t shown=(w->open-g->rest)*2;
    if(g->kind<=BG_GILL_HIGH){
        /* Twice the sine of half the angle, which a straight line will do for. */
        const uint64_t at=((uint64_t)w->note*(uint32_t)pow2(16*(g->low+(g->high-g->low)*w->open/32767)))>>12;
        const uint64_t cut=(at*25736u)>>28;     /* 2 pi, Q12, of a turn in 2^32 to Q15 */
        w->cut=cut>27000u?27000:(int32_t)cut;
        if(g->kind==BG_GILL_GATE)w->apart=32767-fast(32767-w->open,32767-w->open);
        if(g->kind==BG_GILL_KEY)set_key_gain(w);
    }else if(g->kind>=BG_GILL_ECHO){
        if(g->kind==BG_GILL_BUCKET){ /* buckets a step, Q16: four octaves from shut to open */
            w->cut=(int32_t)((65536u*BG_WARP_BUCKETS/48u/(uint32_t)g->low*(uint32_t)pow2(shown/4))>>12);w->echo_goal=g->high;
        }else w->echo_goal=fast(g->high,w->open);
        shown=w->heard_echo*4;
        w->heard_echo-=w->heard_echo/256+(w->heard_echo>0);
    }else w->apart=g->kind==BG_GILL_SPLIT?fast(g->high,w->open):fast(g->high,lim(shown,-32767,32767));
    w->shown=fast(lim(shown,-32767,32767),lim(w->wet*2,0,32767));
}
/* The circuit of Sallen and Key with equal parts. Two resistors in a row, a capacitor
 * behind each; the first one does not stand on the ground but on the output, K times as
 * large. At K = 3 that would sing by itself. Two diodes hold what it gets back, so the
 * louder it is, the less it rings: it screams when soft and growls when loud. */
__attribute__((noinline)) static int32_t key(bg_warp *w,int32_t x){
    /* Q12: 1.6 to 2.9, 2.2 at noon. One step late, it would already sing at less the further it opens. */
    const int32_t k=w->key_gain,v=fast(w->near,k*2)*4;
    const int32_t u=lim(v/128,-5793,5793),back=lim(v,-5793*128,5793*128)-((u*((u*u)>>13))>>12)/3*128;
    const int32_t node=w->band+back,on=fast(node-w->near,w->cut);
    w->near=lim(w->near+on,-4000000,4000000);
    w->band=lim(w->band+fast(x*64-node,w->cut)-on,-8000000,8000000);
    return fast(w->near/64,32767-(k-6600)*2);        /* the more it rings the softer, or only a whistle is left */
}
/* A state variable filter: low and band are kept 64 times as large. */
__attribute__((noinline)) static int32_t sieve(bg_warp *w,int32_t x){
    const unsigned kind=w->gill->kind;const int32_t q=kind==BG_GILL_BAND?13000:kind==BG_GILL_GATE?(w->gill->rest>AJAR?HELD:8200):32767+13500;
    w->near+=fast(w->band,w->cut);
    const int32_t damp=(int32_t)(((int64_t)w->band*q)>>15),high=x*64-w->near-damp;
    w->band=lim(w->band+fast(high,w->cut),-8000000,8000000);w->near=lim(w->near,-4000000,4000000);
    if(kind==BG_GILL_GATE)return fast(w->near/64,w->apart);
    return kind==BG_GILL_LOW?w->near/64:kind==BG_GILL_HIGH?high/64:(x+3*(damp/64))/4;
}
/* The first line, read where the organ wants it. */
__attribute__((noinline)) static int32_t elsewhere(bg_warp *w,int32_t length){
    const int32_t top=(int32_t)(BG_WARP_LINE-2u)<<12,d=fast(length,w->apart);
    if(w->gill->kind==BG_GILL_WOW)return heads(w,w->a,lim(length+d,4<<12,top));
    return (heads(w,w->a,length-d)+heads(w,w->a,lim(length+d,4<<12,top)))/2;
}
__attribute__((noinline)) static int32_t again(bg_warp *w){
    const uint32_t ms=(uint32_t)w->gill->low;const unsigned at=w->at>>2;
    const uint32_t back=lim((int32_t)(ms*12u),4,(int32_t)BG_WARP_ECHO-4);
    const int32_t x=w->late_line[(at-back)&(BG_WARP_ECHO-1u)],y=w->late_line[(at-back+1u)&(BG_WARP_ECHO-1u)];
    const int32_t now=x+(y-x)*(int32_t)(w->at&3u)/4,far=mag(now);
    if(far>w->heard_echo)w->heard_echo=far;
    w->echo+=(w->echo_goal-w->echo)/512;
    return now;
}
/* A bucket brigade. On every tick of its clock each bucket empties into the next; here the
 * place moves instead of the water. A full bucket spills a little. One pole before it and
 * one behind it keep the clock itself out, and go along with it. */
__attribute__((noinline)) static int32_t handed(bg_warp *w){
    const int32_t c=lim(w->cut*9/8,0,30000);
    w->quarter+=fast(w->a[(w->at-1u)&MASK]*16-w->quarter,c);
    w->near+=w->cut;
    if(w->near>65535){
        w->near-=65536;
        int16_t *const cell=&w->late_line[w->bucket++&(BG_WARP_BUCKETS-1u)];
        const int32_t x=lim(w->quarter/16,-32767,32767);
        w->apart=*cell;*cell=(int16_t)(x-fast(fast(x,x),x)/3);
        const int32_t far=mag(w->apart);if(far>w->heard_echo)w->heard_echo=far;
    }
    w->band+=fast(w->apart*16-w->band,c);
    w->echo+=(w->echo_goal-w->echo)/512;
    return w->band/16;
}
static int16_t kept(bg_warp *w,unsigned i,int32_t x){ /* a little air loss, no standing offset */
    w->low[i]+=fast(x-w->low[i],27500);
    w->dc[i]+=(w->low[i]*64-w->dc[i])/1024;
    return (int16_t)lim(w->low[i]-w->dc[i]/64,-32767,32767);
}
/* Odd, monotone return curve. Q14 round(16384*tanh(i/16)), linear
 * interpolation to four times the knee. No division in the audio path. */
static int32_t shape_return(int32_t x,int32_t extra,unsigned soft){
    static const uint16_t curve[65]={
        0,1023,2037,3036,4013,4960,5871,6743,7571,8353,
        9087,9771,10406,10993,11533,12027,12478,12888,13260,13595,
        13898,14171,14415,14634,14830,15005,15161,15300,15423,15533,
        15631,15718,15795,15863,15923,15977,16024,16066,16103,16136,
        16165,16190,16213,16233,16251,16266,16280,16292,16303,16312,
        16321,16328,16335,16341,16346,16350,16354,16358,16361,16363,
        16366,16368,16370,16372,16373,
    };
    const int32_t a=mag(x);
    const int32_t y=(a+(a*extra+32768)/65536)<<soft;
    const int32_t i=y>>10;
    int32_t out=curve[64];
    if(i<64)out=curve[i]+((curve[i+1]-curve[i])*(y&1023)+512)/1024;
    out=(out+(int32_t)soft)>>soft;
    return x<0?-out:out;
}
/* One step of the network. */
static void net(bg_warp *w,int32_t dry,int32_t aim){
    if(!(w->at&15u)){
        /* Whatever the knobs do to the sound, it stays about as loud. Only while
         * the instrument plays: what rings on afterwards may fade. */
        const int gate=w->gill->kind==BG_GILL_GATE;int32_t want=w->heard;
        if(want<aim&&(!gate||w->gill->rest>AJAR))want=aim;
        if(gate)want=fast(want,w->apart);                   /* a gate may close */
        if(want>1200&&w->made>50){
            const int32_t goal=lim((int32_t)((int64_t)want*4096/w->made),1500,32000);
            w->lift+=(goal-w->lift)/(goal>w->lift?256:32);
        }
        w->feed+=(w->feed_goal-w->feed)/16;w->bend+=(w->bend_goal-w->bend)/16;
        w->fold+=(w->fold_goal-w->fold)/16;w->back+=(w->back_goal-w->back)/16;
        w->wet+=(w->wet_goal-w->wet)/16+(w->wet_goal>w->wet)-(w->wet_goal<w->wet);
        if(!w->wet&&!w->wet_goal){w->running=0;w->returned=0;w->shown=0;return;}
        if(w->gill->kind)breathe(w);
        w->stay=32767-(w->gill->kind==BG_GILL_GATE?w->wet:w->wet*7/8);w->raise=4096+fast(w->lift-4096,w->wet);
    }
    /* A small change glides. For a larger one the new length fades in, or the loops
     * would sweep like a tape at every turn of a knob. */
    if(w->cross){
        w->cross+=40;
        if(w->cross>32767){w->cross=0;for(unsigned i=0;i<2u;++i)w->length[i]=w->next[i];}
    }else{
        const int32_t d=w->goal[0]-w->length[0];
        if(mag(d)>w->length[0]/32){w->cross=1;for(unsigned i=0;i<2u;++i)w->next[i]=w->goal[i];}
        else for(unsigned i=0;i<2u;++i)w->length[i]+=(w->goal[i]-w->length[i])/256;
    }
    w->grain-=(uint32_t)(w->glide*873);                  /* 2^32 / (1200 * 4096) */
    dry=lim(dry,-32767,32767);
    const unsigned organ=w->gill->kind,moved=organ==BG_GILL_SPLIT||organ==BG_GILL_WOW;
    const int creased=w->crease&&w->crease->kind==BG_FOLD_CREASE;
    const int32_t move=w->crease&&!creased?folded(w,dry):0;
    #define PLACE(x) (move?lim((x)+move,4<<12,(int32_t)(BG_WARP_LINE-2u)<<12):(x))
    int32_t a=moved?elsewhere(w,PLACE(w->length[0])):heads(w,w->a,PLACE(w->length[0])),b=tap(w->b,w->at,w->length[1]);
    if(w->cross){a+=fast((moved?elsewhere(w,PLACE(w->next[0])):heads(w,w->a,PLACE(w->next[0])))-a,w->cross);b+=fast(tap(w->b,w->at,w->next[1])-b,w->cross);}
    #undef PLACE
    if(organ==BG_GILL_GATE)a+=dry;                      /* the instrument itself goes through as well */
    if(organ==BG_GILL_KEY)a=key(w,a);
    else if(organ&&organ<=BG_GILL_HIGH)a=sieve(w,a);
    if(creased){(void)folded(w,a);if(w->crease){if(w->crest.lift>4096)w->crest.lift=4096;a=bg_crest_fold(&w->crest,a);}} /* never more than came in */
    /* The louder it gets, the less comes back: it can sing, but not run away. */
    const int32_t now=mag(a)>mag(b)?mag(a):mag(b);
    w->size+=now>w->size?(now-w->size)/8:-(w->size/2048+(w->size>0));
    int32_t g=fast(w->feed,lim(32767-(w->size-13000)*3,9000,32767));
    if(organ==BG_GILL_GATE&&w->gill->rest>AJAR)g=fast(g,HELD*7/8);  /* a gate that stays ajar: what it rings is not fed again */
    int32_t in=organ==BG_GILL_GATE?0:fast(dry,32767-mag(w->feed)*3/5);
    if(organ>=BG_GILL_ECHO){ /* the echo takes its share of what comes back, so the sum is the same */
        const int32_t old=organ==BG_GILL_BUCKET?handed(w):again(w),part=fast(g,w->echo);g-=part;in+=fast(old,part);
    }
    const int32_t turn=fast(a,w->fold);
    int32_t left,right;
    switch(w->kind){
    case BG_WARP_SPRING:{
        const int32_t c=lim(w->bend+turn,-30500,30500);
        for(unsigned n=0;n<BG_WARP_STAGES;++n)a=stage(w,n,a,n&1u?c:fast(c,27000));
        w->a[w->at&MASK]=kept(w,0,in+fast(a,g));w->b[w->at&MASK]=(int16_t)lim(a,-32767,32767);
        left=a;right=b;break;}
    case BG_WARP_NEST:{
        const int32_t c=lim(20000+fast(w->bend,12000)+turn/2,-30000,30000);
        const int32_t v=lim(a-fast(c,b),-32767,32767),out=b+fast(c,v);
        w->b[w->at&MASK]=(int16_t)v;w->a[w->at&MASK]=kept(w,0,in+fast(out,g));
        left=out;right=a;break;}
    default:{
        /* The angle may follow the sound: energy moves between the lines, but
         * none is made, so this never distorts by clipping. */
        const uint32_t angle=(uint32_t)(w->bend/2+turn/2+4096)<<16;
        const int32_t s=bg_sine_q15(angle),c=bg_sine_q15(angle+(UINT32_C(1)<<30));
        if(w->kind==BG_WARP_BRAID){
            const int32_t k=lim(w->bend+turn/2,-29000,29000);
            a=stage(w,1,stage(w,0,a,k),-k);b=stage(w,3,stage(w,2,b,-k),k);
        }
        const int32_t x=fast(a,c)-fast(b,s),y=fast(a,s)+fast(b,c);
        w->a[w->at&MASK]=kept(w,0,in+fast(x,g));w->b[w->at&MASK]=kept(w,1,in/2+fast(y,g));
        left=a;right=b;}
    }
    if(organ==BG_GILL_ECHO){
        w->quarter+=w->a[w->at&MASK];
        if((w->at&3u)==3u){w->late_line[(w->at>>2)&(BG_WARP_ECHO-1u)]=(int16_t)(w->quarter/4);w->quarter=0;}
    }
    ++w->at;
    left=lim(left,-60000,60000);right=lim(right,-60000,60000);
    for(unsigned k=0;k<3u;++k){w->late[0][k]=w->late[0][k+1u];w->late[1][k]=w->late[1][k+1u];}
    w->late[0][3]=left;w->late[1][3]=right;
    const int32_t room=lim(36000-w->size*2,0,32767);
    const int32_t back=lim(fast(fast(left,w->back),room),-32767,32767);
    /* Let the existing back slew and energy follower withdraw the boost. */
    w->returned=w->drive?shape_return(back,fast(mag(w->back),room)*w->drive/32,w->soft):back;
}
void bg_warp_tick(bg_warp *w,int32_t io[2],int32_t aim){
    if(!w->running)return;
    const int32_t before=mag(io[0]);
    w->half^=1u;
    if(w->half){
        w->heard+=before>w->heard?(before-w->heard)/8:-(w->heard/4096+(w->heard>0));
        w->held=io[0]+io[1];
    }else{
        net(w,(w->held+io[0]+io[1])/4,aim);
        if(!w->running)return;
    }
    for(unsigned i=0;i<2u;++i){
        const int32_t *y=w->late[i],wave=w->half?y[2]:(9*(y[1]+y[2])-y[0]-y[3])/16;
        io[i]=fast(io[i],w->stay)+fast(wave,w->wet);
    }
    if(w->half){
        const int32_t after=mag(io[0]);
        w->made+=after>w->made?(after-w->made)/8:-(w->made/4096+(w->made>0));
    }
    for(unsigned i=0;i<2u;++i)io[i]=bg_hi(io[i]*128,w->raise*8192);
}
