/* SPDX-License-Identifier: GPL-3.0-only */
#include "string_tail.h"
#include "fixed.h"
#define Q INT32_C(32768)
int32_t bg_string_disperse(int32_t *x,int32_t *y,int16_t stiff,int32_t input){
    int32_t v=input*256;
    for(unsigned i=0;i<2u;++i){
        const int32_t out=x[i]+bg_scale(v-y[i],stiff);
        x[i]=v;y[i]=out;v=out;
    }
    v=(v+128)>>8;
    return v>32767?32767:v<-32767?-32767:v;
}
int bg_tail_capture(bg_string_tail *t,const bg_vector_mesh *m,unsigned c){
    if(c>=m->count||c>=BG_TAIL_COURSES)return 0;
    const bg_vector_port *p=&m->port[c];
    bg_tail_course *d=&t->course[c];
    d->offset=c?(uint16_t)(t->course[c-1u].offset+t->course[c-1u].capacity):0u;
    t->used=t->ready=0;for(unsigned i=0;i<BG_TAIL_RUN;++i)t->ahead[i].wave[1]=0;
    d->capacity=p->capacity/2u;
    if((uint32_t)d->offset+d->capacity>BG_TAIL_SAMPLES)return 0;
    d->write=0;d->delay=p->delay/2u;d->damping=p->damping;
    d->previous=p->older;d->carry=0;
    /* From the newest sample back in time, in two straight runs, and no further
     * than the loop reaches: its length never changes again. */
    unsigned reach=(d->delay>>16)+4u;if(reach>d->capacity)reach=d->capacity;
    const int16_t *line=m->pool+p->offset;int16_t *to=t->line+d->offset+d->capacity,*const end=to-reach;
    unsigned at=p->write?p->write:p->capacity;int32_t newer=line[at-1u];
    while(to>end){
        if(at<2u){ /* across the seam */
            const int32_t one=line[at?0u:p->capacity-1u],two=line[p->capacity-(at?1u:2u)];
            *--to=(int16_t)((newer+2*one+two)/4);newer=two;at=p->capacity-(at?1u:2u);continue;
        }
        unsigned n=at/2u;if(n>(unsigned)(to-end))n=(unsigned)(to-end);
        for(const int16_t *from=line+at;n--;at-=2u){
            from-=2;*--to=(int16_t)(bg_pair(from,1u|(2u<<16),newer)>>2);newer=from[0];
        }
    }
    return 1;
}
/* Where a read lands: the newer of its two samples. */
static int32_t place(const bg_tail_course *d,uint32_t delay){
    const int32_t at=(int32_t)d->write-(int32_t)(delay>>16);return at<0?at+d->capacity:at;
}
static int32_t least(int32_t a,int32_t b){return a<b?a:b;}
/* A stretch of the line, a fraction of a sample late. */
static void between(const int16_t *line,int32_t a,int32_t size,uint32_t delay,int32_t *v,const int32_t *end){
    const uint32_t share=(delay&65535u)>>2,weights=bg_weights(share,16384u);
    if(!a){ /* across the seam */
        *v=(line[size-1]*(int32_t)share+line[0]*(16384-(int32_t)share)+8192)>>14;v+=3;a=1;
    }
    for(const int16_t *older=line+a-1;v<end;v+=3)*v=bg_pair(older++,weights,8192)>>14;
}
/* One course for a whole run, in short passes that each fit the registers;
 * course 0 also gives the wave at the pickup. */
static void course(bg_string_tail *t,unsigned c){
    bg_tail_course *const d=&t->course[c];
    int16_t *const line=t->line+d->offset;
    const int32_t size=d->capacity,whole=(int32_t)(d->delay>>16);
    /* Read before this sample is written, hence one place nearer. */
    const uint32_t near=t->pickup>(2u<<16)?t->pickup-(1u<<16):1u<<16;
    for(int32_t done=0,n;done<(int32_t)BG_TAIL_RUN;done+=n){
        /* No further than a pass may run ahead of the next, and no wrap. */
        const int32_t at=d->write,a=place(d,d->delay),b=place(d,near);
        n=least(least((int32_t)BG_TAIL_RUN-done,size-at),least(size-a,whole-1));
        if(!c)n=least(n,least(size-b,size-2-(int32_t)(near>>16)));
        if(n<1)n=1;
        int32_t *const from=&t->ahead[done].wave[c],*const end=from+n*3;
        between(line,a,size,d->delay,from,end);
        /* Always: at zero stiffness each section is still one sample of delay.
         * Twice the stored history, which saves the doubling in every product. */
        if(d->dispersive){
            const int32_t stiff=d->stiff;int32_t x0=d->x[0]*2,y0=d->y[0]*2,y1=d->y[1]*2;
            for(int32_t *v=from;v<end;v+=3){
                const int32_t in=*v*512,one=x0+2*bg_wide(in-y0,stiff),two=y0+2*bg_wide(one-y1,stiff);
                x0=in;y0=one;y1=two;*v=bg_sat((two+256)>>9);
            }
            d->x[0]=x0/2;d->x[1]=d->y[0]=y0/2;d->y[1]=y1/2;
        }
        {   const int32_t damping=d->damping,gain=d->gain;int32_t previous=d->previous,carry=d->carry,loudest=t->loudest;int16_t *write=line+at;
            for(const int32_t *w=from;w<end;w+=3){
                const int32_t v=*w,back=bg_scale(v*256+(((previous-v)*damping)>>7),gain);
                previous=v;
                const int32_t m=v^(v>>31);if(m>loudest)loudest=m;
                /* Never louder than v, so it always fits. */
                int32_t stored=0;
                if(back<=-256){stored=back+carry+128;carry=stored&255;stored>>=8;}
                else if(back>=256){stored=back+carry-128;carry=stored&255;stored>>=8;}
                else carry=0;
                *write++=(int16_t)stored;
            }
            d->previous=(int16_t)previous;d->carry=(int16_t)carry;t->loudest=loudest;
        }
        if(!c){int32_t *const v=&t->ahead[done].pickup;between(line,b,size,near,v,v+n*3);}
        d->write=(uint16_t)(at+n==size?0:at+n);
    }
}
const bg_tail_wave *bg_tail_next(bg_string_tail *t){
    if(t->used==t->ready){
        if(!t->courses)return 0;
        t->loudest=0;
        for(unsigned c=0;c<t->courses;++c)course(t,c);
        t->used=0;t->ready=BG_TAIL_RUN;
        /* About 0.17 s time constant: longer than any period in range. */
        t->peak-=(t->peak>>10)+8;
        if(t->loudest*256>t->peak)t->peak=t->loudest*256;
        if(t->peak<6*256)t->courses=0;
    }
    return &t->ahead[t->used++];
}
