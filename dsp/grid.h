/* SPDX-License-Identifier: GPL-3.0-only
 * One row of a struck grid at a time; this is where most of a gong's time goes. On the
 * Cortex-M7 two nodes at once, the plain C beside it gives the same bits. Only
 * solid.c includes this. What lies outside the object is always zero, so a row of a
 * plate may be done one node too far, as long as that node is put back. */
#ifndef BG_GRID_H
#define BG_GRID_H
#include "solid.h"
#include "fixed.h"
#define GRID_W ((int)BG_SOLID_WIDTH)
#define GRID_LAP(q,i) ((q)[(i)-1]+(q)[(i)+1]+(q)[(i)+GRID_W]+(q)[(i)-GRID_W]-4*(q)[i])
#if defined(__ARM_FEATURE_DSP) && defined(__thumb2__) && !defined(GRID_PLAIN)
#define GRID_ROW [w]"i"(4*GRID_W),[w4]"i"(4*GRID_W+4),[up]"n"(-4*GRID_W)
/* Up to one node further than n: u and v are zero there. */
static inline void grid_ahead(int32_t *w,const int32_t *u,const int32_t *v,int n,int32_t c){
    const int32_t *const end=u+((n+1)&~1);int32_t a,b,d,e;
    __asm__ volatile("1:\n\tldrd %[a],%[b],[%[u]],#8\n\tldrd %[d],%[e],[%[v]],#8\n\t"
        "smmla %[a],%[d],%[c],%[a]\n\tsmmla %[b],%[e],%[c],%[b]\n\tstrd %[a],%[b],[%[to]],#8\n\t"
        "cmp %[u],%[end]\n\tbne 1b"
        :[a]"=&r"(a),[b]"=&r"(b),[d]"=&r"(d),[e]"=&r"(e),[u]"+r"(u),[v]"+r"(v),[to]"+r"(w)
        :[c]"r"(c),[end]"r"(end):"cc","memory");
}
static __attribute__((noinline)) void grid_lap(int32_t *m,const int32_t *q,int n){
    int32_t *to=m;const int32_t *const end=m+((n+1)&~1);int32_t left=q[-1],here=q[0],a,b,d,e,r,t;
    __asm__ volatile("1:\n\tldrd %[a],%[b],[%[q],#%c[up]]\n\tldrd %[d],%[e],[%[q],#%c[w]]\n\tldrd %[r],%[t],[%[q],#4]\n\t"
        "add %[q],#8\n\tadd %[a],%[d]\n\tadd %[b],%[e]\n\tadd %[a],%[left]\n\tadd %[b],%[here]\n\tadd %[a],%[r]\n\tadd %[b],%[t]\n\t"
        "sub %[a],%[a],%[here],lsl #2\n\tsub %[b],%[b],%[r],lsl #2\n\tmov %[left],%[r]\n\tmov %[here],%[t]\n\t"
        "strd %[a],%[b],[%[to]],#8\n\tcmp %[to],%[end]\n\tbne 1b"
        :[a]"=&r"(a),[b]"=&r"(b),[d]"=&r"(d),[e]"=&r"(e),[r]"=&r"(r),[t]"=&r"(t),[left]"+r"(left),[here]"+r"(here),[q]"+r"(q),[to]"+r"(to)
        :[end]"r"(end),GRID_ROW:"cc","memory");
    if(n&1)m[n]=0;
}
static __attribute__((noinline)) void grid_bend(int32_t *u,int32_t *v,const int32_t *q,int n,int32_t tight,int32_t bend,int32_t loss){
    const struct {const int32_t *q;int32_t *v,*u,*end;int32_t tight,bend,loss,left,here;} job={q,v,u,v+((n+1)&~1),tight,bend,loss,q[-1],q[0]};
    register const void *at __asm__("r0")=&job; /* every register there is, so they are named */
    __asm__ volatile("ldm r0,{r0-r8}\n1:\n\t"
        "ldrd r11,r12,[r0,#%c[up]]\n\tldr lr,[r0,#%c[w]]\n\tldrd r9,r10,[r0,#4]\n\tadd r11,lr\n\tldr lr,[r0,#%c[w4]]\n\tadd r0,#8\n\tadd r12,lr\n\t"
        "add r11,r7\n\tadd r12,r8\n\tadd r11,r9\n\tldr r7,[r1]\n\tadd r12,r10\n\tsub r11,r11,r8,lsl #2\n\tsub r12,r12,r9,lsl #2\n\t"
        "smmul r11,r11,r5\n\tsmmul lr,r7,r6\n\tsmmla r7,r8,r4,r7\n\tldr r8,[r1,#4]\n\tsub r7,r11\n\tsmmul r12,r12,r5\n\tsub r7,lr\n\t"
        "smmul lr,r8,r6\n\tsmmla r8,r9,r4,r8\n\tsub r8,r12\n\tldrd r11,r12,[r2]\n\tsub r8,lr\n\tadd r11,r7\n\tstrd r7,r8,[r1],#8\n\t"
        "add r12,r8\n\tmov r7,r9\n\tcmp r1,r3\n\tmov r8,r10\n\tstrd r11,r12,[r2],#8\n\tbne 1b"
        :"+r"(at):GRID_ROW:"r1","r2","r3","r4","r5","r6","r7","r8","r9","r10","r11","r12","lr","cc","memory");
    if(n&1)v[n]=u[n]=0;
}
/* Here the next node may have another k: exactly n. */
static __attribute__((noinline)) void grid_pull(int32_t *u,int32_t *v,const int32_t *q,int n,int32_t k,int32_t loss){
    if(n<1)return;
    if(n&1){--n;const int32_t now=bg_hi_add(v[n],GRID_LAP(q,n),k)-bg_hi(v[n],loss);v[n]=now;u[n]+=now;if(!n)return;}
    const struct {const int32_t *q;int32_t *v,*u,*end;int32_t k,loss,left,here;} job={q,v,u,v+n,k,loss,q[-1],q[0]};
    register const void *at __asm__("r0")=&job;
    __asm__ volatile("ldm r0,{r0-r7}\n1:\n\t"
        "ldrd r10,r11,[r0,#%c[up]]\n\tldrd r12,lr,[r0,#%c[w]]\n\tldrd r8,r9,[r0,#4]\n\tadd r0,#8\n\t"
        "add r10,r12\n\tadd r11,lr\n\tldrd r12,lr,[r1]\n\tadd r10,r6\n\tadd r11,r7\n\tadd r10,r8\n\tadd r11,r9\n\t"
        "sub r10,r10,r7,lsl #2\n\tsub r11,r11,r8,lsl #2\n\tsmmul r6,r12,r5\n\tsmmla r10,r10,r4,r12\n\tsmmul r7,lr,r5\n\tsmmla r11,r11,r4,lr\n\t"
        "ldrd r12,lr,[r2]\n\tsub r10,r6\n\tsub r11,r7\n\tadd r12,r10\n\tadd lr,r11\n\tstrd r10,r11,[r1],#8\n\t"
        "mov r6,r8\n\tcmp r1,r3\n\tmov r7,r9\n\tstrd r12,lr,[r2],#8\n\tbne 1b"
        :"+r"(at):GRID_ROW:"r1","r2","r3","r4","r5","r6","r7","r8","r9","r10","r11","r12","lr","cc","memory");
}
#undef GRID_ROW
#else
static inline void grid_ahead(int32_t *w,const int32_t *u,const int32_t *v,int n,int32_t c){for(int i=0;i<n;++i)w[i]=bg_hi_add(u[i],v[i],c);}
static inline void grid_lap(int32_t *m,const int32_t *q,int n){for(int i=0;i<n;++i)m[i]=GRID_LAP(q,i);}
static inline void grid_bend(int32_t *u,int32_t *v,const int32_t *q,int n,int32_t tight,int32_t bend,int32_t loss){
    for(int i=0;i<n;++i){const int32_t now=bg_hi_add(v[i],q[i],tight)-bg_hi(GRID_LAP(q,i),bend)-bg_hi(v[i],loss);v[i]=now;u[i]+=now;}
}
static inline void grid_pull(int32_t *u,int32_t *v,const int32_t *q,int n,int32_t k,int32_t loss){
    for(int i=0;i<n;++i){const int32_t now=bg_hi_add(v[i],GRID_LAP(q,i),k)-bg_hi(v[i],loss);v[i]=now;u[i]+=now;}
}
#endif
#endif
