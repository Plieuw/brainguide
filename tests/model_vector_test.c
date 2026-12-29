/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static bg_wind w;
int main(void){
    assert(bg_wind_init(&w,BG_WIND_RATE));
    for(unsigned model=0;model<BG_MODEL_COUNT;++model){
        assert(bg_wind_select(&w,model));
        assert(w.model==model&&w.mesh.pool==w.arena);
        assert(w.mesh.count>=3u&&w.mesh.count<=5u&&w.mesh.edges==w.mesh.count-1u);
        assert(w.mesh.used<=BG_VECTOR_POOL_DEFAULT);
        unsigned primary=1u+bg_wind_info(model)->secondary,total=0;
        int peak[BG_VECTOR_PORTS]={0};
        for(unsigned i=0;i<w.mesh.count;++i){
            assert(w.mesh.port[i].offset==total);
            total+=w.mesh.port[i].capacity;
            assert(w.mesh.port[i].delay<=((uint32_t)(w.mesh.port[i].capacity-2u)<<16));
        }
        assert(total==w.mesh.used);
        assert((w.mesh.port[0].decay<0)==!!bg_wind_info(model)->closed);
        for(unsigned n=0;n<12000u;++n){
            bg_wind_tick(&w);
            for(unsigned i=0;i<w.mesh.count;++i){
                const bg_vector_port *p=&w.mesh.port[i];
                unsigned last=p->write?p->write-1u:p->capacity-1u;
                int a=abs(w.arena[p->offset+last]);if(a>peak[i])peak[i]=a;
            }
        }
        for(unsigned i=0;i<w.mesh.count;++i)assert(peak[i]>0);
        const uint16_t nominal=16384u,frames=480u;
        assert(bg_wind_feedback(&w,0,0,frames));
        assert(!bg_wind_feedback(&w,32769u,nominal,frames));
        assert(!bg_wind_feedback(&w,0,32768u,frames));
        for(unsigned n=0;n<frames;++n)bg_wind_tick(&w);
        assert(w.mesh.feedback_q15==0&&w.mesh.feedback_left==0&&w.mesh.angle_left==0);
        for(unsigned i=0;i<w.mesh.edges;++i)assert(w.mesh.edge[i].angle==0);
        for(unsigned n=0;n<20;++n){
            bg_wind_tick(&w);
            for(unsigned i=primary;i<w.mesh.count;++i){
                const bg_vector_port *p=&w.mesh.port[i];
                unsigned last=p->write?p->write-1u:p->capacity-1u;
                assert(w.arena[p->offset+last]==0);
            }
        }
        assert(bg_wind_feedback(&w,32768u,nominal,frames));
        assert(bg_wind_glide(&w,2u*bg_wind_info(model)->pitch_millihz,10));
        for(unsigned n=0;n<frames;++n)bg_wind_tick(&w);
        assert(w.mesh.feedback_q15==32768u&&w.mesh.feedback_left==0&&w.mesh.angle_left==0);
        assert(w.glide.total==0&&w.mesh.pool==w.arena&&w.model==model);
        for(unsigned i=0;i<w.mesh.edges;++i)assert(w.mesh.edge[i].angle!=0);
        printf("%-20s: %u guides, %u samples, aux peaks",bg_wind_info(model)->name,w.mesh.count,w.mesh.used);
        for(unsigned i=primary;i<w.mesh.count;++i)printf(" %d",peak[i]);
        puts("");
    }
    printf("All models share exactly one %zu-byte state (%zu bytes of samples).\n",sizeof w,sizeof w.arena);
}
