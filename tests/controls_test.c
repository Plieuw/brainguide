/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/controls.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bg_wind w;static bg_controls c;static uint16_t in[BG_INPUTS];static unsigned jacks;
static uint16_t voct(double s){return (uint16_t)lrint((((25.71-s)/60)+1)/2*65535);} /* stock default */
static uint16_t trig(int on){return on?20000:60000;}
/* Any height, 1 = the input's full scale (about 8 V). */
static uint16_t height(double v){return (uint16_t)lrint(((.4-v)/.6+1)/2*65535);}
static uint16_t lean(double v){return (uint16_t)lrint(((.49-v)/.6+1)/2*65535);}
static void home(void){for(unsigned i=0;i<BG_INPUTS;++i)in[i]=32768;in[BG_IN_VOCT]=voct(0);in[BG_IN_TRIG]=trig(0);in[BG_IN_MODEL_CV]=32768;jacks=0;}
static double energy;
static void run(unsigned halves){
    energy=0;
    for(unsigned h=0;h<halves;++h){
        const unsigned m=bg_controls_update(&c,&w,in,jacks);
        if(m!=w.model){assert(bg_wind_select(&w,m));bg_controls_selected(&c,&w);}
        for(unsigned i=0;i<64;++i){const int v=bg_wind_tick(&w).out1;assert(abs(v)<=16383);energy+=(double)v*v;}
    }
    energy=sqrt(energy/(halves*64.));
}
static double semis(void){return 12*log2((double)w.step*96000/4294967296./130.8127827);}
static void fresh(unsigned model){home();bg_controls_init(&c);assert(bg_wind_init(&w,96000));c.anchor=(uint8_t)model;run(3);assert(w.model==model);}
static void near(double got,double want,double room){if(fabs(got-want)>room)printf("got %.4f, want %.4f\n",got,want);assert(fabs(got-want)<=room);}
static void put(uint8_t *p,float f){memcpy(p,&f,4);}
int main(void){
    double worst=0;
    for(int s=-36*4096;s<=60*4096;s+=37){const double e=fabs(1200*log2(bg_pitch_millihz(s)/130812.7827)-s*100/4096.);if(e>worst)worst=e;}
    assert(worst<.25);
    /* V/OCT: one volt an octave from C3, FREQ one octave either way. */
    fresh(BG_CLARINET);
    double error=0;
    for(int s=-12;s<=36;s+=3){in[BG_IN_VOCT]=voct(s);run(60);error=fmax(error,fabs(semis()-s));}
    assert(error<.03);
    in[BG_IN_VOCT]=voct(0);in[BG_IN_FREQ]=65535;run(200);near(semis(),12,.02);
    in[BG_IN_FREQ]=0;run(200);near(semis(),-12,.02);
    in[BG_IN_FREQ]=33100;run(300);near(semis(),0,.01); /* noon has a resting place */
    /* FREQ rests on pure intervals, wide enough to find by hand, and glides between. */
    static const double pure[13]={1/2.,3/5.,5/8.,2/3.,3/4.,5/6.,1,6/5.,5/4.,4/3.,3/2.,5/3.,2};
    unsigned resting=0,turns=0;double before=-12;
    for(int k=0;k<13;++k)for(int off=-1800;off<=1800;off+=1800){
        const long at=lrint(k*65535/12.)+off;if(at<0||at>65535)continue;
        in[BG_IN_FREQ]=(uint16_t)at;run(300);near(semis(),12*log2(pure[k]),.01);
    }
    in[BG_IN_FREQ]=0;run(300);
    for(long at=0;at<65536;at+=128){
        in[BG_IN_FREQ]=(uint16_t)at;run(80);const double now=semis();
        assert(now>before-.03&&now-before<1.2);++turns;if(fabs(now-before)<.001)++resting;before=now;
    }
    printf("FREQ rests over %u of %u places\n",resting,turns);assert(resting>turns*4/5&&resting<turns*9/10);
    in[BG_IN_FREQ]=(uint16_t)lrint(6.5*65535/12);run(300);near(semis(),1.578,.05); /* halfway to the minor third */
    /* Noise of +-12 counts stays under two cents. */
    double lo=99,hi=-99;for(unsigned i=0;i<400;++i){in[BG_IN_VOCT]=(uint16_t)(voct(7)+rand()%25-12);run(1);if(i>100){lo=fmin(lo,semis());hi=fmax(hi,semis());}}
    assert(hi-lo<.02);
    /* A knob at rest is one value, however rough its reading, and a turn is
     * followed at once. Both on every knob, from quiet to quite bad. */
    static const uint8_t pots[7]={BG_IN_FREQ,BG_IN_TIMBRE,BG_IN_MORPH,BG_IN_TIMBRE_AMOUNT,BG_IN_FM_AMOUNT,BG_IN_MORPH_AMOUNT,BG_IN_HARMONICS};
    for(unsigned k=0;k<7;++k)for(int rough=4;rough<=64;rough*=4){
        home();in[pots[k]]=45000;run(3);unsigned moves=0,late=0;int32_t was=0;
        #define ROUGH(v) (uint16_t)((v)+rand()%(2*rough+1)-rough)
        for(unsigned i=0;i<4500;++i){in[pots[k]]=ROUGH(45000);(void)bg_controls_update(&c,&w,in,0);if(i>900&&c.input[pots[k]]!=was)++moves;was=c.input[pots[k]];}
        for(late=0;late<100&&abs(c.input[pots[k]]/256-58000)>650;++late){in[pots[k]]=ROUGH(58000);(void)bg_controls_update(&c,&w,in,0);}
        if(!k||moves>40)printf("Knob %u, noise +-%d: %u of 3600 updates move, a turn arrives in %.1f ms\n",k,rough,moves,late*2/3.);
        assert(moves<200&&late<30);
    }
    /* A slow turn is a line, not a staircase, and the ends are reached. */
    home();run(100);for(int v=40000;v<44000;++v){in[BG_IN_TIMBRE]=(uint16_t)v;const int32_t was=c.input[BG_IN_TIMBRE];(void)bg_controls_update(&c,&w,in,0);assert(v<40100||(c.input[BG_IN_TIMBRE]>=was&&c.input[BG_IN_TIMBRE]-was<8*256));}
    in[BG_IN_TIMBRE]=65150;run(60);assert(c.dial[1]>32750);in[BG_IN_TIMBRE]=380;run(60);assert(c.dial[1]<-32750);
    /* Leaving noon is no jump. */
    home();run(100);int32_t shown=0;for(int v=32768;v<38000;v+=20){in[BG_IN_TIMBRE]=(uint16_t)v;run(1);assert(v<32900||(c.dial[1]>=shown&&c.dial[1]-shown<700));shown=c.dial[1];}
    /* MODEL held and let go: neither layer jumps, both go the way of the hand. */
    home();run(100);{
        const int room=c.space[0];(void)bg_controls_shift(&c,1);run(20);assert(c.space[0]==room&&c.dial[0]==0);
        in[BG_IN_HARMONICS]=34500;run(40);assert(c.space[0]>=room&&c.space[0]<room+2500&&c.dial[0]==0);
        in[BG_IN_HARMONICS]=65535;run(60);assert(c.space[0]>32700&&c.dial[0]==0);
        assert(bg_controls_shift(&c,0));run(60);assert(c.dial[0]==0);
        in[BG_IN_HARMONICS]=60000;run(60);assert(c.dial[0]<-500&&c.dial[0]>-6000&&c.space[0]>32700);
        in[BG_IN_HARMONICS]=0;run(60);in[BG_IN_HARMONICS]=32768;run(60);assert(c.dial[0]==0);
        assert(!bg_controls_shift(&c,1));run(20);assert(!bg_controls_shift(&c,0)&&c.space[0]>32700);
    }
    /* The reverb does what its four knobs say, for every model, loud or quiet, and nothing else
     * moves it. GUIDE-0.24 to 0.32 let each model drive it: it kept coming and going. */
    {
        static bg_space room;static const int16_t at[4]={0,10000,16384,32767};
        for(unsigned m=0;m<BG_ALL_MODELS;++m){
            fresh(m);bg_space_init(&room);w.space=&room;
            run(1);
            const unsigned home=bg_wind_home(m);
            assert(room.room==(home==BG_TREE?BG_WOOD:home==BG_SEA?BG_TIDE:home==BG_DREAM?BG_CHOIR:BG_AIR));
            for(unsigned k=0;k<4;++k){
                for(unsigned i=0;i<4;++i)c.space[i]=at[(k+i)&3u];
                for(unsigned i=0;i<4000;++i){
                    w.critter.energy=i&1024u?16384:0;(void)bg_controls_update(&c,&w,in,0);
                    assert(room.to_size==c.space[0]&&room.to_tone==c.space[1]&&room.to_decay==c.space[2]&&room.to_mix==c.space[3]);
                }
            }
            w.space=0;
        }
        fresh(9);bg_space_init(&room);w.space=&room;
        /* Changing instruments: it is gone within 3 ms, and the room rings on. */
        c.space[0]=c.space[2]=20000;c.space[3]=32767;run(3000);w.leaving=1;double left=0,loudest=0;
        for(unsigned i=0;i<960;++i){const int v=bg_wind_tick(&w).out1;if(i>=300)left+=abs(v);else loudest+=abs(v);}
        assert(w.hush==32768u&&left>1000&&loudest>1000);w.space=0;run(1);assert(energy==0);
        w.leaving=0;run(6);assert(!w.hush&&energy>0);
    }
    /* The glissando: MODEL held and FREQ. It never moves the tuning by itself, takes
     * the same time for any step, and goes as the instrument would. */
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        fresh(m);run(60);const double from=semis();const unsigned way=bg_controls_gliss(m);
        (void)bg_controls_shift(&c,1);run(10);in[BG_IN_FREQ]=50000;run(60);assert(bg_controls_shift(&c,0));run(60);
        assert(c.space[4]>14000&&c.space[4]<27000);near(semis(),from,.01);
        for(int up=1;up>=0;--up){
            const double start=semis(),end=from+(up?(m>22?-5:12):0);
            in[BG_IN_VOCT]=voct(up?(m>22?-5:12):0);unsigned taken=0,whole=0,all=0;double last=start;
            for(;taken<4000&&fabs(semis()-end)>.02;++taken){run(1);const double s=semis();assert(end>start?s>last-.02:s<last+.02);last=s;++all;whole+=fabs(s-from-round(s-from))<.02;}
            if(!way)assert(taken<12);else assert(taken>300&&taken<1500);
            if(way==2)assert(whole*10>all*8);
            if(way==1)assert(whole*10<all*4);
        }
        if(m==23||m==27){ /* past the top of what it can: down to where that note sounds, and never a leap */
            in[BG_IN_VOCT]=voct(19);double last=semis();for(unsigned i=0;i<1300;++i){run(1);const double s=semis();assert(fabs(s-last)<.2);last=s;}
            assert(last<from+9);double o=(last-from-19)/12;assert(fabs(o-round(o))<.01);in[BG_IN_VOCT]=voct(0);run(1300);near(semis(),from,.02);
        }
        /* A bend is no step. */
        if(m<BG_WIND_MODELS){in[BG_IN_VOCT]=voct(.3);run(150);near(semis(),from+.3,.03);}
    }
    fresh(BG_CLARINET);run(60);
    /* No other input moves the pitch. */
    home();run(100);
    for(unsigned i=0;i<BG_INPUTS;++i)if(i!=BG_IN_FREQ&&i!=BG_IN_VOCT&&i!=BG_IN_MODEL_CV)for(unsigned e=0;e<2;++e){
        home();jacks=BG_JACK_LEVEL|BG_JACK_TIMBRE|BG_JACK_FM|BG_JACK_MORPH;in[i]=e?65535:0;run(40);near(semis(),0,.01);}
    /* Knobs, noon, attenuverters and CV reach the right macro. */
    home();run(60);for(unsigned k=0;k<BG_KNOBS;++k)assert(bg_wind_knob_value(&w,k)==0);
    const unsigned knob[3]={BG_IN_HARMONICS,BG_IN_TIMBRE,BG_IN_MORPH};
    for(unsigned k=0;k<3;++k){home();in[knob[k]]=65535;run(60);assert(bg_wind_knob_value(&w,k)>32000&&c.dial[k]>32000);in[knob[k]]=0;run(60);assert(bg_wind_knob_value(&w,k)<-32000);}
    home();in[BG_IN_FM_AMOUNT]=65535;run(60);assert(abs(bg_wind_knob_value(&w,BG_KNOB_BITE)-32767)<200); /* all the way at the end of the turn */
    jacks=BG_JACK_FM;run(60);assert(abs(bg_wind_knob_value(&w,BG_KNOB_BITE))<300);
    in[BG_IN_FM_CV]=20000;run(60);assert(bg_wind_knob_value(&w,BG_KNOB_BITE)>15000);
    home();jacks=BG_JACK_TIMBRE;in[BG_IN_TIMBRE_CV]=15000;run(60);assert(abs(bg_wind_knob_value(&w,1))<300);
    /* A wide middle is exactly nothing, whatever the cable brings. */
    for(int off=-4800;off<=4800;off+=1600){in[BG_IN_TIMBRE_AMOUNT]=(uint16_t)(32768+off);run(60);assert(w.panel.timbre_amount==0&&bg_wind_knob_value(&w,1)==0);}
    in[BG_IN_TIMBRE_AMOUNT]=65535;run(60);printf("full turn %d, macro %d\n",w.panel.timbre_amount,bg_wind_knob_value(&w,1));assert(abs(w.panel.timbre_amount-32767)<100&&bg_wind_knob_value(&w,1)>10000);
    in[BG_IN_TIMBRE_AMOUNT]=0;run(60);assert(bg_wind_knob_value(&w,1)<-10000);
    jacks&=~(unsigned)BG_JACK_TIMBRE;in[BG_IN_TIMBRE_AMOUNT]=65535;run(60);assert(w.panel.timbre_amount>32700); /* from inside: all, */
    {const uint8_t was=w.model;w.model=5;run(1);assert(abs(w.panel.timbre_amount-16383)<50);w.model=was;run(1);} /* but not where that is only noise */
    /* HARMONICS has no attenuverter of its own. A cable starts at half, goes a share of the way that is
     * left and never into the wall; with MODEL held the TIMBRE one sets how far, the MORPH one what
     * comes from inside, and neither changes what it does without MODEL. */
    home();in[BG_IN_HARMONICS_CV]=20000;run(60);const int half=bg_wind_knob_value(&w,0);assert(half>8000&&half<12000);
    in[BG_IN_HARMONICS_CV]=0;run(60);assert(abs(bg_wind_knob_value(&w,0)-16383)<300);          /* all there is: half the way */
    in[BG_IN_HARMONICS]=58000;run(60);const int up=bg_wind_knob_value(&w,0);assert(up>25000&&up<32700);
    in[BG_IN_HARMONICS_CV]=65535;run(60);assert(bg_wind_knob_value(&w,0)<up-20000);
    home();int was=0;for(int v=32768;v>18000;v-=100){in[BG_IN_HARMONICS_CV]=(uint16_t)v;run(20);const int now=bg_wind_knob_value(&w,0);assert(now>=was-40&&now-was<700);was=now;} /* no step anywhere */
    home();run(60);(void)bg_controls_shift(&c,1);run(20);in[BG_IN_TIMBRE_AMOUNT]=65535;run(80);assert(c.dial[5]>32000);
    assert(bg_controls_shift(&c,0));run(20);assert(w.panel.timbre_amount==0);
    in[BG_IN_HARMONICS_CV]=20000;run(60);assert(bg_wind_knob_value(&w,0)>half*18/10);
    (void)bg_controls_shift(&c,1);run(20);in[BG_IN_TIMBRE_AMOUNT]=0;run(80);(void)bg_controls_shift(&c,0);run(60);assert(bg_wind_knob_value(&w,0)<-half*18/10);
    in[BG_IN_HARMONICS_CV]=32768;(void)bg_controls_shift(&c,1);run(20);in[BG_IN_MORPH_AMOUNT]=65535;run(80);(void)bg_controls_shift(&c,0);
    assert(w.panel.harmonics_amount>32000&&w.panel.morph_amount==0);
    {int low=0,high=0;w.model=BG_FLUGELHORN;for(unsigned i=0;i<4000;++i){run(1);const int v=bg_wind_knob_value(&w,0);if(v<low)low=v;if(v>high)high=v;}assert(high-low>20000);}
    c.space[5]=BG_HARM_CV;c.space[6]=BG_HARM_IN;c.value[1][5]=BG_HARM_CV*512;c.value[1][6]=BG_HARM_IN*512;fresh(BG_CLARINET);
    /* LEVEL plays a wind like a breath; unplugged it is a steady middle. */
    home();run(200);const double middle=energy;
    jacks=BG_JACK_LEVEL;in[BG_IN_LEVEL_CV]=60000;run(200);run(100);assert(energy<middle/50);
    in[BG_IN_LEVEL_CV]=3000;run(300);if(energy<middle*.5)printf("level %.0f of %.0f\n",energy,middle);assert(energy>=middle*.5);
    /* TRIG: silent until it comes, a short pulse still sounds, then stops. */
    fresh(BG_TRUMPET);jacks=BG_JACK_TRIG;run(600);run(100);assert(energy<30);
    in[BG_IN_TRIG]=trig(1);run(2);in[BG_IN_TRIG]=trig(0);run(90);assert(energy>800);
    run(900);run(100);assert(energy<30);
    /* A string waits for its trigger: an early pitch step leaves the ringing
     * note alone, the trigger takes the new pitch, and bends are followed. */
    fresh(BG_GUITAR);jacks=BG_JACK_TRIG;run(50);
    in[BG_IN_TRIG]=trig(1);run(5);in[BG_IN_TRIG]=trig(0);run(100);assert(energy>500);near(semis(),0,.03);
    unsigned n=bg_wind_notes(&w);in[BG_IN_VOCT]=voct(7);run(20);near(semis(),0,.03);assert(bg_wind_notes(&w)<=n);
    in[BG_IN_TRIG]=trig(1);run(5);near(semis(),7,.03);
    in[BG_IN_TRIG]=trig(0);in[BG_IN_VOCT]=voct(7.4);run(60);near(semis(),7.4,.03);
    in[BG_IN_FREQ]=65535;run(200);near(semis(),19.4,.05);
    /* Pitch CV that lands after the trigger, within a millisecond, still counts. */
    home();jacks=BG_JACK_TRIG;run(200);in[BG_IN_TRIG]=trig(1);run(1);in[BG_IN_VOCT]=voct(12);run(5);near(semis(),12,.03);
    /* Fast melody: five notes overlap. */
    for(unsigned k=0;k<8;++k){in[BG_IN_TRIG]=trig(0);run(75);in[BG_IN_VOCT]=voct((int)k*2);in[BG_IN_TRIG]=trig(1);run(75);}
    assert(bg_wind_notes(&w)==5);
    /* Without a trigger cable a pitch step strikes, once. */
    fresh(BG_MANDOLIN);run(20);n=bg_wind_notes(&w);in[BG_IN_VOCT]=voct(5);run(20);assert(bg_wind_notes(&w)==n+1);near(semis(),5,.03);run(200);assert(bg_wind_notes(&w)<=n+1);
    /* MODEL CV: moves around the button's choice, steady under noise, and with
     * a trigger cable only on the trigger. */
    fresh(BG_CELLO);for(unsigned i=0;i<300;++i){in[BG_IN_MODEL_CV]=(uint16_t)(32768+rand()%800-400);run(1);assert(w.model==BG_CELLO);}
    in[BG_IN_MODEL_CV]=(uint16_t)(32768-7500);run(60);const unsigned moved=w.model;assert(moved==BG_CELLO+3);
    home();run(60);assert(w.model==BG_CELLO);
    jacks=BG_JACK_TRIG;in[BG_IN_MODEL_CV]=(uint16_t)(32768-7500);run(100);assert(w.model==BG_CELLO);
    in[BG_IN_TRIG]=trig(1);run(6);assert(w.model==moved);
    /* A sequencer: trigger and model voltage at the same moment, or the voltage a little later. It is
     * the new model that is struck, at this beat and not the next, and the old one is not struck first. */
    for(unsigned after=0;after<4;++after){
        fresh(BG_CELLO);jacks=BG_JACK_TRIG;run(300);
        for(unsigned beat=0;beat<6;++beat){
            const int up=!(beat&1u);const unsigned old=w.model;
            in[BG_IN_TRIG]=trig(1);if(after)run(after);
            assert(w.model==old);
            in[BG_IN_MODEL_CV]=(uint16_t)(32768+(up?-7500:0));unsigned took=0;
            while(w.model==old&&took<20){run(1);++took;}
            assert(took<=12&&w.model==(up?moved:BG_CELLO));
            run(60);{const double own=energy*268435456./w.trim;if(own<=200)printf("%u: %.0f\n",w.model,own);assert(own>200);}assert(!c.queued);in[BG_IN_TRIG]=trig(0);run(400);
        }
    }
    /* Anemone is a didgeridoo. Only with a cable in TRIG there is a silver box behind it: every trigger
     * opens the filter and lets it fall, an accent opens it further, and the drone goes on in between. */
    {
        double edge[3][2]={{0}};
        for(unsigned how=0;how<3;++how){           /* no cable, 5 V, an accent */
            fresh(BG_TUBA);jacks=how?BG_JACK_TRIG:0;in[BG_IN_VOCT]=voct(-11);in[BG_IN_TIMBRE_AMOUNT]=32768;run(1500);int was=0;
            assert(how?w.own_way.acid.on>32000:!w.own_way.acid.on);
            for(unsigned i=0;i<1500*6;++i){
                const unsigned at=i%375u;if(how)in[BG_IN_TRIG]=at<300?(how==2?height(.95):trig(1)):trig(0);
                (void)bg_controls_update(&c,&w,in,jacks);
                for(unsigned k=0;k<64;++k){const int v=bg_wind_tick(&w).out1,d=v-was;was=v;assert(abs(v)<=16383);if(at>=15&&at<75)edge[how][0]+=(double)d*d;else if(at>=225&&at<285)edge[how][1]+=(double)d*d;}
            }
        }
        printf("Acid: edge after a beat over later: %.2f without a cable, %.2f at 5 V, %.2f accent; accent over plain %.2f\n",edge[0][0]/edge[0][1],edge[1][0]/edge[1][1],edge[2][0]/edge[2][1],edge[2][0]/edge[1][0]);
        assert(edge[0][0]/edge[0][1]<1.3&&edge[0][0]/edge[0][1]>.77&&edge[1][0]>2*edge[1][1]&&edge[2][0]/edge[2][1]>1.3*edge[1][0]/edge[1][1]&&edge[2][0]>1.3*edge[1][0]);
        /* Any knob, any note, any stroke: it stays inside and falls silent. */
        fresh(BG_TUBA);jacks=BG_JACK_TRIG;
        for(unsigned i=0;i<400;++i){
            in[BG_IN_TIMBRE]=(uint16_t)(rand()&1?65535:0);in[BG_IN_MORPH]=(uint16_t)(rand()&1?65535:0);in[BG_IN_FM_AMOUNT]=(uint16_t)(rand()&1?65535:0);
            in[BG_IN_VOCT]=voct(rand()%90-30);in[BG_IN_TRIG]=i&1?trig(0):height(rand()%100/100.);run(1+(unsigned)rand()%40u);
        }
        in[BG_IN_TRIG]=trig(0);run(9000);int low=99,high=-99;for(unsigned i=0;i<9600;++i){const int v=bg_wind_tick(&w).out1;low=v<low?v:low;high=v>high?v:high;}
        assert(high-low<=2&&low>-8&&high<8); /* rounding may leave a few steps standing still */
        /* A second after the last trigger the drone is still there; out with the cable, and the box is gone. */
        fresh(BG_TUBA);jacks=BG_JACK_TRIG;in[BG_IN_TRIG]=trig(1);run(300);in[BG_IN_TRIG]=trig(0);run(1500);run(300);assert(energy>100);run(4500);run(300);assert(energy<20);
        jacks=0;run(400);run(100);assert(!w.own_way.acid.on&&energy>100);jacks=0;
    }
    /* Noise on MODEL and a clock on TRIG: whatever is there at the beat, without waiting for it to settle. */
    {
        unsigned other=0;fresh(BG_CELLO);jacks=BG_JACK_TRIG;double y=0;
        for(unsigned i=0;i<1500*20;++i){
            y+=(rand()/(double)RAND_MAX*2-1-y)*.6;in[BG_IN_MODEL_CV]=(uint16_t)lrint(32768+y*20000);
            const unsigned at=i%150u,old=c.wanted;in[BG_IN_TRIG]=trig(at<40);
            const unsigned m=bg_controls_update(&c,&w,in,jacks);if(m!=w.model){assert(bg_wind_select(&w,m));bg_controls_selected(&c,&w);}
            if(i<300)continue;
            other+=c.wanted!=old;
            if(at==6u)assert(!c.queued);           /* struck within 4 ms */
            if(at>6u)assert(c.wanted==old);        /* and between the beats it stays */
        }
        assert(other>100);
    }
    jacks=0;
    fresh(BG_TRUMPET);in[BG_IN_MODEL_CV]=(uint16_t)(32768+8500);run(60);assert(w.model==27);
    /* Every model over the whole pitch range: something always plays. */
    for(unsigned m=0;m<BG_ALL_MODELS;++m){fresh(m);for(int s=-30;s<=60;s+=15){in[BG_IN_VOCT]=voct(s);run(12);const double d=semis()-s;if(m<BG_MODEL_COUNT)assert(d>-13&&fabs(d-12*lrint(d/12))<.05);if(m<BG_MODEL_COUNT&&s>=-9&&s<=48)near(d,0,.05);}}
    /* TRIG is force: higher gates strike harder, a 5 V gate is an ordinary one. */
    for(unsigned m=0;m<BG_ALL_MODELS;m+=m==10?1:2){
        double before=0;const double v[4]={.2,.4,.62,1.};
        for(unsigned i=0;i<4;++i){
            fresh(m);jacks=BG_JACK_TRIG;run(1600);in[BG_IN_TRIG]=height(v[i]);run(12); /* what rang before has died */
            if(i==2)assert(w.pressure==BG_NATURAL&&w.effort>-1200&&w.effort<1200);
            if(i<2)assert(w.pressure<BG_NATURAL*3/4);
            if(i==3)assert(w.pressure>32000);
            run(150);if(!i)before=energy;if(i==2)assert(energy>before*1.6);
        }
    }
    /* A slow rise is a soft stroke, though it ends at the same height. */
    fresh(BG_GUITAR);jacks=BG_JACK_TRIG;run(50);n=bg_wind_notes(&w);
    for(int i=0;i<60;++i){in[BG_IN_TRIG]=height(i*.6/60);run(1);}
    assert(w.pluck_level<BG_NATURAL/2&&bg_wind_notes(&w)==n+1);
    /* A step up on top of a held gate strikes again; one gate strikes once. */
    fresh(BG_GUITAR);jacks=BG_JACK_TRIG;run(50);in[BG_IN_TRIG]=height(.4);run(60);n=bg_wind_notes(&w);
    in[BG_IN_TRIG]=height(.95);run(30);assert(bg_wind_notes(&w)==n+1&&w.pluck_level>30000);run(100);assert(bg_wind_notes(&w)<=n+1);
    /* The struck force stays after the pulse; a bow follows the held voltage. */
    fresh(BG_SITAR);jacks=BG_JACK_TRIG;run(50);in[BG_IN_TRIG]=height(.95);run(3);in[BG_IN_TRIG]=height(0);run(200);assert(w.pressure>30000);
    fresh(BG_CELLO);jacks=BG_JACK_TRIG;run(50);in[BG_IN_TRIG]=height(.95);run(200);assert(w.effort>28000);in[BG_IN_TRIG]=height(.3);run(100);assert(w.effort<-10000&&w.gate);
    /* An open input with noise and a little offset does not play. */
    fresh(BG_TOM);jacks=BG_JACK_TRIG;run(700);for(unsigned i=0;i<300;++i){in[BG_IN_TRIG]=height(.03+.0001*(rand()%200));run(1);assert(!c.gate);}
    /* LEVEL: from a touch to far past natural, without steps, both jacks multiply. */
    fresh(BG_VIOLA);jacks=BG_JACK_LEVEL;int last=-1;
    for(double v=0;v<1.;v+=.01){in[BG_IN_LEVEL_CV]=lean(v);run(30);assert(w.pressure>=last&&w.pressure-last<1200);last=w.pressure;}
    assert(last>32500);in[BG_IN_LEVEL_CV]=lean(.625);run(30);assert(w.effort>6000&&w.effort<16000);
    jacks|=BG_JACK_TRIG;in[BG_IN_TRIG]=height(1);run(100);assert(w.effort>30000);
    /* Buttons. */
    fresh(3);bg_controls_model(&c);run(3);assert(w.model==4);bg_controls_bank(&c);run(3);assert(w.model==14);
    n=bg_wind_notes(&w);bg_controls_strike(&c);run(3);assert(bg_wind_notes(&w)==n+1);
    /* Calibration: the module's own values are used, nonsense is refused. */
    uint8_t raw[BG_CAL_BYTES]={0};const float good[8][2]={{.02f,-1.01f},{25.1f,-59.2f},{.3f,-60.5f},{.01f,-.99f},{0,-1.61f},{0,-1.58f},{.41f,-.6f},{.48f,-.61f}};
    for(unsigned i=0;i<8;++i){put(raw+10*i,good[i][0]);put(raw+10*i+4,good[i][1]);}
    fresh(BG_CLARINET);assert(bg_controls_calibrate(&c,raw)&&c.calibrated);
    in[BG_IN_VOCT]=(uint16_t)lrint((((25.1-14)/59.2)+1)/2*65535);run(80);near(semis(),14,.02);
    const float bad[5]={NAN,INFINITY,1e30f,0.f,59.f};
    for(unsigned i=0;i<5;++i){uint8_t b[BG_CAL_BYTES];memcpy(b,raw,sizeof b);put(b+14,bad[i]);bg_controls_init(&c);const int32_t before=c.slope[1];assert(!bg_controls_calibrate(&c,b)&&!c.calibrated&&c.slope[1]==before);}
    memset(raw,255,sizeof raw);assert(!bg_controls_calibrate(&c,raw));memset(raw,0,sizeof raw);assert(!bg_controls_calibrate(&c,raw));
    printf("Controls: pitch table %.2f cent, V/OCT within %.1f cent over four octaves, triggers, CV, models and calibration passed.\n",worst,error*100);
}
