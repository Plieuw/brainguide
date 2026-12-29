/* SPDX-License-Identifier: GPL-3.0-only */
#include "string_tail.h"
#define Q INT32_C(32768)
int32_t bg_string_disperse(int32_t *x,int32_t *y,int16_t stiff,int32_t input){
    int32_t v=input*256;
    for(unsigned i=0;i<2u;++i){
        const int32_t out=x[i]+(int32_t)((int64_t)stiff*(v-y[i])/Q);
        x[i]=v;y[i]=out;v=out;
    }
    v=(v+(v<0?-128:128))/256;
    return v>32767?32767:v<-32767?-32767:v;
}
int bg_tail_capture(bg_string_tail *t,const bg_vector_mesh *m,unsigned c){
    if(c>=m->count||c>=BG_TAIL_COURSES)return 0;
    const bg_vector_port *p=&m->port[c];
    bg_tail_course *d=&t->course[c];
    d->offset=c?(uint16_t)(t->course[c-1u].offset+t->course[c-1u].capacity):0u;
    d->capacity=p->capacity;
    if((uint32_t)d->offset+d->capacity>BG_TAIL_SAMPLES)return 0;
    d->write=p->write;d->delay=p->delay;d->damping=p->damping;
    d->previous=p->previous;d->carry=0;
    for(unsigned i=0;i<p->capacity;++i)t->line[d->offset+i]=m->pool[p->offset+i];
    return 1;
}
static int32_t read_line(const bg_string_tail *t,const bg_tail_course *d,uint32_t delay){
    const unsigned n=delay>>16;
    unsigned a=d->write+d->capacity-n;
    if(a>=d->capacity)a-=d->capacity;
    const unsigned b=a?a-1u:d->capacity-1u;
    const int32_t x=t->line[d->offset+a],y=t->line[d->offset+b];
    return x+(int32_t)(((int64_t)(y-x)*(int32_t)((delay&65535u)>>1)+Q/2)>>15);
}
void bg_tail_tick(bg_string_tail *t,int32_t out[BG_TAIL_COURSES],int32_t *pickup){
    int32_t loudest=0;
    out[1]=0;
    for(unsigned c=0;c<t->courses;++c){
        bg_tail_course *d=&t->course[c];
        int32_t v=read_line(t,d,d->delay);
        /* Always: at zero stiffness each section is still one sample of delay. */
        if(d->dispersive)v=bg_string_disperse(d->x,d->y,d->stiff,v);
        out[c]=v;
        const int32_t filtered=v*256+(int32_t)((int64_t)((d->previous-v)*256)*d->damping/Q);
        d->previous=(int16_t)v;
        const int32_t back=(int32_t)((int64_t)filtered*d->gain/Q);
        int32_t stored=0;
        if(back>-256&&back<256)d->carry=0;
        else{const int32_t sum=back+d->carry-(back>0?128:-128);stored=sum/256;d->carry=(int16_t)(sum%256);}
        t->line[d->offset+d->write]=(int16_t)(stored>32767?32767:stored<-32767?-32767:stored);
        if(++d->write==d->capacity)d->write=0;
        if(v<0)v=-v;
        if(v>loudest)loudest=v;
    }
    *pickup=read_line(t,&t->course[0],t->pickup);
    /* About 0.17 s time constant: longer than any period in range. */
    t->peak-=(t->peak>>13)+1;
    if(loudest*256>t->peak)t->peak=loudest*256;
    if(t->peak<6*256)t->courses=0;
}
