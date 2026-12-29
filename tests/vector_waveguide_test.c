/* SPDX-License-Identifier: GPL-3.0-only */
#include "../dsp/vector_waveguide.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int16_t pool[BG_VECTOR_POOL_DEFAULT+2];
static bg_vector_mesh mesh;
static uint32_t rng=113u;
static uint32_t random32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void geometry(unsigned n){
    bg_vector_port_config p[BG_VECTOR_PORTS];
    bg_vector_edge_config edges[BG_VECTOR_EDGES];
    for(unsigned i=0;i<n;++i)p[i]=(bg_vector_port_config){(uint16_t)(4096u/n),
        (100u+i*11u)*65536u+12345u,31000,2200};
    for(unsigned i=1;i<n;++i)edges[i-1]=(bg_vector_edge_config){(uint8_t)(i-1),(uint8_t)i,(int16_t)(4000+i*700)};
    pool[0]=12345;pool[4097]=-12345;
    assert(bg_vector_init(&mesh,pool+1,4096,p,n));
    assert(bg_vector_set_edges(&mesh,edges,n-1));
    assert(mesh.used==4096u/n*n&&pool[0]==12345&&pool[4097]==-12345);
}
static void scatter_test(void){
    geometry(8);
    bg_vector_edge_config e[BG_VECTOR_EDGES];
    for(unsigned i=0;i<BG_VECTOR_EDGES;++i){
        e[i]=(bg_vector_edge_config){(uint8_t)(i%8),(uint8_t)((i+1+i/8)%8),2000};
    }
    assert(bg_vector_set_edges(&mesh,e,BG_VECTOR_EDGES));
    for(unsigned trial=0;trial<10000;++trial){
        int16_t in[8];int32_t out[8];int64_t before=0,after=0;
        for(unsigned i=0;i<8;++i){in[i]=(int16_t)((int32_t)(random32()>>16)-32768);before+=(int64_t)in[i]*in[i];}
        for(unsigned i=0;i<mesh.edges;++i)assert(bg_vector_set_angle(&mesh,i,(int16_t)((int32_t)(random32()%65535u)-32767)));
        bg_vector_scatter(&mesh,in,out);
        for(unsigned i=0;i<8;++i)after+=(int64_t)out[i]*out[i];
        assert(after<=before);
    }
    for(unsigned i=0;i<mesh.edges;++i)assert(bg_vector_set_angle(&mesh,i,0));
    int16_t in[8]={32767,-32768,1234,-5678,0,1,-1,50};int32_t out[8];
    bg_vector_scatter(&mesh,in,out);for(unsigned i=0;i<8;++i)assert(out[i]==in[i]);
}
static void morph_test(unsigned n){
    geometry(n);
    const uint32_t base=mesh.port[0].base;
    assert(bg_vector_shift(&mesh,98304,2400));
    uint32_t prev=base;
    int16_t in[8]={12000},out[8];
    for(unsigned k=0;k<2400;++k){
        bg_vector_tick(&mesh,in,out);in[0]=0;
        assert(mesh.port[0].delay<=prev);prev=mesh.port[0].delay;
    }
    assert(!mesh.shift_left&&mesh.port[0].delay==(uint32_t)(((uint64_t)base*65536u+49152u)/98304u));
    const uint32_t current=mesh.port[0].delay;
    assert(!bg_vector_shift(&mesh,256,100)&&mesh.port[0].delay==current&&!mesh.shift_left);
    assert(bg_vector_shift(&mesh,65536,2400));
    for(unsigned k=0;k<77;++k)bg_vector_tick(&mesh,0,out);
    assert(bg_vector_shift(&mesh,81920,128));
    for(unsigned k=0;k<128;++k)bg_vector_tick(&mesh,0,out);
    for(unsigned i=0;i<n;++i)assert(mesh.port[i].delay==mesh.port[i].target);
    assert(!mesh.shift_left);
    assert(bg_vector_shift(&mesh,65536,0));
    for(unsigned i=0;i<n;++i)assert(mesh.port[i].delay==mesh.port[i].base);
    /* Verify every allocated lane is non-overlapping and tails decay. */
    int peak[8]={0};
    in[0]=12000;
    for(unsigned k=0;k<48000;++k){
        bg_vector_tick(&mesh,in,out);in[0]=0;
        for(unsigned i=0;i<n;++i){
            int a=abs(out[i]);if(a>peak[i])peak[i]=a;
            if(k>40000)assert(a<100);
        }
    }
    assert(peak[0]>1000);
    for(unsigned i=1;i<n;++i){
        assert(mesh.port[i].offset>=mesh.port[i-1].offset+mesh.port[i-1].capacity);
        assert(peak[i]>0);
    }
    assert(pool[0]==12345&&pool[4097]==-12345);
    printf("%u ports: %u samples arena; phase ramps, coupling, tail and guard checks passed\n",n,mesh.used);
}
static void impulse_test(void){
    bg_vector_port_config p={32,8u<<16,32767,0};
    int16_t x=9000,y=0;
    assert(bg_vector_init(&mesh,pool,4096,&p,1));
    for(unsigned n=0;n<8;++n){bg_vector_tick(&mesh,&x,&y);x=0;assert(y==0);}
    bg_vector_tick(&mesh,&x,&y);assert(y==9000);
    const bg_vector_port_config bad={4,9u<<16,32767,0};
    assert(!bg_vector_init(&mesh,pool,4096,&bad,1)&&mesh.port[0].capacity==32);
}
static void asymmetric(void){
    /* Bass fundamental and octave below, six compact sympathetic paths.
     * Reserve exact capacities instead of wasting half the arena per lane. */
    bg_vector_port_config p[8]={{876,(uint32_t)((48000ull<<16)/55u),31000,2200},
        {1748,(uint32_t)((96000ull<<16)/55u),31000,2200}};
    for(unsigned i=2;i<8;++i)p[i]=(bg_vector_port_config){244,(90+i*14u)<<16,31000,2200};
    assert(bg_vector_init(&mesh,pool+1,4096,p,8)&&mesh.used==4088);
    uint32_t delays[8];
    for(unsigned i=0;i<8;++i)delays[i]=mesh.port[i].delay;
    assert(!bg_vector_shift(&mesh,60000,100)); /* bass lacks downward travel reserve */
    for(unsigned i=0;i<8;++i)assert(mesh.port[i].delay==delays[i]);
    delays[1]=1000u<<16; /* independently move one vector component */
    assert(bg_vector_delays(&mesh,delays,777));
    for(unsigned k=0;k<777;++k)bg_vector_tick(&mesh,0,0);
    for(unsigned i=0;i<8;++i)assert(mesh.port[i].delay==delays[i]);
    puts("Asymmetric 55/27.5 Hz + six shorter guides: 4088 samples, independent retuning passed.");
}
static void spectrum(void){
    /* 220 Hz round trip, independent control-rate ratio shift before impulse. */
    static int16_t sample[2][16384];
    bg_vector_port_config p={512,(uint32_t)((48000ull<<16)/220u),32400,100};
    for(unsigned c=0;c<2;++c){
        assert(bg_vector_init(&mesh,pool,4096,&p,1));
        if(c)assert(bg_vector_shift(&mesh,98304,0));
        for(unsigned n=0;n<16384;++n){
            int16_t x=n==0?16000:0;
            bg_vector_tick(&mesh,&x,&sample[c][n]);
        }
    }
    for(unsigned n=0;n<16384;++n)printf("%d,%d\n",sample[0][n],sample[1][n]);
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--spectrum")){spectrum();return 0;}
    impulse_test();scatter_test();asymmetric();
    for(unsigned n=1;n<=8;++n)morph_test(n);
    printf("Vector mesh metadata: %zu bytes; external 4096-sample pool: 8192 bytes.\n",sizeof mesh);
}
