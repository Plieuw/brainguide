/* SPDX-License-Identifier: GPL-3.0-only */
#include "wind.h"
#include "sine.h"
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
/* Rates are the ones the drawings in ui/vector_display.c use. A second movement at
 * the same rate runs a quarter turn behind the first, which makes it circle. */
#define L BG_LOUD
const bg_critter_kind bg_critters[BG_ALL_MODELS]={
 /* stentor: cilia beat; touched, the bell shrinks back */ {{{L,BG_WAVE,14,36},{BG_P_NOISE,BG_WAVE,14,44},{BG_P_SIZE,BG_FLINCH,0,-45}},0,0},
 /* earthworm: a squeeze travels along it */ {{{BG_P_SIZE,BG_WAVE,6,26},{BG_P_FOCUS,BG_WAVE,6,18},{L,BG_WAVE,6,12}},0,0},
 /* jellyfish: pulses */ {{{L,BG_GULP,4,56},{BG_P_COLOR,BG_GULP,4,40},{BG_P_SIZE,BG_GULP,4,-22}},0,0},
 /* anemone: arms sway; touched, it hides them */ {{{BG_P_COMB,BG_WAVE,4,24},{BG_P_COLOR,BG_FLOW,3,18},{BG_P_FOCUS,BG_FLINCH,0,-40}},0,0},
 /* diatom: glass ribs shimmer */ {{{BG_P_COMB,BG_WAVE,8,60},{BG_P_NOISE,BG_WAVE,8,36},{L,BG_FLOW,8,34}},0,0},
 /* xylem: bubbles rise */ {{{BG_P_SIZE,BG_RISE,5,-34},{BG_P_NOISE,BG_RISE,3,24},{L,BG_RISE,5,12}},0,0},
 /* paramecium: its mouth opens and closes */ {{{BG_P_FOCUS,BG_WAVE,5,-30},{L,BG_WAVE,5,14},{BG_P_COLOR,BG_CURLED,0,-24}},0,0},
 /* tadpoles: a tail that wriggles */ {{{L,BG_WAVE,18,18},{BG_P_NOISE,BG_WAVE,18,16},{BG_P_POINT,BG_WAVE,6,20}},0,0},
 /* lamprey: rows of teeth turn; it bites */ {{{BG_P_COMB,BG_WAVE,2,30},{BG_P_COLOR,BG_WAVE,2,14},{BG_P_BUZZ,BG_FLINCH,0,45}},0,0},
 /* vocal folds: vowels, and a tremble */ {{{BG_P_SIZE,BG_WAVE,3,22},{BG_P_FOCUS,BG_FLOW,3,22},{L,BG_WAVE,22,10}},0,0},
 /* fern: uncurls after every pluck */ {{{BG_P_COLOR,BG_CURLED,0,-34},{BG_P_SIZE,BG_CURLED,0,24},{BG_P_COMB,BG_WAVE,6,16}},0,0},
 /* neuron: a spike runs along the axon */ {{{BG_P_COLOR,BG_SPARK,10,90},{L,BG_SPARK,10,100},{BG_P_NOISE,BG_SPARK,10,60}},0,0},
 /* tree rings: grows slowly, layer on layer */ {{{BG_P_SIZE,BG_GROW,0,26},{BG_P_COMB,BG_WAVE,6,18},{BG_P_COLOR,BG_FLOW,1,16}},0,0},
 /* roots: reach down, and rattle what they meet */ {{{BG_P_SIZE,BG_GROW,0,34},{BG_P_BUZZ,BG_FLOW,3,22},{BG_P_COMB,BG_FLOW,2,18}},0,0},
 /* cochlea: hears high at the door, low at the heart */ {{{BG_P_COLOR,BG_CURLED,0,36},{BG_P_SIZE,BG_CURLED,0,-24},{BG_P_BUZZ,BG_WAVE,20,22}},0,0},
 /* feather: rustles at the touch, then flutters */ {{{BG_P_CHIFF,BG_FLINCH,0,55},{L,BG_WAVE,9,16},{BG_P_COLOR,BG_WAVE,9,18}},0,0},
 /* moth: wings */ {{{L,BG_WAVE,6,30},{BG_P_NOISE,BG_WAVE,6,24},{BG_P_COLOR,BG_WAVE,6,18}},0,0},
 /* amoeba: flows */ {{{BG_P_SIZE,BG_FLOW,2,40},{BG_P_FOCUS,BG_FLOW,3,26},{L,BG_GULP,3,14}},0,0},
 /* mitosis: one becomes two, back and forth */ {{{BG_P_SPLIT,BG_WAVE,2,46},{L,BG_WAVE,2,16},{BG_P_COLOR,BG_CURLED,0,20}},0,0},
 /* mycelium: messages run through the threads */ {{{BG_P_BUZZ,BG_SPARK,5,70},{BG_P_FOCUS,BG_SPARK,6,-90},{L,BG_SPARK,7,120}},0,0},
 /* heart: lub, dub */ {{{BG_S_BRIGHT,BG_FLINCH,0,-16},{BG_S_ROOM,BG_WAVE,4,24},{BG_STILL,BG_STILL,0,0}},1,52},
 /* fishbone: ribs rattle one after the other */ {{{BG_S_WIRES,BG_WAVE,19,34},{BG_S_BRIGHT,BG_WAVE,19,14},{L,BG_WAVE,19,16}},0,0},
 /* tortoise: slow, heavy, and in no hurry to stop */ {{{BG_S_SHELL,BG_CURLED,0,-26},{BG_S_RING,BG_GROW,0,22},{BG_S_ROOM,BG_WAVE,5,20}},0,0},
 /* flytrap: snap, a smaller mouth, and then it slowly opens again */ {{{BG_S_SHELL,BG_FLINCH,0,-34},{BG_S_AIR,BG_FLINCH,0,30},{BG_S_BRIGHT,BG_CURLED,0,20}},0,0},
 /* dandelion: seeds leave in gusts */ {{{L,BG_FLOW,8,24},{BG_S_AIR,BG_FLOW,5,26},{BG_S_BRIGHT,BG_CURLED,0,18}},0,0},
 /* toadstool: spores drift down */ {{{BG_S_WIRES,BG_RISE,3,30},{L,BG_RISE,3,-16},{BG_S_AIR,BG_WAVE,3,18}},0,0},
 /* sunflower: opens towards the light */ {{{BG_S_BRIGHT,BG_CURLED,0,-34},{L,BG_WAVE,2,16},{BG_S_AIR,BG_GROW,0,24}},0,0},
 /* manta: wing beats */ {{{L,BG_GULP,4,55},{BG_S_AIR,BG_GULP,4,28},{BG_S_SHELL,BG_WAVE,4,24}},0,0},
 /* beetle: six feet after every knock */ {{{BG_S_SHELL,BG_FLINCH,0,26},{BG_S_AIR,BG_WAVE,8,18},{BG_STILL,BG_STILL,0,0}},3,45},
 /* tendril: winds itself up */ {{{BG_S_WIRES,BG_GROW,0,20},{L,BG_WAVE,12,20},{BG_S_AIR,BG_WAVE,12,20}},0,0}
};
#undef L
void bg_critter_clear(bg_critter *c){*c=(bg_critter){0,0,0,0,3000,0,0,0,0};}
void bg_critter_touch(bg_critter *c,unsigned model,int32_t force){
    const bg_critter_kind *k=&bg_critters[model];
    c->flinch=c->curled=32767*256;
    c->gap=lim(c->since,0,3000);c->since=0;
    c->left=k->again;c->strength=force;
    /* A heart takes a third of the beat, however fast it is played; feet just run. */
    c->wait=k->again==1?lim(c->gap/3,120,420):90;
}
int32_t bg_critter_step(bg_critter *c,unsigned model,int32_t loud){
    const int32_t level=lim(loud*2,0,16384);
    c->energy+=(level-c->energy)/(level>c->energy?70:400);
    c->clock+=(uint32_t)(4800+c->energy)*27u;
    c->flinch-=c->flinch>>8;c->curled-=c->curled>>10;
    if(c->since<3000)++c->since;
    if(!c->left||--c->wait>0)return 0;
    const bg_critter_kind *k=&bg_critters[model];
    --c->left;c->strength=c->strength*k->force/100;c->wait=90-(k->again-c->left)*12;
    return c->strength;
}
static int32_t wave(uint32_t phase){return bg_sine_q15(phase);}
int32_t bg_critter_moves(const bg_critter *c,unsigned model,unsigned i){
    const bg_move *m=&bg_critters[model].move[i];
    const uint32_t p=c->clock*m->rate+(i<<30);int32_t x=0;
    switch(m->kind){
    case BG_WAVE:x=wave(p);break;
    case BG_GULP:x=wave(p-(i<<30));x=x>0?x:x/3;break;               /* all of it at once */
    case BG_FLOW:x=(wave(p)+wave(c->clock*(m->rate*2u+1u))+wave(0u-c->clock*(m->rate+3u)+(3u<<29)))/3;break;
    case BG_SPARK:{const uint32_t at=c->clock*m->rate;x=at<UINT32_C(477218588)?wave(at*4u+(at>>1)):0;break;} /* half a sine */
    case BG_RISE:{const int32_t up=(int32_t)((p-(i<<30))>>17);x=up<30000?up:(32767-up)*10;break;}
    case BG_FLINCH:return c->flinch/256*m->depth/100;
    case BG_CURLED:return c->curled/256*m->depth/100;
    case BG_GROW:return (32767-c->curled/256)*m->depth/100;
    default:return 0;
    }
    /* Half as wide at rest as when it plays loud. */
    return (x*m->depth/100)*(100+c->energy/164)/200;
}
