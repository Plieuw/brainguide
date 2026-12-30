/* SPDX-License-Identifier: GPL-3.0-only
 * Original impulse-driven demonstration of the experimental vector feedback
 * network. Host only; same frequency-dependent all-pass on OUT 2. */
#include "../dsp/vector_waveguide.h"
#include "../core/allpass.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#define FS 48000u
#define FRAMES (FS*5u)
static bg_vector_mesh mesh;
static int16_t pool[BG_VECTOR_POOL_DEFAULT];
static void u16(FILE *f,uint16_t v){fputc(v&255,f);fputc(v>>8,f);}
static void u32(FILE *f,uint32_t v){u16(f,(uint16_t)v);u16(f,(uint16_t)(v>>16));}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    const unsigned hz[8]={220,330,440,275,385,165,550,290};
    bg_vector_port_config p[8];
    bg_vector_feedback_config feedback[8];
    bg_vector_edge_config edges[7];
    int16_t angles[7]={12500,-9000,11000,15000,-7000,10000,-9000};
    uint32_t delays[8];
    for(unsigned i=0;i<8;++i){
        delays[i]=(uint32_t)(((uint64_t)FS<<16)/hz[i]);
        p[i]=(bg_vector_port_config){512,delays[i],32400,(uint16_t)(300+i*500)};
        feedback[i]=(bg_vector_feedback_config){32400,(uint16_t)(300+i*500)};
        if(i)edges[i-1]=(bg_vector_edge_config){(uint8_t)(i-1),(uint8_t)i,0};
    }
    if(!bg_vector_init(&mesh,pool,4096,p,8)||!bg_vector_set_edges(&mesh,edges,7)||
       !bg_vector_feedback(&mesh,31500,feedback,0))return 2;
    bg_allpass ap;if(!bg_allpass_init(&ap,FS,440000))return 2;
    FILE *f=fopen(argv[1],"wb");if(!f)return 2;
    fwrite("RIFF",1,4,f);u32(f,36+FRAMES*4);fwrite("WAVEfmt ",1,8,f);u32(f,16);u16(f,1);u16(f,2);
    u32(f,FS);u32(f,FS*4);u16(f,4);u16(f,16);fwrite("data",1,4,f);u32(f,FRAMES*4);
    int peak=0;uint64_t energy[5]={0};
    for(unsigned n=0;n<FRAMES;++n){
        /* Introduce sympathetic paths without reallocating or clearing. */
        if(n==FS){
            if(!bg_vector_morph_angles(&mesh,angles,FS/2)||
               !bg_vector_feedback(&mesh,32768,feedback,FS/2))return 2;
        }
        /* Change some reflection polarities and shift only the sympathetic
         * geometry, leaving the principal round-trip length unchanged. */
        if(n==FS*2){
            feedback[2].return_q15=-31600;feedback[5].return_q15=-32000;
            for(unsigned i=1;i<8;++i)delays[i]=delays[i]*3u/4u;
            if(!bg_vector_feedback(&mesh,32768,feedback,FS/2)||
               !bg_vector_delays(&mesh,delays,FS/2))return 2;
        }
        if(n==FS*4){
            for(unsigned i=0;i<7;++i)angles[i]=0;
            if(!bg_vector_morph_angles(&mesh,angles,FS/2)||
               !bg_vector_feedback(&mesh,0,feedback,FS/2))return 2;
        }
        int16_t input[8]={0},tap[8];
        /* Short bipolar displacement burst every half-second, not a melody. */
        const unsigned k=n%(FS/2);
        if(n<FS*4&&k<80u){
            const int32_t tri=k<40u?(int32_t)k*400:(int32_t)(80u-k)*400;
            input[0]=(int16_t)(tri-8000);
        }
        bg_vector_tick(&mesh,input,tap);
        int32_t mix=4*(int32_t)tap[0];
        for(unsigned i=1;i<8;++i)mix+=tap[i];
        /* Fixed audition gain; fail rather than clip if the script changes. */
        const int32_t scaled=mix*3/22;
        if(scaled>16383||scaled<-16383){fclose(f);return 2;}
        const int16_t dry=(int16_t)scaled,wet=bg_allpass_tick(&ap,dry);
        if(abs(dry)>peak)peak=abs(dry);
        energy[n/FS]+=(uint64_t)((int32_t)dry*dry);
        u16(f,(uint16_t)dry);u16(f,(uint16_t)wet);
    }
    int failed=ferror(f);failed|=fclose(f)!=0;
    for(unsigned i=0;i<5;++i)printf("second %u: direct energy %llu\n",i+1,(unsigned long long)energy[i]);
    printf("Vector feedback morph: peak %d Q15; one arena, eight paths.\n",peak);
    return failed||peak<100||!energy[0]||!energy[1]||!energy[2]||!energy[3]||energy[4]>=energy[3];
}
