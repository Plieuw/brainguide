/* SPDX-License-Identifier: GPL-3.0-only */
#include "vector_waveguide.h"
#include "../core/sine.h"
#include "fixed.h"
#define Q INT32_C(32768)
static int valid_delay(uint16_t capacity,uint32_t q){
    return capacity>=4u&&q>=UINT32_C(131072)&&q<=((uint32_t)(capacity-2u)<<16);
}
static int16_t sat(int32_t v){v=bg_sat(v);return (int16_t)(v==-32768?-32767:v);}
int bg_vector_init(bg_vector_mesh *m,int16_t *pool,uint16_t pool_samples,
                   const bg_vector_port_config *p,unsigned count){
    if(!m||!pool||!p||!count||count>BG_VECTOR_PORTS||pool_samples>BG_VECTOR_POOL_MAX)return 0;
    uint32_t used=0;
    for(unsigned i=0;i<count;++i){
        if(!valid_delay(p[i].capacity,p[i].delay_q16)||p[i].decay_q15>32767||p[i].damping_q15>32767)return 0;
        used+=p[i].capacity;if(used>pool_samples)return 0;
    }
    m->pool=pool;m->used=(uint16_t)used;m->count=(uint8_t)count;m->edges=0;
    m->shift_total=m->shift_left=0;
    m->feedback_q15=32768u;m->feedback_total=m->feedback_left=0;
    m->angle_total=m->angle_left=m->turned=0;
    uint16_t offset=0;
    for(unsigned i=0;i<count;++i){
        bg_vector_port *d=&m->port[i];
        d->offset=offset;d->line=pool+offset;d->capacity=p[i].capacity;d->write=0;
        d->damping=p[i].damping_q15;d->contact=0;d->decay=(int16_t)p[i].decay_q15;
        d->previous=d->older=0;d->carry=0;d->base=d->delay=d->target=p[i].delay_q16;
        d->increment=d->remainder=d->error=0;
        offset=(uint16_t)(offset+d->capacity);
    }
    for(unsigned i=0;i<used;++i)pool[i]=0;
    return 1;
}
/* Shared exact integer ramp. Division only when a new movement is ordered. */
static void ramp_setup(bg_vector_ramp *r,int32_t start,int32_t target,uint16_t n){
    *r=(bg_vector_ramp){0,0,0};
    if(n){int32_t delta=target-start;r->increment=delta/(int32_t)n;r->remainder=delta%(int32_t)n;}
}
/* Ramps move every other sample, by two steps: nobody hears 48 kHz stairs. An
 * odd length starts with a single step. How many are due, given what is left. */
static int32_t due(uint16_t *left,uint16_t total){
    const uint16_t now=--*left;
    return now&1u?0:now+1u==total?1:2;
}
static int32_t ramp_next(bg_vector_ramp *r,int32_t current,int32_t n,int32_t steps){
    current+=r->increment*steps;int32_t e=r->error+r->remainder*steps;
    if(e>=n){++current;e-=n;if(e>=n){++current;e-=n;}}
    else if(e<=-n){--current;e+=n;if(e<=-n){--current;e+=n;}}
    r->error=e;return current;
}
static void coefficients(bg_vector_edge *e,int16_t angle){
    /* Signed Q15 quarter-turn; no division in angle morphs. Exact axes at
     * the two endpoints, sub-0.003-degree difference elsewhere. */
    const uint32_t phase=(uint32_t)(angle==32767?INT32_C(1073741824):
        angle==-32767?-INT32_C(1073741824):(int32_t)angle*32768);
    int32_t c=bg_sine_q15(phase+UINT32_C(1073741824)),s=bg_sine_q15(phase);
    /* LUT and quantization may round a point slightly outside the unit circle.
     * Correct whenever coefficients change; truncation cannot add energy. */
    while((uint32_t)(c*c)+(uint32_t)(s*s)>(uint32_t)Q*Q){
        if((c<0?-c:c)>=(s<0?-s:s))c+=c>0?-1:1;
        else s+=s>0?-1:1;
    }
    e->cosine=c*65536;e->sine=s*65536;e->angle=angle;
}
BG_SELDOM int bg_vector_set_edges(bg_vector_mesh *m,const bg_vector_edge_config *e,unsigned count){
    if(!m||!m->count||count>BG_VECTOR_EDGES||(count&&!e))return 0;
    for(unsigned i=0;i<count;++i)
        if(e[i].a>=m->count||e[i].b>=m->count||e[i].a==e[i].b||e[i].angle_q15==INT16_MIN)return 0;
    for(unsigned i=0;i<count;++i){
        m->edge[i].a=e[i].a;m->edge[i].b=e[i].b;
        coefficients(&m->edge[i],e[i].angle_q15);
    }
    m->edges=(uint8_t)count;m->angle_total=m->angle_left=0;return 1;
}
int bg_vector_set_angle(bg_vector_mesh *m,unsigned edge,int16_t angle){
    if(!m||edge>=m->edges||angle==INT16_MIN)return 0;
    coefficients(&m->edge[edge],angle);
    m->angle_ramp[edge]=(bg_vector_ramp){0,0,0};return 1;
}
/* Keep ramp setup compact on the module. Audio-rate advancement stays hot. */
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops")
#endif
int bg_vector_morph_angles(bg_vector_mesh *m,const int16_t *angle,uint16_t frames){
    if(!m||!m->count||(m->edges&&!angle))return 0;
    for(unsigned i=0;i<m->edges;++i)if(angle[i]==INT16_MIN)return 0;
    for(unsigned i=0;i<m->edges;++i){
        ramp_setup(&m->angle_ramp[i],m->edge[i].angle,angle[i],frames);
        if(!frames)coefficients(&m->edge[i],angle[i]);
    }
    m->angle_total=m->angle_left=frames;if(!frames)m->turned=0;return 1;
}
int bg_vector_feedback(bg_vector_mesh *m,uint16_t master,const bg_vector_feedback_config *p,uint16_t frames){
    if(!m||!m->count||!p||master>32768u)return 0;
    for(unsigned i=0;i<m->count;++i)
        if(p[i].return_q15==INT16_MIN||p[i].damping_q15>32767u)return 0;
    ramp_setup(&m->master_ramp,m->feedback_q15,master,frames);
    for(unsigned i=0;i<m->count;++i){
        ramp_setup(&m->return_ramp[i],m->port[i].decay,p[i].return_q15,frames);
        ramp_setup(&m->damping_ramp[i],m->port[i].damping,p[i].damping_q15,frames);
        if(!frames){m->port[i].decay=p[i].return_q15;m->port[i].damping=p[i].damping_q15;}
    }
    if(!frames)m->feedback_q15=master;
    /* Nothing to do for a ramp that goes nowhere. */
    int moves=m->master_ramp.increment||m->master_ramp.remainder;
    for(unsigned i=0;i<m->count;++i)moves|=m->return_ramp[i].increment||m->return_ramp[i].remainder||m->damping_ramp[i].increment||m->damping_ramp[i].remainder;
    m->feedback_total=m->feedback_left=moves?frames:0;return 1;
}
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
static void advance_feedback(bg_vector_mesh *m){
    int32_t steps;
    if(m->feedback_left&&(steps=due(&m->feedback_left,m->feedback_total))){
        m->feedback_q15=(uint16_t)ramp_next(&m->master_ramp,m->feedback_q15,m->feedback_total,steps);
        for(unsigned i=0;i<m->count;++i){
            bg_vector_ramp *const g=&m->return_ramp[i],*const d=&m->damping_ramp[i];
            if(g->increment|g->remainder)m->port[i].decay=(int16_t)ramp_next(g,m->port[i].decay,m->feedback_total,steps);
            if(d->increment|d->remainder)m->port[i].damping=(uint16_t)ramp_next(d,m->port[i].damping,m->feedback_total,steps);
        }
    }
    if(m->angle_left&&(steps=due(&m->angle_left,m->angle_total))){
        for(unsigned i=0;i<m->edges;++i){
            if(!(m->angle_ramp[i].increment|m->angle_ramp[i].remainder))continue;
            const int16_t a=(int16_t)ramp_next(&m->angle_ramp[i],m->edge[i].angle,m->angle_total,steps);
            /* The rotation itself follows in steps of four samples. */
            if(a!=m->edge[i].angle){m->edge[i].angle=a;m->turned|=(uint16_t)(1u<<i);}
            if(((m->turned>>i)&1u)&&(!(((m->angle_left>>1)+i)&1u)||!m->angle_left)){coefficients(&m->edge[i],a);m->turned&=(uint16_t)~(1u<<i);}
        }
    }
}
int bg_vector_delays(bg_vector_mesh *m,const uint32_t *q,uint16_t frames){
    if(!m||!m->count||!q)return 0;
    for(unsigned i=0;i<m->count;++i)if(!valid_delay(m->port[i].capacity,q[i]))return 0;
    for(unsigned i=0;i<m->count;++i){
        bg_vector_port *p=&m->port[i];
        p->target=q[i];p->error=0;
        if(!frames){p->delay=q[i];p->increment=p->remainder=0;}
        else {
            const int32_t delta=(int32_t)q[i]-(int32_t)p->delay;
            p->increment=delta/(int32_t)frames;p->remainder=delta%(int32_t)frames;
        }
    }
    m->shift_total=m->shift_left=frames;return 1;
}
int bg_vector_shift(bg_vector_mesh *m,uint32_t ratio,uint16_t frames){
    if(!m||!m->count||!ratio)return 0;
    uint32_t q[BG_VECTOR_PORTS];
    for(unsigned i=0;i<m->count;++i){
        uint64_t v=(((uint64_t)m->port[i].base<<16)+ratio/2u)/ratio;
        if(v>UINT32_MAX)return 0;
        q[i]=(uint32_t)v;
    }
    return bg_vector_delays(m,q,frames);
}
static void advance(bg_vector_mesh *m){
    if(!m->shift_left)return;
    const int32_t steps=due(&m->shift_left,m->shift_total),total=m->shift_total;
    if(!steps)return;
    for(bg_vector_port *p=m->port,*const end=p+m->count;p<end;++p){
        int32_t q=(int32_t)p->delay+p->increment*steps,error=p->error+p->remainder*steps;
        if(error>=total){++q;error-=total;if(error>=total){++q;error-=total;}}
        else if(error<=-total){--q;error+=total;if(error<=-total){--q;error+=total;}}
        p->error=error;p->delay=(uint32_t)q;
    }
}
/* In place; input components may use the full int16 range plus 8 extra bits. */
static void rotate(const bg_vector_mesh *m,int32_t *v){
#pragma GCC unroll 4
    for(const bg_vector_edge *e=m->edge,*const end=e+m->edges;e<end;++e){
        if(!e->angle)continue; /* exact identity at angle zero */
        /* Up to sqrt(8)*full scale may concentrate in one component. */
        int32_t *const one=v+e->a,*const two=v+e->b;
        const int32_t a=*one*2,b=*two*2,c=e->cosine,s=e->sine;
        *one=bg_hi_sub(bg_hi(a,c),b,s);
        *two=bg_hi_add(bg_hi(a,s),b,c);
    }
}
void bg_vector_scatter(const bg_vector_mesh *m,const int16_t *input,int32_t *out){
    for(unsigned i=0;i<m->count;++i)out[i]=input[i];
    rotate(m,out);
}
static int16_t read_port(const bg_vector_port *p,uint32_t delay){
    const uint32_t share=(delay&65535u)>>2;const int32_t size=p->capacity;
    int32_t a=(int32_t)p->write-(int32_t)(delay>>16);
    if(a<0)a+=size;
    const int16_t *const line=p->line;
    /* Round to nearest without a sign bias. */
    if(a)return (int16_t)(bg_pair(line+a-1,bg_weights(share,16384u),8192)>>14);
    return (int16_t)((line[size-1]*(int32_t)share+line[0]*(16384-(int32_t)share)+8192)>>14);
}
int16_t bg_vector_tap(const bg_vector_mesh *m,unsigned port,uint32_t delay){
    if(port>=m->count)return 0;
    const bg_vector_port *p=&m->port[port];
    if(delay<(1u<<16))delay=1u<<16;
    const uint32_t max=(uint32_t)(p->capacity-2u)<<16;
    if(delay>max)delay=max;
    return read_port(p,delay);
}
/* The loops below are written out for the usual four and five ports. */
#define EACH(i,count) _Pragma("GCC unroll 5") for(unsigned i=0;i<(count);++i)
#define SIZED(call,m) do{if((m)->count==5u)call(5u);else if((m)->count==4u)call(4u);else call((m)->count);}while(0)
#define ALWAYS static inline __attribute__((__always_inline__))
ALWAYS void read_all(const bg_vector_mesh *m,const int32_t *correction,int16_t *taps,unsigned count){
    EACH(i,count){
        const bg_vector_port *const p=&m->port[i];
        int32_t d=(int32_t)p->delay; /* both stay far below 2^30 */
        if(correction)d+=correction[i];
        const int32_t size=p->capacity;
        if(d<(2<<16))d=2<<16;
        if((d>>16)>=size-2)d=(size-2)*65536;
        taps[i]=read_port(p,(uint32_t)d);
    }
}
void bg_vector_read(bg_vector_mesh *m,const int32_t *correction,int16_t *taps){
    advance(m);advance_feedback(m);
#define CALL(n) read_all(m,correction,taps,n)
    SIZED(CALL,m);
#undef CALL
}
/* The return path keeps 8 extra bits and carries the final remainder to the next
 * sample. Truncating every stage to 16 bits made all quiet tails end equally
 * fast, whatever the loop gain. Half an LSB of pull toward zero per pass and
 * silence below one LSB keep rounding noise from sustaining an idle tone. */
/* Optional unilateral string/bridge contact, inside the return. */
static __attribute__((noinline)) int32_t touch(int32_t x,int32_t contact){
    if(x<=0)return x;
    const int64_t bent=((int64_t)x*x/(256*Q))*21000/Q;
    return x-(int32_t)(bent*contact/Q);
}
ALWAYS void write_all(bg_vector_mesh *m,const int16_t *taps,const int16_t *excitation,unsigned count){
    int32_t wave[BG_VECTOR_PORTS];
    EACH(i,count){
        bg_vector_port *const p=&m->port[i];const int32_t v=taps[i];
        int32_t filtered=v*256+(((p->older-v)*(int32_t)p->damping)>>7);
        p->older=p->previous;p->previous=(int16_t)v;
        if(p->contact)filtered=touch(filtered,p->contact);
        wave[i]=bg_scale(filtered,p->decay);
    }
    const int32_t master=m->feedback_q15;
    if(master)rotate(m,wave);
    if(master!=32768)for(unsigned i=0;i<count;++i)wave[i]=(int32_t)(((int64_t)wave[i]*master)/Q);
    EACH(i,count){
        bg_vector_port *const p=&m->port[i];
        const int32_t feedback=wave[i];const unsigned at=p->write;
        int32_t stored=0,carry=0;
        if(feedback>=256){const int32_t sum=feedback+p->carry-128;stored=sum>>8;carry=sum&255;}
        else if(feedback<=-256){const int32_t sum=feedback+p->carry+128;stored=sum>>8;carry=sum&255;}
        if(excitation)stored+=excitation[i];
        p->carry=(int16_t)carry;p->write=(uint16_t)(at+1u==p->capacity?0u:at+1u);
        p->line[at]=sat(stored);
    }
}
void bg_vector_write(bg_vector_mesh *m,const int16_t *taps,const int16_t *excitation){
#define CALL(n) write_all(m,taps,excitation,n)
    SIZED(CALL,m);
#undef CALL
}
void bg_vector_tick(bg_vector_mesh *m,const int16_t *excitation,int16_t *taps){
    int16_t incoming[BG_VECTOR_PORTS];
    bg_vector_read(m,0,incoming);bg_vector_write(m,incoming,excitation);
    if(taps)for(unsigned i=0;i<m->count;++i)taps[i]=incoming[i];
}
