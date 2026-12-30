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
            from-=2;const int32_t two=from[0];
            *--to=(int16_t)((newer+2*from[1]+two)>>2);newer=two;
        }
    }
    return 1;
}
static int32_t read_line(const bg_string_tail *t,const bg_tail_course *d,uint32_t delay){
    const unsigned n=delay>>16;
    unsigned a=d->write+d->capacity-n;
    if(a>=d->capacity)a-=d->capacity;
    const unsigned b=a?a-1u:d->capacity-1u;
    const int32_t x=t->line[d->offset+a],y=t->line[d->offset+b];
    return x+(((y-x)*(int32_t)((delay&65535u)>>1)+Q/2)>>15);
}
void bg_tail_tick(bg_string_tail *t,int32_t out[BG_TAIL_COURSES],int32_t *pickup){
    int32_t loudest=0;
    out[1]=0;
    /* Before this sample is written, hence one place nearer. */
    *pickup=read_line(t,&t->course[0],t->pickup>(2u<<16)?t->pickup-(1u<<16):1u<<16);
    for(unsigned c=0;c<t->courses;++c){
        bg_tail_course *const d=&t->course[c];
        int16_t *const line=t->line+d->offset;
        const int32_t size=d->capacity,at=d->write,f=(int32_t)((d->delay&65535u)>>1);
        int32_t a=at-(int32_t)(d->delay>>16);if(a<0)a+=size;
        const int32_t x=line[a],y=line[a?a-1:size-1];
        int32_t v=x+(((y-x)*f+Q/2)>>15);
        /* Always: at zero stiffness each section is still one sample of delay. */
        if(d->dispersive){
            const int32_t s=d->stiff,in=v*256,one=d->x[0]+bg_scale(in-d->y[0],s),two=d->x[1]+bg_scale(one-d->y[1],s);
            d->x[0]=in;d->y[0]=one;d->x[1]=one;d->y[1]=two;
            v=(two+128)>>8;if(v>32767)v=32767;if(v<-32767)v=-32767;
        }
        out[c]=v;
        const int32_t back=bg_scale(v*256+(((d->previous-v)*(int32_t)d->damping)>>7),d->gain);
        d->previous=(int16_t)v;
        int32_t stored=0,carry=0;
        if(back<=-256||back>=256){const int32_t sum=back+d->carry-(back>0?128:-128);stored=sum>>8;carry=sum&255;}
        d->carry=(int16_t)carry;d->write=(uint16_t)(at+1==size?0:at+1);
        line[at]=(int16_t)(stored>32767?32767:stored<-32767?-32767:stored);
        if(v<0)v=-v;
        if(v>loudest)loudest=v;
    }
    /* About 0.17 s time constant: longer than any period in range. */
    t->peak-=(t->peak>>13)+1;
    if(loudest*256>t->peak)t->peak=loudest*256;
    if(t->peak<6*256)t->courses=0;
}
