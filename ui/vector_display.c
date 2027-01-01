/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef __arm__ /* a third of the firmware otherwise */
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops")
#endif
#include "vector_display.h"
#include "canvas.h"
#include "../core/wind.h"
#define PX 16
#define CX (64*PX)
#define CY (32*PX)
#define TURN 65536
typedef struct {int32_t x,y;} pt;
/* Scene inputs: h, t, m, b are -100..100, e and hit 0..100. */
typedef struct {bg_ui *u;int32_t h,t,m,b,e,hit,n;uint32_t a,time;int32_t g,turn[4];unsigned kind,axis;int32_t c,s,near_,aside;} view; /* g: the organ in the feedback, +-100; turn: see deep(); kind: the model, or LUNG; axis, c, s: see turned() */
#define LUNG BG_ALL_MODELS
static void add(bg_ui *u,unsigned limit,pt p,pt q,unsigned gap){
    if(u->count>=limit)return;
    bg_ui_segment *s=&u->line[u->count++];
    s->x0=(int16_t)lim(p.x,-4000,6000);s->y0=(int16_t)lim(p.y,-4000,6000);
    s->x1=(int16_t)lim(q.x,-4000,6000);s->y1=(int16_t)lim(q.y,-4000,6000);s->gap=(uint8_t)gap;s->wide=0;
}
/* Who hardly moves, whatever is played; how fast is in core/critter.c. */
static int slow(unsigned kind){return bg_tempo[kind][0]<=BG_PLANT||kind==5u||kind==24u||kind==29u;}
/* What has roots, or is made of threads: a hand on the knob bends it at once, but what modulates the sound only
 * gently. Of all these just the flytrap is quick, when it is touched. */
static int rooted(unsigned kind){return slow(kind)?kind!=17u&&kind!=18u:kind==11u||kind==23u;}
/* The whole picture bends with the force of playing: small and still when barely
 * touched, thrown about by a travelling wave when it is too much. */
static pt bent(const bg_ui *u,pt p){
    const int32_t e=u->effort;
    if(e<0){p.x=CX+(p.x-CX)*(32768+e/3)/32768;p.y=CY+(p.y-CY)*(32768+e/3)/32768;}
    else if(e){
        const int32_t x=lim(p.x-CX,-2000,2000),y=lim(p.y-CY,-2000,2000),push=e/328,t=(int32_t)(slow(u->model)?u->time/16u:u->time);
        p.x+=x*push/500+push*S(y*48+t*90)/16384;
        p.y+=y*push/700+push*S(x*32-t*70)/24000;
    }
    return p;
}
/* Some live a whole life while you look: 65536 / 64 for one round, at so many a millisecond in
 * silence and six times as fast when played loud; a stroke helps. MORPH is where in it you are. */
static const uint8_t lifetime[BG_ALL_MODELS]={[10]=16,[12]=10,[15]=24,[16]=16,[17]=30,[18]=40,[23]=40,[24]=28,[25]=14,[26]=5};
static int32_t life(const bg_ui *u,int32_t noon){ /* 0..1023; noon: where it begins with MORPH in the middle */
    return (u->grown/64+noon+(u->shift?0:(u->knob[2]-u->sway[2])*200/32767))&1023; /* the hand, not a cable: nobody grows back and forth */
}
static int32_t during(int32_t t,int32_t from,int32_t to){return lim((t-from)*100/(to-from),0,100);}
/* What has roots stands still where it is fixed, and gives way more the further from
 * there: 1 on the floor, 2 hanging from the soil above, 3 on the stem at the left. */
#define FLOOR (59*PX)
static unsigned fixed(unsigned model){
    return model==0u||model==3u||model==5u||model==9u||model==10u||model==23u||model==24u||model==25u?1u:model==13u?2u:model==29u?3u:0u;
}
/* Animals have depth, and move in it the way their kind does. Every point of the picture
 * gets its distance from what the body is: a hinged wing, a tail that beats, a domed
 * shell, a mouth like a funnel. Then the whole looks round and is seen from nearby.
 * Louder is further and faster, a stroke startles, MORPH and FM lean it over. */
typedef struct {uint8_t pace,nod_pace;int16_t look,nod,lean;} posture; /* how fast, and how far round the upright and the level axis; 65536 a turn */
static posture stance(unsigned model){
    switch(model){
        case 1:return (posture){2,1,2600,1500,0};                /* earthworm */
        case 4:return (posture){1,1,900,2600,0};                 /* diatom: rocks on its slit */
        case 6:return (posture){2,2,3600,1500,0};                /* paramecium: in a corkscrew */
        case 8:return (posture){2,3,5200,4600,0};                /* lamprey: feels about for a hold */
        case 16:return (posture){1,1,2200,1800,3800};            /* moth */
        case 17:return (posture){1,2,1600,1600,0};               /* amoeba */
        case 20:return (posture){1,1,900,500,0};                 /* heart: hangs from its vessels */
        case 21:return (posture){1,1,3800,1500,0};               /* fish */
        case 22:return (posture){5,10,1700,1100,0};              /* tortoise: rocks with every step */
        case 27:return (posture){2,1,2900,1400,4600};            /* manta: banks */
        case 28:return (posture){8,16,1100,700,0};               /* beetle: quick steps */
        /* What stays where it is does not go anywhere, but sways, and shows that it is round. */
        case 3:return (posture){1,1,1500,1300,1500};             /* anemone */
        case 5:return (posture){1,1,2400,500,0};                 /* a bundle of vessels */
        case 9:return (posture){1,1,1500,300,0};                 /* frog: sits, and looks round */
        case 10:return (posture){1,1,3600,900,0};                /* fern */
        case 11:return (posture){1,1,3600,2600,0};               /* nerve cell */
        case 13:return (posture){1,1,3800,700,0};                /* roots */
        case 15:return (posture){1,1,1700,300,0};                /* pelican: turns in the swell */
        case 18:return (posture){1,1,2600,1700,0};               /* cell */
        case 19:return (posture){1,1,3400,2400,0};               /* threads through the soil */
        case 23:return (posture){1,1,3000,700,0};                /* flytrap */
        case 24:return (posture){1,1,4200,1600,0};               /* seed head */
        case 25:return (posture){1,1,1700,500,0};                /* liberty caps */
        case 26:return (posture){1,1,3600,1700,1500};            /* sunflower: looks for the sun */
        case 29:return (posture){1,1,2800,1500,0};               /* tendril */
        case LUNG:return (posture){1,1,2200,900,0};
        default:return (posture){0,0,0,0,0};
    }
}
static void look_round(view *v){
    const posture q=stance(v->kind);const int32_t a=(int32_t)v->a,far=slow(v->kind)?100:60+v->e;
    const int32_t look=q.look?rs(q.look*far/100,a*q.pace)+v->b*12:0,nod=q.look?q.lean+rs(q.nod*far/100,a*q.nod_pace+9000)+v->m*12+(slow(v->kind)?0:v->hit*14):0;
    v->turn[0]=q.look?C(look):0;v->turn[1]=S(look);v->turn[2]=C(nod);v->turn[3]=S(nod);
}
/* The snail walks away from you, slantwise, turns round far off and comes back. near_: how
 * large it is, Q10; the ground runs up to a horizon at SKY. Its pace is the same all the
 * way, so far away it seems to crawl. */
#define SKY 380
static pt afar(const view *v,pt p){return (pt){CX+(p.x-CX)*v->near_/1024+v->aside,SKY+(p.y-SKY)*v->near_/1024};}
static void where(view *v,int32_t far){ /* far: 0..32767 */
    v->near_=1180*4096/(4096+far*5/16);v->aside=(far*5/64-880)*v->near_/1024;
}
static void walk(view *v){
    const int32_t t=(int32_t)(v->a/12u+5500u)&65535,back=lim((t-31000)*8,0,28672);
    where(v,t<32768?t:65535-t);
    const int32_t to=2048+back+(v->b+v->m/2)*30;v->turn[0]=C(to);v->turn[1]=-S(to);v->turn[2]=16384;v->turn[3]=0;
}
static int32_t dome(int32_t x,int32_t y,int32_t r,int32_t high){const int32_t k=r*r-x*x-y*y;return k>0?-high*(k/64)/(r*r/64):0;}
static pt deep(const view *v,pt p){
    if(!v->turn[0])return p;
    const int32_t a=(int32_t)v->a;int32_t x=lim(p.x-CX,-2000,2000),z=0,c=v->turn[0],s=v->turn[1];const int32_t y=lim(p.y-CY,-2000,2000),out=x<0?-x:x;
    switch(v->kind){
        case 1:z=rs(260+v->e*3,x*20+a*2);break;                  /* over and under */
        case 4:z=dome(x/4,y,250,150);break;
        case 6:z=dome(x/4,y,260,220)+rs(330,a*2+16384);break;
        case 8:z=-2*dome(x*2/3,y,470,280);break;                 /* the throat is far away */
        case 16:{const int32_t q=1500+rs(900+v->e*90+v->hit*25,a*9);x=x<0?-rc(out,q):rc(out,q);z=-rs(out,q);break;}
        case 17:z=-rs(230+v->e*3,(x+y)*24+a*3);break;            /* an arm lifts, and comes down */
        case 20:{z=dome(x,0,520,420);const int32_t q=(v->hit*26+v->e*12+S(a*4)/12+v->b*24)*lim(y,-400,600)/300;c=C(q);s=S(q);break;} /* it wrings itself out */
        case 21:{const int32_t u=lim(x+750,0,1800);z=rs((50+u/4)*(80+v->e)/100,u*30-a*8);break;} /* the tail does the work */
        case 22:z=dome(x*3/5,y,440,330);break;
        case 27:z=rs((230+v->e*3)*(out*out/900)/900,a*4-out*22);break;
        case 28:z=dome(x/2,y,330,240);break;
        case 5:z=dome(x,0,1000,420);break;                       /* they stand in a ring, the middle ones in front */
        case 9:z=dome(x/2,y-60,440,200);break;
        case 10:z=mag(x)/3-lim(400-y,0,900)/4;break;             /* the old fronds hang back, the young lean over */
        case 11:z=rs(260,x*22+y*31);break;                       /* dendrites go every way */
        case 13:z=rs(lim(y+360,0,900)/3,x*40);break;
        case 14:z=dome((x+264)*9/10,y+82,440,300);break;   /* two turns and a half, up to the top */
        case 15:z=dome((x-100)*3/5,y-100,420,200);break;
        case 18:z=dome(x*3/5,y,480,330);break;
        case 19:z=rs(300,x*19+y*27);break;
        case 23:z=rs(240,x*16);break;
        case 24:z=dome(x,y+100,430,330);break;                   /* a globe of seeds */
        case 25:z=rs(260,x*24+8000);break;
        case 26:{const int32_t r=x*x/9*4+y*y;z=r<404*404?dome(x*2/3,y,404,150):(r-404*404)/900;break;} /* a domed disc, and petals that bend back */
        case 29:z=rs(170,x*20);break;
        case LUNG:z=dome(x*3/5,y,560,260);break;
    }
    const int32_t x1=(x*c+z*s)/16384,z1=(z*c-x*s)/16384,y1=(y*v->turn[2]-z1*v->turn[3])/16384,z2=(z1*v->turn[2]+y*v->turn[3])/16384;
    const int32_t f=2700*256/(2700+lim(z2,-1500,3000));
    return (pt){CX+x1*f/256,CY+y1*f/256};
}
/* Turned right round, by an angle, seen from nearby: what comes forward grows. This
 * goes before a body is filled, so its rows stay level and its light stays above. */
static pt turned(const view *v,pt p){
    const int32_t dx=lim(p.x-CX,-4000,4000),dy=lim(p.y-CY,-4000,4000);
    if(v->axis==3u)return (pt){CX+(dx*v->c-dy*v->s)/16384,CY+(dy*v->c+dx*v->s)/16384};
    const int32_t f=4200*1024/(4200+lim((v->axis==1u?dy:dx)*v->s/16384,-2000,4000));
    return (pt){CX+(v->axis==1u?dx:dx*v->c/16384)*f/1024,CY+(v->axis==1u?dy*v->c/16384:dy)*f/1024};
}
static pt pulled(const view *v,pt p){
    const bg_ui *const u=v->u;
    if(v->kind==7u)return p;                              /* they swim apart, but keep their size */
    if(v->near_)return afar(v,deep(v,p));
    const unsigned at=u->shift?0u:fixed(u->model);const pt q=bent(u,deep(v,p));
    if(!at)return v->axis?turned(v,q):q;
    const int32_t far=lim(at==1u?FLOOR-p.y:at==2u?p.y-160:p.x-340,0,600);
    return (pt){p.x+(q.x-p.x)*far/600*far/600,p.y+(q.y-p.y)*far/600*far/600};
}
/* Nothing here is made of glass: what comes later in the list lies in front. A filled
 * body hides what is behind it by itself. A thread does so with a dark edge: apart()
 * before the first line of each; only for what is loose, so that a flower or a root stays
 * the fine drawing it is. Two parallel lines have an inside: channel(). */
#define APART 254u
#define STRIP 255u
static void apart(const view *v){
    bg_ui *const u=v->u;if(u->count<BG_UI_SEGMENTS)u->line[u->count++]=(bg_ui_segment){0,0,0,0,APART,0};
}
static void channel(const view *v,pt a,pt a1,pt b,pt b1){ /* a to b on one side, a1 to b1 on the other */
    bg_ui *const u=v->u;if(u->count>=BG_UI_SEGMENTS)return;
    a=pulled(v,a);a1=pulled(v,a1);b=pulled(v,b);b1=pulled(v,b1);
    if(a1.x+b1.x<a.x+b.x){pt q=a;a=a1;a1=q;q=b;b=b1;b1=q;}
    add(u,BG_UI_SEGMENTS,a,b,STRIP);u->line[u->count-1u].wide=(uint8_t)lim((a1.x-a.x+b1.x-b.x)/(2*PX),0,255);
}
static void line(const view *v,pt p,pt q,unsigned gap){add(v->u,BG_UI_SEGMENTS,pulled(v,p),pulled(v,q),gap);}
/* ----------------------------------------------------------- drawing --- */
/* The plates of one naturalist: every model is a living thing under a lens.
 * Firm outlines, stippled shade, and bodies that hide what lies behind them. */
#define ERASE 3u
/* A screen of one bit prints grey as a newspaper does, in a raster: fifty shades out of
 * eight by eight dots. Bodies are lit from the left above, as if they were round, and
 * louder playing turns the light up. Each is made of something, and shines as that does:
 * see lit(). A row of it has the height in the body where its second y would be, from
 * -255 at the top to 255 at the foot. */
enum {GREY=4,ROUND=GREY,HOLLOW /* lit on the other side */,WET,GLASS /* you look through the middle, not along the edge */,GHOST,FUR,RINGED,CHITIN,SCALES,WOOD,SOIL,GROUND,LAST_GREY};
/* What the skin of each is. */
static const uint8_t skins[BG_ALL_MODELS+1u]={
    ROUND,RINGED,GLASS,WET,GLASS,ROUND,GLASS,WET,HOLLOW,WET,
    ROUND,WET,WOOD,ROUND,GHOST,ROUND,FUR,GLASS,GLASS,ROUND,
    WET,ROUND,SCALES,ROUND,ROUND,WET,FUR,WET,CHITIN,ROUND,WET};
static int printed(const bg_ui_segment *s){return s->gap>=GREY&&s->gap<LAST_GREY;}
static void curve(const view *v,const pt *p,int32_t n,int closed,unsigned gap){
    const pt first=pulled(v,p[0]);pt was=first;
    for(int32_t i=1;i<n;++i){const pt q=pulled(v,p[i]);add(v->u,BG_UI_SEGMENTS,was,q,gap);was=q;}
    if(closed)add(v->u,BG_UI_SEGMENTS,was,first,gap);
}
/* Whoever can move goes round: out on one side and in on the other, heads first
 * where there is a head. Pixels a second at rest, louder playing hurries them; then
 * the way, right and down or below zero left and up, both for corner to corner.
 * Who flies or swims free turns right round now and then, on the axis it moves
 * along: 1 across, 2 up and down. What lies flat, in a dish or on the ground, and is
 * seen from above never shows its underside: 3, it only turns in the plane. */
#define ACROSS 150     /* pixels to come round: the widest of them and some air */
#define DOWN 92
#define SLANT 64       /* down, for who goes across at the same time */
#define STRIDE 24000u  /* the owner wants them slow: about half a minute to come round */
#define REST 6000u     /* ms between turns, and how long one takes */
#define SPIN 2600u
typedef struct {uint8_t pace;int8_t across,down;uint8_t axis;} gait;
/* The way it points, how far it swings from there, and how fast; 65536 a turn. */
static int32_t heading(unsigned model,uint32_t time){
    return model==4u?4200+rs(1100,(int32_t)(time*2u&65535u)):          /* a diatom glides along its slit */
        model==17u?rs(4600,(int32_t)(time/2u&65535u)):                  /* an amoeba goes where it flows */
        model==8u?rs(1900,(int32_t)(time*4u&65535u)):rs(1500,(int32_t)(time*4u&65535u)); /* a mouth that bites and twists; walkers look for the way */
}
#define STAYS {0,0,0,0}
static const gait gaits[BG_ALL_MODELS]={
    STAYS,{8,-1,0,0},{8,0,-1,0},STAYS,{6,1,1,3},STAYS,{14,1,0,0},STAYS,{8,0,1,3},STAYS,
    STAYS,STAYS,STAYS,STAYS,STAYS,STAYS,{17,1,-1,2},{3,-1,1,3},STAYS,STAYS,
    STAYS,{17,-1,0,1},{5,1,0,3},STAYS,STAYS,STAYS,STAYS,{15,1,-1,2},{17,-1,0,0},STAYS};
static uint32_t round_of(const gait *g){return (g->across?ACROSS:DOWN)*STRIDE;}
/* Clears or fills the inside of an outline, row by row. */
static void inside(const view *v,const pt *q,int32_t n,unsigned gap){
    pt p[56];int32_t top=1700,low=-600;const int32_t first=gaits[v->u->model].down?-600:0,last=gaits[v->u->model].down?1700:1024;
    if(n>56)n=56;
    for(int32_t i=0;i<n;++i){p[i]=pulled(v,q[i]);if(p[i].y<top)top=p[i].y;if(p[i].y>low)low=p[i].y;}
    const int32_t all=low-top;if(gap>=GREY&&all<(v->kind==7u?3:7)*PX)gap=ERASE; /* too small for shades */
    for(int32_t y=lim(top,first,last)/PX*PX;y<=low&&y<last;y+=PX){
        int32_t x[6];int32_t k=0;
        for(int32_t i=0;i<n;++i){
            const pt a=p[i],b=p[(i+1)%n];
            if((a.y<=y)==(b.y<=y)||k>=6)continue;
            int32_t at=a.x+(b.x-a.x)*(y-a.y)/(b.y-a.y),j=k++;
            while(j&&x[j-1]>at){x[j]=x[j-1];--j;}
            x[j]=at;
        }
        for(int32_t i=0;i+1<k;i+=2)add(v->u,BG_UI_SEGMENTS,(pt){x[i],y},(pt){x[i+1],gap<GREY?y:lim((y-top)*510/all-255,-255,255)},gap);
    }
}
static void hide(const view *v,const pt *q,int32_t n){inside(v,q,n,ERASE);}
static void shade(const view *v,const pt *q,int32_t n){inside(v,q,n,skins[v->kind]);}
static void body(const view *v,const pt *p,int32_t n,unsigned gap){shade(v,p,n);curve(v,p,n,1,gap);}
static pt oval(pt c,int32_t rx,int32_t ry,int32_t a){return (pt){c.x+rc(rx,a),c.y+rs(ry,a)};}
static void round_(const view *v,pt c,int32_t rx,int32_t ry,int32_t n,int fill,unsigned gap){
    pt p[32];for(int32_t i=0;i<n;++i)p[i]=oval(c,rx,ry,i*TURN/n);
    if(fill==4){inside(v,p,n,gap);return;}
    if(fill==1)shade(v,p,n);else if(fill==2)hide(v,p,n);else if(fill==3)inside(v,p,n,HOLLOW);
    curve(v,p,n,1,gap);
}
static void grain(const view *v,pt p){line(v,p,p,0);}
static void bead(const view *v,pt p){line(v,(pt){p.x-PX,p.y},(pt){p.x+PX,p.y},0);line(v,(pt){p.x,p.y-PX},(pt){p.x,p.y+PX},0);}
/* A dark eye, w to either side and two pixels high. */
static void eye(const view *v,pt e,int32_t w){for(int32_t y=0;y<2*PX;y+=PX)add(v->u,BG_UI_SEGMENTS,pulled(v,(pt){e.x-w,e.y+y}),pulled(v,(pt){e.x+w,e.y+y}),ERASE);}
static pt mid(pt a,pt b,int32_t k){return (pt){a.x+(b.x-a.x)*k/100,a.y+(b.y-a.y)*k/100};}
/* A shape from a table, in half pixels round o: k percent of the way from t to t1, size in percent,
 * the other way round for sx below zero. Filled, and with a line round it; q keeps the points. */
#define OPEN 250u
typedef int8_t dots[][2];
static void form(const view *v,pt *q,const dots t,const dots t1,int32_t k,int32_t n,pt o,int32_t sx,int32_t sy,unsigned fill){
    for(int32_t i=0;i<n;++i)q[i]=(pt){o.x+(t[i][0]*100+(t1[i][0]-t[i][0])*k)*sx/1250,o.y+(t[i][1]*100+(t1[i][1]-t[i][1])*k)*sy/1250};
    if(fill==OPEN)return;
    inside(v,q,n,fill);if(fill!=ERASE)curve(v,q,n,1,0);
}
/* A soft skin: a ring whose radius wanders. */
static void skin(const view *v,pt c,int32_t rx,int32_t ry,int32_t wild,int32_t seed,int32_t n,pt *p){
    const int32_t a=(int32_t)v->a;
    for(int32_t i=0;i<n;++i){
        const int32_t t=i*TURN/n,k=1000+rs(wild,t*2+a*3+seed*7001)+rs(wild*2/3,t*3-a*4+seed*3001)+rs(wild/3,t*5+a*7);
        p[i]=(pt){c.x+rc(rx,t)*k/1000,c.y+rs(ry,t)*k/1000};
    }
}
/* A limb that bends more towards its end; returns the tip. */
static pt limb(const view *v,pt p,int32_t a,int32_t len,int32_t bend,int32_t wave,int32_t phase,int32_t n,unsigned gap){
    for(int32_t i=0;i<n;++i){
        const int32_t b=a+bend*i/n+rs(wave,phase-i*TURN/12)*(i+1)/n;
        const pt q={p.x+rc(len/n,b),p.y+rs(len/n,b)};line(v,p,q,gap);p=q;
    }
    return p;
}
/* A limb with a width, and an inside that hides what it passes. */
static void tube(const view *v,pt p,int32_t a,int32_t len,int32_t bend,int32_t wave,int32_t w,unsigned gap){
    for(int32_t i=0;i<3;++i){
        const int32_t b=a+bend*i/3+rs(wave,-i*TURN/12)*(i+1)/3;const pt q={p.x+rc(len/3,b),p.y+rs(len/3,b)};
        channel(v,(pt){p.x-w,p.y},(pt){p.x+w,p.y},(pt){q.x-w,q.y},(pt){q.x+w,q.y});
        line(v,(pt){p.x-w,p.y},(pt){q.x-w,q.y},gap);line(v,(pt){p.x+w,p.y},(pt){q.x+w,q.y},gap);p=q;
    }
}
/* The same with flesh on it: w wide where it starts, w1 at its round end. Returns the tip. */
static pt arm(const view *v,pt p,int32_t a,int32_t len,int32_t bend,int32_t wave,int32_t phase,int32_t w,int32_t w1){
    enum{N=4};pt e[2*N+3];
    for(int32_t i=0;i<=N;++i){
        const int32_t b=a+bend*i/N+rs(wave,phase-i*TURN/12)*(i+1)/N,u=w+(w1-w)*i/N;
        e[i]=(pt){p.x-rs(u,b),p.y+rc(u,b)};e[2*N+2-i]=(pt){p.x+rs(u,b),p.y-rc(u,b)};
        if(i<N)p=(pt){p.x+rc(len/N,b),p.y+rs(len/N,b)};else e[N+1]=(pt){p.x+rc(u,b),p.y+rs(u,b)};
    }
    shade(v,e,2*N+3);curve(v,e,2*N+3,0,0);return p;
}
/* A string nobody plays, seen: how far it is off its rest at this place, if it swings size at
 * its loudest. The low ones swing slower, and when it is still this is nothing. */
static int32_t swing(const view *v,int32_t string,int32_t size,int32_t place){
    return rs(size*v->u->ring[string]/100,(int32_t)((v->time*(260u+(uint32_t)string*50u))&65535u)-place);
}
/* ------------------------------------------------------- what breathes --- */
/* The floor they stand on: its far edge, then pebbles that grow as they come near.
 * It never moves. */
/* A stretch of earth from one side to the other. */
static void earth(const view *v,int32_t top,unsigned made){
    for(int32_t y=top;y<64*PX;y+=PX)add(v->u,BG_UI_SEGMENTS,(pt){0,y},(pt){127*PX,(y-top)*510/(64*PX-top)-255},made);
}
static void ground(const view *v,int32_t seed){
    earth(v,FLOOR-62,GROUND);
    for(int32_t i=0;i<16;++i)line(v,(pt){i*137,FLOOR-70+rs(14,seed+i*9000)},(pt){i*137+137,FLOOR-70+rs(14,seed+i*9000+9000)},i&1?1:0);
    for(int32_t i=0;i<16;++i){
        const int32_t k=(i*7+seed)%16,y=FLOOR-46+i*7,x=k*131+30+(seed+i*37)%60,w=8+i*2;
        if(i%3)grain(v,(pt){x,y});else line(v,(pt){x-w,y},(pt){x+w,y},0);
    }
}
/* One trumpet animalcule, size in percent; the one you look at shows what is inside it.
 * Returns the middle of its mouth, and how wide that is in *w. */
static pt trumpet(const view *v,pt foot,int32_t size,int32_t *w,int near_){
    enum{K=14};pt side[2][K],all[2*K],axis[K];
    const int32_t rise=(62-v->hit*27/100)*size/100,bell=((near_?390:300)+v->h*11/10+v->e+v->g)*size/100,lean=(rs(70+v->m/2,(int32_t)v->a*2+foot.x*9)+v->m)*size/100;
    for(int32_t i=0;i<K;++i){
        const int32_t wide=(22+v->hit/3)*size/100+bell*i*i*i/(K*K*K)+(near_&&i>2?rs(9+v->t/12,i*7000-(int32_t)v->a*9):0);
        axis[i]=(pt){foot.x+lean*i*i/(K*K),foot.y-i*rise};
        side[0][i]=all[i]=(pt){axis[i].x-wide,axis[i].y+i*3};side[1][i]=all[2*K-1-i]=(pt){axis[i].x+wide,axis[i].y-i*3};
    }
    body(v,all,2*K,0);
    for(int32_t k=0;k<(near_?8:4);++k){ /* stripes from foot to rim, and it turns about its length */
        const int32_t round=k*(near_?8192:16384)+(int32_t)v->a*2;if(C(round)<0)continue;
        pt q[K];for(int32_t i=0;i<K;++i)q[i]=mid(side[0][i],side[1][i],50+S(round+i*500)/330);
        curve(v,q+3,K-3,0,k&1?2:1);
    }
    const pt l=side[0][K-1],r=side[1][K-1],c=mid(l,r,50);*w=(r.x-l.x)/2;
    if(near_){
        for(int32_t i=5;i<10;++i)round_(v,(pt){axis[i].x-(i-3)*9,axis[i].y},20+i*2,rise/3,8,2,0);   /* its nucleus is a string of beads */
        const int32_t full=v->a*3u&65535u,r0=20+(full<56000?full/1000:(65535-full)/170);             /* this bladder fills slowly, and empties at once */
        round_(v,(pt){axis[11].x-*w*4/10,axis[11].y+20},r0,r0,12,2,0);
        for(int32_t i=0;i<2;++i){const pt f={axis[9+i].x+*w*(1+i)/9+30,axis[9+i].y+rs(16,(int32_t)v->a+i*20000)};round_(v,f,26,24,8,2,0);grain(v,f);} /* what it ate */
    }
    enum{N=32};const int32_t n=near_?N:14,ry=(near_?104:56)*size/100+v->b/5+rs(20+v->e/5,(int32_t)v->a*2+12000);
    pt lip[N];for(int32_t i=0;i<n;++i)lip[i]=oval(c,*w,ry,i*TURN/n);
    if(near_)inside(v,lip,n,HOLLOW);else shade(v,lip,n);
    curve(v,lip,n,1,0);
    if(near_){ /* the rim winds down into the mouth, which lies to one side */
        pt q[12];for(int32_t i=0;i<12;++i)q[i]=oval((pt){c.x+i**w/40,c.y+i},*w*(86-i*6)/100,ry*(80-i*5)/100,i*5000+20000);
        curve(v,q,12,0,1);round_(v,(pt){c.x+*w*3/10,c.y+12},*w*2/10,ry*4/10,12,2,0);
    }
    for(int32_t i=0;i<n;++i){ /* the crown of cilia beats in a wave */
        const int32_t a=i*TURN/n,beat=S(a*3-(int32_t)v->a*14)*(26+v->t/5)/16384;
        line(v,lip[i],(pt){lip[i].x+(rc(56+v->b/4,a)+beat)*size/100,lip[i].y+(rs(34,a)-44-v->hit/2-v->e/3-beat/3)*size/100},0);
    }
    return c;
}
/* Trumpet: a drop of pond water, close by. The trumpet animalcule has taken hold, as it does to
 * eat, and its crown draws in whatever floats by: down in the middle, out along the rim, and round. */
static void stentor(const view *v){
    const int32_t a=(int32_t)v->a;int32_t w;
    (void)trumpet(v,(pt){1790,1090},46,&w,0);                                       /* another, further off */
    { /* a slipper animalcule passes, screwing itself along */
        const int32_t x=(int32_t)(v->a*2u/3u&65535u)*2700/65536-320,y=500+rs(50,a*3);pt p[14];
        for(int32_t i=0;i<14;++i){const int32_t t=i*TURN/14;p[i]=(pt){x+rc(150,t),y+rs(C(t)>0?40:56,t)-rc(26,a*3)*C(t)/16384};}
        body(v,p,14,0);round_(v,(pt){x-50,y+rs(20,a*6)},18,18,8,2,0);
        for(int32_t i=0;i<14;i+=2)line(v,p[i],(pt){p[i].x-26+rs(14,i*9000-a*16),p[i].y+(p[i].y<y?-26:26)},1);
    }
    { /* Closterium, a green sickle, hangs about */
        const int32_t x=230,y=230+rs(30,a),r=-2600+rs(2400,a);pt p[16];
        for(int32_t i=0;i<16;++i){const int32_t k=i<8?i*2-7:23-i*2,h=(49-k*k)*(i<8?46:12)/49;p[i]=(pt){x+k*27,y+k*k*2-h+k*27*S(r)/16384};}
        body(v,p,16,0);for(int32_t i=-1;i<2;++i)grain(v,(pt){x+i*54,y-26+i*i*9+i*54*S(r)/16384});
    }
    /* What floats near the crown goes round in two whirls. The one in front hides it. */
    const int32_t top=1120-(62-v->hit*27/100)*13,rim=390+v->h*11/10+v->e+v->g,mx=1000;
    for(int32_t i=0;i<22;++i){
        const int32_t s=i&1?1:-1,R=90+(i*53)%230,t=s*(i*15013-a*(7-R/80)),cx=mx+s*(rim+R*9/10+20),cy=top-30+(i%5)*26;
        const pt p={cx+rc(R,t),cy+rs(R*3/4,t)},q={cx+rc(R,t+s*(700+v->e*12)),cy+rs(R*3/4,t+s*(700+v->e*12))};
        if(i%6==5){round_(v,p,26,24,8,1,0);line(v,p,(pt){p.x+(q.x-p.x)*2,p.y+(q.y-p.y)*2},0);}          /* green, with a whip */
        else line(v,p,q,0);                                                                            /* bacteria */
    }
    (void)trumpet(v,(pt){mx,1120},100,&w,1);
}
static void worm(const view *v){ /* Trombone: a worm that reaches and gathers */
    enum{K=26};pt up[K],dn[K];int32_t x=150;
    for(int32_t i=0;i<K;++i){
        const int32_t sq=S(i*(4200+v->m*12)-(int32_t)v->a*6),near=i-12-v->g/9,lump=v->g&&near>-4&&near<4?(16-near*near)*5:0,w=(86+v->h/3+lump+(sq*(34+v->e/3))/16384)*(i<3?i*2+3:i>K-4?(K-i)*2+2:9)/9;
        const int32_t y=CY+rs(150+v->t,i*2300+(int32_t)v->a*2);
        up[i]=(pt){x,y-w};dn[i]=(pt){x,y+w};
        x+=70-sq*(26+v->b/8)/16384;
    }
    pt all[2*K];for(int32_t i=0;i<K;++i){all[i]=up[i];all[2*K-1-i]=dn[i];}
    shade(v,all,2*K);
    curve(v,up,K,0,0);curve(v,dn,K,0,0);line(v,up[0],dn[0],0);line(v,up[K-1],dn[K-1],0);
    for(int32_t i=1;i<K-1;++i){ /* rings, and bristles under them */
        const pt c={up[i].x+22,(up[i].y+dn[i].y)/2};
        line(v,up[i],c,i>6&&i<10?0:1);line(v,c,dn[i],i>6&&i<10?0:2);
        const int32_t s=30+v->hit/3+v->b/6;line(v,dn[i],(pt){dn[i].x-14,dn[i].y+s},0);
    }
}
static void medusa(const view *v){ /* Flugelhorn: a jellyfish */
    const int32_t pulse=S((int32_t)v->a*4),w=360+v->h+pulse*(50+v->e)/16384+v->g,tall=250-pulse*(50+v->e/2)/16384+v->m/2-v->g/2;
    const pt c={CX+rs(120,(int32_t)v->a),420+rs(50,(int32_t)v->a*4+9000)};
    /* A bell in the round: it tips over and back, so you look under it and on top of it,
     * and turns as it goes. deep: the hem seen as a ring; lean: to one side. */
    const int32_t deep_=rs(w,2300+rs(2400+v->e*18,(int32_t)v->a*2)+v->m*12),lean=rs(90+v->e,(int32_t)v->a)+v->b/2,round=(int32_t)v->a/2;
    #define ON(az,el) (pt){c.x+rs(rs(w,az),el)+rc(lean,el),c.y-rc(tall,el)+rs(rc(deep_,az),el)}
    for(int32_t i=0;i<22;++i){ /* tentacles all round the hem, the far ones first; what the bell pushes away follows later */
        const int32_t az=i%11*TURN/11+round;const pt r=ON(az,15000);if((C(az)<0)!=(i<11))continue;
        apart(v);
        limb(v,r,16384-S(az)/6+lean*20,((i&1?420:560)+v->m*2+v->hit)*(100+C(az)/900)/100,S(az)*v->t/500,4200+v->b*30,(int32_t)v->a*4-9000+i%11*3000,7,C(az)<0?1:0);
    }
    pt p[25];
    for(int32_t i=0;i<=12;++i){const int32_t el=(i-6)*16384/6;p[i]=(pt){c.x+rs(w,el)+rc(lean,el),c.y-rc(tall,el)};}
    const int32_t near_=deep_<0?-deep_:deep_;
    for(int32_t i=0;i<12;++i){const int32_t az=(i*2+1)*32768/24;p[13+i]=(pt){c.x+rc(w,az),c.y+rs(near_,az)+(i&1?0:26)+v->b/8};} /* scalloped hem */
    body(v,p,25,0);
    for(int32_t k=0;k<7;++k){const int32_t az=k*TURN/7+round;if(C(az)<0)continue;pt q[6];for(int32_t i=0;i<6;++i)q[i]=ON(az,2500+i*2700);curve(v,q,6,0,k&1?2:1);}
    for(int32_t k=0;k<4;++k){const int32_t az=k*16384+round;if(C(az)<2000)continue;const pt q=ON(az,8200);round_(v,q,12+C(az)*(40+v->t/6)/16384,30,10,0,0);} /* four of them, and you see two */
    #undef ON
}
static void anemone(const view *v){ /* Didgeridoo: an anemone, one foot where it stands */
    const int32_t w=300+v->h,top=640-v->e/2-v->m/2,shut=lim(v->hit*2,0,150),ry=w*3/11;
    /* Arms in rings round the mouth: the far ones first, then its body, then the near ones. */
    for(int32_t ring=0;ring<2;++ring){
        if(ring){
            pt p[14];for(int32_t i=0;i<7;++i){ /* it breathes at the top; the foot holds on */
                const int32_t s=((w-30+(i<5?rs(26-i*4,i*9000+(int32_t)v->a*4):0))*(36-i*i)+400*i*i)/36-rs(60,i*5461),y=i<6?top+(FLOOR+8-top)*i/5:FLOOR+34;p[i]=(pt){CX-s,y};p[13-i]=(pt){CX+s,y};
            }
            shade(v,p,14);curve(v,p,7,0,0);curve(v,p+7,7,0,0);
            pt hem[13];for(int32_t i=0;i<13;++i)hem[i]=(pt){CX+(i-6)*72,FLOOR+(i&1?52:38)-mag(i-6)*2}; /* the foot it holds on with */
            curve(v,hem,13,0,0);
            for(int32_t k=1;k<6;++k){pt q[5];for(int32_t i=0;i<5;++i)q[i]=mid(p[i+2],p[11-i],k*100/6);curve(v,q,5,0,k&1?2:1);}
            round_(v,(pt){CX,top},w,ry,20,3,0);round_(v,(pt){CX,top-6},70+v->e/2+v->hit/2,20+v->e/6,10,2,0);
        }
        for(int32_t i=0;i<7;++i){ /* from the sides to the middle, so that the nearest comes last */
            const int32_t j=i&1?6-i/2:i/2,k=ring?j:6-j,a=(ring?0:TURN/2)+(k*2+1)*TURN/28,out=C(a)/160,far=mag(out);
            const pt r={CX+rc(w-24,a),top+rs(ry-10,a)};const int32_t wave=1800+v->e*20,at=(int32_t)v->a*4+i*7000+ring*3000,jig=rs(1200,(int32_t)v->a*3+i*4000+ring*9000);
            apart(v);
            if(ring)arm(v,r,a+jig,150+far*2+v->m/2-shut,(out<0?1:-1)*far*(110+v->b/2),wave,at,40,22); /* hangs over the edge, its end turned up */
            else arm(v,r,49152+out*(90+v->t/3)+jig,470-far+(i&1)*50+v->m-shut*2,out*(40+v->b),wave,at,34,17);
        }
    }
}
static void diatom(const view *v){ /* Recorder: a diatom with its slit */
    const int32_t len=860,w=210+v->h*3/4+v->e/2,tilt=rs(900+v->m*20,(int32_t)v->a);pt p[36];
    for(int32_t i=0;i<36;++i){
        const int32_t a=i*TURN/36,x=rc(len,a),y=rs(w,a)*(100+C(a*2)*(v->b+20)/40000)/100;
        p[i]=(pt){CX+(x*C(tilt)-y*S(tilt))/16384,CY+(y*C(tilt)+x*S(tilt))/16384};
    }
    body(v,p,36,0);
    pt q[36];for(int32_t i=0;i<36;++i)q[i]=mid(p[i],(pt){CX,CY},10);
    curve(v,q,36,1,2);
    const int32_t n=17+(v->u->knob[1]-v->u->sway[1])/8192*2; /* ribs, evenly spaced, that leave room for the slit: every kind has its own number */
    for(int32_t i=1;i<n;++i){
        const int32_t k=i*18*256/n,j=k>>8,f=(k&255)*100/256;const pt u=mid(q[j],q[j+1],f),d=mid(q[(36-j)%36],q[(35-j)%36],f);
        const int32_t open=22+v->t/8+v->hit/8+(S(i*6000-(int32_t)v->a*8)*(v->e/8+4))/16384;
        line(v,u,mid(u,d,50-open*(i==n/2||i==n/2+1?16:8)/10),i&1?1:0);line(v,d,mid(d,u,50-open*(i==n/2||i==n/2+1?16:8)/10),i&1?1:0);
    }
    line(v,mid(q[0],q[18],8),mid(q[0],q[18],42),0);line(v,mid(q[18],q[0],8),mid(q[18],q[0],42),0);
    round_(v,(pt){CX,CY},30+v->e/3+lim(v->g,0,100)*2/3,24+lim(v->g,0,100)/3,10,0,0); /* the light goes in here */
}
static void xylem(const view *v){ /* Panflute: sap rising through a stem */
    for(int32_t n=0;n<9;++n){ /* the ones at the sides first, they stand further away */
        const int32_t i=n&1?8-n/2:n/2;
        const int32_t w=84+((i*37)%5)*7+v->h/5,x=CX+(i-4)*206,top=120+i*44-v->m*(i-4)/3;
        channel(v,(pt){x-w,1030},(pt){x+w,1030},(pt){x-w,top},(pt){x+w,top});
        line(v,(pt){x-w,1030},(pt){x-w,top},0);line(v,(pt){x+w,1030},(pt){x+w,top},0);
        round_(v,(pt){x,top},w,26+v->t/9,14,1,0);
        const int32_t kind=i%3,step=kind?74:120+v->b/3; /* rings, a spiral, pits */
        for(int32_t y=top+70;y<1000;y+=step){
            if(kind==0)line(v,(pt){x-w,y},(pt){x+w,y+30},1);
            else if(kind==1){line(v,(pt){x-w,y},(pt){x,y+22},0);line(v,(pt){x,y+22},(pt){x+w,y},0);}
            else{grain(v,(pt){x-w/2,y});grain(v,(pt){x+w/2,y+36});}
        }
        const int32_t rise=(int32_t)((v->a*(3u+(uint32_t)i%3u)+(uint32_t)i*20000u)&65535u);
        const pt b={x+rs(w/3,rise*3),1020-rise*(1000-top)/65536};round_(v,b,24+v->e/5+v->hit/4,24+v->e/5+v->hit/4,8,1,0);
        for(int32_t k=1;k<3&&v->g>k*6;++k){ /* the echo climbs after it */
            const int32_t y=b.y+k*92,r=10+v->g/(k*5);if(y<1020)round_(v,(pt){x+rs(w/3,rise*3-k*9000),y},r,r,7,1,0);
        }
    }
}
/* The slipper animalcule. It screws itself forward: the groove to its mouth, the rows of
 * cilia and all that is inside go round with it. Bumped into, it backs up. */
static void paramecium(const view *v){ /* Clarinet */
    const int32_t L=690+v->m*3/2,W=190+v->h/2+v->e/3,roll=(int32_t)v->a*4,beat=(int32_t)v->a*14,back=v->hit*2;
    /* Where on the skin: k along it, -100 behind to 100 in front, and az round it. */
    #define WIDE(k) (W*S(16384-(k)*(k)/100*(k>0?150:158))/16384*(104-(k)/5)/100)
    #define MID(k) (CY+rs(46+v->e/2,(k)*170-(int32_t)v->a*3)+rs(70,(int32_t)v->a*2))
    #define SKIN(k,az) (pt){CX-back+L*(k)/100,MID(k)+rs(WIDE(k),az)}
    pt p[40],in[40];
    for(int32_t i=0;i<40;++i){
        const int32_t a=i*TURN/40,k=C(a)*100/16384,w=WIDE(k)*(a<32768?1:-1);
        p[i]=(pt){CX-back+L*k/100,MID(k)+w};
    }
    for(int32_t i=0;i<40;++i){ /* a coat of cilia, and waves that run along it */
        for(int32_t q=0;q<2;++q){
            const pt r=q?mid(p[i],p[(i+1)%40],50):p[i];const int32_t a=(i*2+q)*TURN/80,len=62+v->t/3+v->g/4,lean=S(beat+(i*2+q)*5200)/3+(a<32768?5200:-5200);
            line(v,r,(pt){r.x+rc(len,a+lean),r.y+rs(len,a+lean)},0);
        }
    }
    body(v,p,40,0);
    for(int32_t r=0;r<8;++r){ /* the rows they stand in */
        const int32_t az=roll+r*8192;if(C(az)<1000)continue;
        pt q[9];for(int32_t i=0;i<9;++i){const int32_t k=-88+i*22;q[i]=SKIN(k,az+k*30);}
        curve(v,q,9,0,2);
    }
    for(int32_t i=0;i<7;++i){ /* what it has eaten goes round and round */
        const int32_t a=(int32_t)v->a*2+i*9362;const pt q={CX-back+rc(L*52/100,a),MID(C(a)*52/16384)+rs(W*45/100,a+roll/3)};
        round_(v,q,20+i%3*7,18+i%3*6,7,2,0);
    }
    round_(v,(pt){CX-back+L/9,MID(11)+rs(W/4,roll+30000)},96,52,12,1,0); /* the nucleus */
    for(int32_t s=-1;s<2;s+=2){ /* two bladders, in turn, drain into stars */
        const int32_t az=roll+24000;if(C(az)<2000)continue;
        const pt c=SKIN(s*56,az);const int32_t full=60+S((int32_t)v->a*5+s*16384)*34/16384+v->b/6;
        for(int32_t i=0;i<7;++i)line(v,(pt){c.x+rc(14,i*9362),c.y+rs(14,i*9362)},(pt){c.x+rc(full,i*9362),c.y+rs(full*C(az)/16384,i*9362)},0);
    }
    if(C(roll)>-6000){ /* the groove, from the front to the mouth halfway */
        for(int32_t i=0;i<10;++i){const int32_t k=86-i*10,wide=lim(1500+i*(9-i)*(140+v->t*2/3+v->g)+v->b*8,500,6500);in[i]=SKIN(k,roll-5000+i*900-wide);in[19-i]=SKIN(k,roll-5000+i*900+wide);}
        hide(v,in,20);curve(v,in,20,1,0);
        for(int32_t i=2;i<9;++i)line(v,in[i],mid(in[i],in[19-i],45+S(beat+i*9000)/800),0);
    }
    #undef SKIN
    #undef MID
    #undef WIDE
}
/* A pond from above, and a life in it that runs both ways: spawn, tadpole, hind legs, fore
 * legs, no tail, frog. How far they get is up to the playing, see bg_ui_begin(); when it
 * falls silent they go all the way back into the egg. Quiet they lie in a heap, loud they
 * are all over the pond. Each goes round a place of its own. */
#define GROWN 5   /* the ones you see well */
#define FROGS 2   /* and of those, who makes it all the way */
#define EGGS 14   /* two more clutches, that stay small */
static pt pond(const view *v,int32_t k,int32_t phase){
    const int32_t apart=lim(34+v->u->flock*76/16384+v->hit/4+v->h/8,26,118),room=46+apart/2,drift=(int32_t)(v->time*2u&65535u);
    const int32_t n=k<GROWN?k+1:(k-GROWN)*4/3+1,far=k<FROGS?400:(k<GROWN?70:130)+n*21,turn=k<FROGS?3500+k*32768:n*25033+(k>=GROWN?9000:0); /* like the seeds of a sunflower */
    return bent(v->u,(pt){CX+rs(90,drift)+rc(far*5/4*apart/100,turn)+rs((120+v->t/3)*room/100,phase),
                          CY+rs(40,drift*2)+rs(far*3/5*apart/100,turn)+rc((84+v->t/4)*room/100,phase*(1+k%2)+k*9100)});
}
/* One of them, age from 0 in the egg to 1024, a frog. */
static void tadpole(const view *v,int32_t k,pt egg,int32_t age){
    const int near_=k<GROWN;const int32_t beat=(near_?1500:1000)+k*137%710,born=lim(age*3/2,0,256);
    const int32_t hind=lim(age-430,0,200)/2,fore=lim(age-640,0,150)*2/3,tail_=100-lim(age-720,0,250)*2/5; /* percent */
    const uint32_t now=v->time+(uint32_t)k*911u;const int32_t part=(int32_t)(now%(unsigned)beat)*256/beat;
    /* A few strokes, then it drifts and rests: the same way in every beat. */
    const int32_t push=part<144?part*part*(432-2*part)/20736:144,kick=part<120?100:part<180?(180-part)*5/3:0;
    const int32_t phase=(int32_t)(((now/(unsigned)beat)*6144u+(unsigned)(part*6+push*32))&65535u)+k*9241;
    pt at=pond(v,k,phase);const pt to=pond(v,k,phase+900);
    int32_t dx=to.x-at.x,dy=to.y-at.y;const int32_t ax=mag(dx),ay=mag(dy),norm=ax>ay?ax+ay*3/8:ay+ax*3/8;
    if(norm){dx=dx*256/norm;dy=dy*256/norm;}else dx=256;
    if(born<256)at=mid(egg,at,born*born/256*(768-2*born)/1311);
    const int32_t L=near_?(34+lim(age,0,450)/9+k*5%4*7)*(100+fore*45/100)/100:30,w=L*(80-fore/5)/100,len=L*230*tail_/100*(100+v->m/3)/10000;
    const int32_t swish=(kick*(26+v->b/5)/100+9+v->e/10+v->g/10+v->hit/8)*L/70,n=near_?6:4;
    #define AT(f,g) (pt){at.x+(dx*(f)-dy*(g))/256,at.y+(dy*(f)+dx*(g))/256}
    apart(v);
    if(tail_>4){ /* it waves from the root to the tip; round the muscle is a clear fin */
        pt fin[12],spine[6];
        for(int32_t i=0;i<n;++i){
            const int32_t f=-L*8/10-len*i/(n-1),g=rs(swish*i*2/(n-1),(int32_t)(v->time*45u&65535u)-i*43000/(n-1)+k*9000)*tail_/100,wide=L*(i?38-i*36/(n-1):20)*tail_/10000;
            spine[i]=AT(f,g);fin[i]=AT(f,g-wide);fin[2*n-1-i]=AT(f,g+wide);
        }
        if(near_){inside(v,fin,2*n,GLASS);curve(v,fin,2*n,0,0);}else curve(v,spine,n,0,k&1?1:0);
    }
    if(!near_){ /* small, and no more than a dot with a tail */
        for(int32_t y=-1;y<2;++y){const int32_t x=y&&k%3?0:PX;line(v,(pt){at.x-x,at.y+y*PX},(pt){at.x+x,at.y+y*PX},0);}
        return;
    }
    for(int32_t q=-1;q<2;q+=2){ /* legs: first the hind ones, that kick, folded at rest; then the fore ones */
        if(hind){
            #define LEG(F,G,F1,G1) AT(-L*(70+((F)+((F1)-(F))*kick/100)*hind/100)/100,q*w*(50+((G)+((G1)-(G))*kick/100)*hind/100)/100)
            const pt hip=AT(-L*7/10,q*w/2),knee=LEG(-75,105,45,62),heel=LEG(30,75,115,38),foot=LEG(20,165,185,85);
            /* a thick thigh, a thin shin, and a long foot with toes */
            const int32_t ex=knee.x-hip.x,ey=knee.y-hip.y,far=mag(ex)+mag(ey)+1,fat=4+hind*10/100+fore*12/100,nx=-ey*fat/far,ny=ex*fat/far;
            const pt thigh[4]={{hip.x+nx,hip.y+ny},{knee.x+nx,knee.y+ny},{knee.x-nx,knee.y-ny},{hip.x-nx,hip.y-ny}};
            inside(v,thigh,4,fore>50?ROUND:0);curve(v,thigh,4,1,0);line(v,knee,heel,0);line(v,heel,foot,0);
            if(hind>60){const pt toe=LEG(5,150,215,45);line(v,heel,toe,0);}
            #undef LEG
        }
        if(fore){const pt elbow=AT(L*(20-fore/4)/100,q*w*(80+fore*6/10)/100);line(v,AT(L*3/10,q*w*7/10),elbow,0);line(v,elbow,AT(L*(20+fore*5/10)/100,q*w*(80+fore*8/10)/100),0);}
    }
    pt p[12],h[10];
    for(int32_t i=0;i<12;++i){const int32_t a=i*TURN/12;p[i]=AT(rc(C(a)<0?L*115/100:L*(100+fore*35/100)/100,a),rs(w,a)*(C(a)>12000?90-fore*30/100:100)/100);} /* blunt in front; a frog gets a snout */
    hide(v,(const pt[6]){AT(L*9/10,w),AT(L*125/100,w/3),AT(L*125/100,-w/3),AT(L*9/10,-w),AT(0,-w*125/100),AT(0,w*125/100)},6);
    inside(v,p,12,ROUND);curve(v,p,12,1,0);
    /* a pale head, and behind it a belly you can almost look into; a frog has a skin */
    if(fore<80){
        for(int32_t i=0;i<10;++i)h[i]=AT(L*(40+fore*30/100)/100+rc(L*(56-fore*30/100)/100,i*6553),rs(w*(88-fore*50/100)/100,i*6553));
        inside(v,h,10,0);
    }else curve(v,(const pt[3]){AT(L*12/10,0),AT(0,w/12),AT(-L*11/10,0)},3,0,0);
    for(int32_t q=-1;q<2;q+=2){ /* two small eyes on top; those of a frog stand out at the sides */
        const pt e=AT(L*(46+fore*14/100)/100,q*w*(50+fore*30/100)/100);
        if(fore>50){hide(v,(const pt[4]){{e.x-38,e.y-22},{e.x+38,e.y-22},{e.x+38,e.y+22},{e.x-38,e.y+22}},4);round_(v,e,28,26,8,4,0);add(v->u,BG_UI_SEGMENTS,(pt){e.x-4,e.y},(pt){e.x+4,e.y},ERASE);}
        else eye(v,(pt){e.x,e.y-8},8);
    }
    #undef AT
}
static void tadpoles(const view *v){ /* Transverse flute */
    for(int32_t k=GROWN+EGGS;k-->0;){ /* k counts down: the grown ones swim on top */
        /* balls of clear jelly that stick together, each with somebody in it */
        const int32_t j=k-GROWN,left=j<7,q=j<0?k:j%7,a=(q-1)*TURN/(j<0?GROWN-1:6)+2000*left,far=j<0?92:104;
        const pt egg={(j<0?CX:left?330:1700)+(q?rc(far,a):0),(j<0?CY:left?770:250)+(q?rs(far,a):0)};
        const int32_t age=((int32_t)v->u->grown-(j<0?3000+k*700:2600+j*5%EGGS*900))/23;
        if(age>0){tadpole(v,k,egg,lim(age,0,j<FROGS-GROWN?1024:630));continue;}
        const int32_t t=(int32_t)(v->time*(9u+(unsigned)k%4u)&65535u)+k*9000,turn=rs(5000,t)+k*11000;
        const pt c={egg.x+rs(7,t),egg.y};
        apart(v);round_(v,egg,54,52,9,0,0);
        line(v,(pt){c.x-10,c.y},(pt){c.x+8,c.y},0);line(v,(pt){c.x-10,c.y+PX},(pt){c.x+8,c.y+PX},0);
        line(v,c,(pt){c.x+rc(32,turn),c.y+rs(32,turn)},0);       /* curled up, and now and then it turns over */
    }
}
static void lamprey(const view *v){ /* Brass Reed: the round mouth of a lamprey */
    const int32_t R=470+v->h/2+v->e/2,in=lim(90+v->e+v->hit+v->m/3+v->g,50,R-170); /* the filter in its throat opens it */
    round_(v,(pt){CX,CY},R*3/2,R,32,3,0);round_(v,(pt){CX,CY},R*3/2-70,R-56,32,4,GHOST); /* down it gets dark */
    for(int32_t r=0;r<4;++r){
        const int32_t n=22-r*4,q=in+(R-60-in)*(4-r)/4;
        for(int32_t i=0;i<n;++i){ /* rows of teeth that turn against each other */
            const int32_t a=i*TURN/n+(r&1?-1:1)*(int32_t)v->a/2+v->t*r*30,w=TURN/n*(34+v->b/8)/100,len=(R-in)/5+v->t/4+20;
            const pt a0={CX+rc(q*3/2,a-w),CY+rs(q,a-w)},a1={CX+rc(q*3/2,a+w),CY+rs(q,a+w)},tip={CX+rc((q-len)*3/2,a+v->b*12),CY+rs(q-len,a+v->b*12)};
            line(v,a0,tip,0);line(v,tip,a1,0);
        }
    }
    round_(v,(pt){CX,CY},in,in*2/3,16,2,0);
}
/* One frog on its haunches, seen from the side, looking left, or right when way is -1; size
 * in percent. It calls with its mouth shut: the air goes past the vocal folds, out of the
 * flanks into the bag under the chin and back again, so one grows while the other shrinks. */
static void frog(const view *v,pt seat,int32_t size,int32_t way,int32_t full){
    #define AT(X,Y) (pt){seat.x+way*((X)-1040)*size/100,seat.y+((Y)-930)*size/100}
    const int near_=size>60;const int32_t up=v->t/3,thin=full/4,hum=v->e/5+v->b/12;
    {   const pt leg[12]={AT(1330,650),AT(1450,690),AT(1590,790),AT(1640,880),AT(1590,930),AT(1380,930),AT(1170,930),AT(1110,905),AT(1190,880),AT(1330,870),AT(1300,800),AT(1290,720)};body(v,leg,12,0);} /* shin and foot, under it */
    const pt back[18]={AT(478,392-up),AT(510,340-up),AT(590,290-up),AT(655,262-up),AT(690,205-up),AT(750,180-up),AT(815,200-up),AT(870,262-up),AT(980,292-up*3/4),AT(1130,345-up/2+thin/2),AT(1290,420+thin/2),AT(1420,560),AT(1500,740),AT(1420,870),AT(1180,870-thin),AT(930,800-thin/2),AT(740,610-up/2),AT(560,470-up)};
    body(v,back,18,0);
    if(near_){
        hide(v,(const pt[8]){AT(480,402-up),AT(610,396-up),AT(760,372-up),AT(858,392-up),AT(856,424-up),AT(764,402-up),AT(612,426-up),AT(486,430-up)},8); /* a wide mouth, shut */
        round_(v,AT(560,345-up),18,14,7,4,ERASE);round_(v,AT(925,372-up),46,50,12,2,0);                        /* a nostril, and the eardrum behind the eye */
        for(int32_t i=0;i<9;++i)round_(v,AT(1010+i*50,400+i*26+(i%3)*58-up/3),30+i%2*14,22+i%2*9,8,4,ERASE); /* spots */
        curve(v,(const pt[4]){AT(900,312-up),AT(1060,372-up/2),AT(1220,440),AT(1370,580)},4,0,0);  /* the fold along its back */
    }
    round_(v,AT(752,240-up),46*size/100,40*size/100,10,2,0);                                 /* the eye: a bar across, as frogs have */
    line(v,AT(726,242-up),AT(780,242-up),0);if(near_)line(v,AT(726,258-up),AT(780,258-up),0);
    {   const pt thigh[11]={AT(1480,820),AT(1380,850),AT(1230,800),AT(1100,715),AT(1050,655),AT(1080,610),AT(1170,605),AT(1300,640),AT(1430,690),AT(1510,750),AT(1520,800)};body(v,thigh,11,0);}
    {   /* the bag: thin skin, drawn tight, that shivers with the voice */
        pt q[20];const int32_t rx=(74+full*3/2+v->h/5)*size/100,ry=(58+full*13/10+v->h/6)*size/100;const pt c=AT(690-full/2,520-up*3/4+full*3/4);
        for(int32_t i=0;i<20;++i){const int32_t a=i*TURN/20,k=100+(near_?rs(hum/2+2,a*3+(int32_t)v->a*22):0);q[i]=(pt){c.x+rc(rx,a)*k/100*way,c.y+rs(ry,a)*k/100};}
        inside(v,q,20,GLASS);curve(v,q,20,1,0);
        if(near_)for(int32_t i=0;i<3;++i){pt r[6];for(int32_t k=0;k<6;++k){const int32_t a=(k+2)*4300-17000+rs(hum*60,(int32_t)v->a*22+i*9000);r[k]=(pt){c.x-rc(rx*(45+i*20)/100,a),c.y+rs(ry*(70+i*9)/100,a)};}curve(v,r,6,0,1);}
    }
    {   const pt arm_[12]={AT(890,660-up/2),AT(990,680-up/2),AT(1010,770),AT(960,850),AT(975,905),AT(930,930),AT(800,934),AT(760,920),AT(850,900),AT(890,880),AT(880,800),AT(860,730)};body(v,arm_,12,0);}
    if(near_)for(int32_t i=0;i<3;++i){line(v,AT(850-i*6,908+i*10),AT(740+i*24,912+i*14),0);line(v,AT(1180,900+i*10),AT(1080+i*22,908+i*13),0);} /* fingers, and toes */
    #undef AT
}
static void chorus(const view *v){ /* Breath Prism: frogs sing with vocal folds too, and never alone */
    const int32_t a=(int32_t)v->a,full=lim(v->e+v->hit*2/3+rs(12+v->e/5,a*3)+14,0,170),other=lim(v->e*2/3+v->m+rs(40,a*3+30000)+50,0,170);
    round_(v,(pt){1800,806},250,26,18,2,0);frog(v,(pt){1810,800},34+v->m/16,-1,other);
    for(int32_t i=0;i<2;++i){ /* the voice goes round in the water */
        const int32_t k=(int32_t)((v->a*2u+(uint32_t)i*32768u)&65535u);round_(v,(pt){CX-60,965},800+k/90,40+k/900,26,0,k>40000?2:1);
    }
    round_(v,(pt){CX-60,965},790,40,26,2,0);                                                  /* each on the leaf of a water lily */
    frog(v,(pt){960,944},100,1,full);
}
/* ---------------------------------------------------------- what is strung --- */
#define POT (50*PX) /* where the earth in it is */
/* One frond out of the crown, t of its life along: it comes up rolled in the middle, uncurls from
 * the foot up, leans out to its side as it gets older, and withers at the outside. Two of them, half a
 * life apart, hang on each of the five strings nobody plays: when that one rings along, so does the frond. */
static void frond(const view *v,int32_t t,int32_t side,int32_t i){
    enum{N=18};pt p[N+1],hull[2*N+2];int32_t d[N+1],l[N+1];
    const int32_t open=during(t,210,470),wilt=during(t,830,970),size=(during(t,0,260)*94/100+6)*(100-during(t,960,1023))/100;
    const int32_t own=i%5,ring=v->u->ring[own];
    int32_t a=49152+side*(lim(t-130,-40,800)*13/2+rs(260+v->hit*6,(int32_t)v->a*4+i*9000));
    p[0]=(pt){CX+side*(6+t/8),POT+mag(i%4*14-20)};
    for(int32_t k=0;k<N;++k){
        const int32_t out=lim((open*13/10+12-k*100/N)*4,0,100),rolled=100-out;
        const int32_t step=(out*(51+v->h/12)+rolled*lim(72-k*3,20,62))/100*size/100;
        a+=side*(wilt*(k/2+1)+k*(21+t/13)+rs(k*12,(int32_t)v->a*3+i*7000)+(k>2?rolled*(5000+k*230+v->e*6-v->m*6)/100:0));
        a+=swing(v,own,k*17,k*1300);
        p[k+1]=(pt){p[k].x+rc(step,a),p[k].y+rs(step,a)};d[k+1]=a;
        const int32_t shape=k<3?0:k<7?52+(k-3)*12:100-(k-7)*9;
        l[k+1]=shape*(190+v->t/2)/100*(out*94/100+6)/100*size/100*(100-wilt/3)/100;
    }
    /* What lies behind it does not show through. Then the leaves, longest a third of the way up. */
    int32_t n=0;for(int32_t k=4;k<=N;++k)hull[n++]=(pt){p[k].x+rs(l[k],d[k]),p[k].y-rc(l[k],d[k])};
    for(int32_t k=N;k>=4;--k)hull[n++]=(pt){p[k].x-rs(l[k],d[k]),p[k].y+rc(l[k],d[k])};
    if(open>20)inside(v,hull,n,ring>30?ROUND:i%3?ERASE:GHOST); /* and it catches the light */
    if(open<30&&size>12){ /* the roll itself, clear of the leaves behind it */
        pt c={0,0};int32_t far=0;for(int32_t k=6;k<=N;++k){c.x+=p[k].x;c.y+=p[k].y;}c.x/=N-5;c.y/=N-5;
        for(int32_t k=6;k<=N;++k)far=lim(mag(p[k].x-c.x)+mag(p[k].y-c.y),far,110);
        round_(v,c,far+4,far+4,10,4,ERASE);
    }
    curve(v,p,N+1,0,0);
    for(int32_t k=4;k<N;k+=2)if(l[k]>20)for(int32_t s=-1;s<2;s+=2){
        const int32_t b=d[k]+s*(12600-k*130-wilt*40),w=l[k]*(100+v->b/8)/100;
        line(v,p[k],(pt){p[k].x+rc(w,b),p[k].y+rs(w,b)},0);
    }
}
static void fern(const view *v){ /* Guitar: one plant, a crown of fronds from one root; the young in the middle, the old outside */
    enum{M=10};const int32_t t=life(v->u,480);int32_t last=1024;
    /* In a pot, seen from a little above: a round rim with earth in it, and the rest is below the picture. */
    pt wall[4]={{CX-330,POT+90},{CX+330,POT+90},{CX+300,66*PX},{CX-300,66*PX}},rim[22];
    body(v,wall,4,0);
    for(int32_t i=0;i<11;++i){rim[i]=oval((pt){CX,POT+6},400,92,i*TURN/20);rim[21-i]=(pt){rim[i].x,rim[i].y+64};}
    body(v,rim,22,0);round_(v,(pt){CX,POT+6},400,92,20,2,0);round_(v,(pt){CX,POT+12},350,70,20,4,SOIL);
    for(int32_t i=0;i<M;++i){ /* the oldest first */
        int32_t who=0,age=-1;
        for(int32_t k=0;k<M;++k){const int32_t o=(t+k*1024/M)&1023;if(o<last&&o>age){age=o;who=k;}}
        last=age;frond(v,age,who&1?1:-1,who);
    }
}
static void neuron(const view *v){ /* Violin: a nerve cell, after Cajal */
    const pt c={760+v->h,470};pt p[20];
    /* the axon: beads of myelin, and a spike that runs along it */
    pt q={c.x+110,c.y+50};const int32_t spike=(int32_t)((v->a*24u)&65535u); /* what thinks is quick; its branches hardly move */
    for(int32_t i=0;i<9;++i){
        const int32_t y=560+rs(80+v->m/2,i*4200+(int32_t)v->a*2),d=spike*9/65536-i;const pt e={c.x+240+i*140,y},m=mid(q,e,50);
        round_(v,m,64,d==0?66+v->hit/3:40+v->b/9,12,1,0);if(d==0)bead(v,m);q=e;
    }
    skin(v,c,160,130+v->e/3,120,3,20,p);curve(v,p,20,1,0);arm(v,(pt){c.x+90,c.y+30},2200,170,0,0,0,56,16);
    for(int32_t i=0;i<7;++i){
        const int32_t a=14000+i*6200+rs(500,(int32_t)v->a*2+i*9000);const pt k={c.x+rc(112,a),c.y+rs(92,a)};
        const int32_t own=i%4,in=v->u->ring[own];       /* each string speaks to its own dendrites */
        const pt j=arm(v,k,a+swing(v,own,200,0),270+v->h/3,v->t*40,900,(int32_t)v->a*2+i*7000,40,13);
        for(int32_t s=-1;s<2;s+=2){const pt e=limb(v,j,a+s*(3200+v->t*14),250+v->m,s*2600,1200,(int32_t)v->a*3+i*5000,4,0);limb(v,e,a+s*6400,110+v->b/2,s*1500,900,(int32_t)v->a*3,2,0);
            if(s>0)limb(v,e,a+s*900,120,-s*1500,900,(int32_t)v->a*3,2,1);
            if(in>12)for(int32_t n=0;n<2;++n){ /* and what they say runs from the tips to the cell, where it adds up */
                const int32_t way=(int32_t)((v->time*(50u+(uint32_t)own*9u)+(uint32_t)(n*32768+i*9000+s*5000))&65535u)*200/65536;
                round_(v,way<100?mid(e,j,way):mid(j,k,way-100),16+in/4,16+in/4,6,4,0);
            }}
    }
    for(int32_t i=0;i<20;++i)p[i]=mid(p[i],c,9);
    shade(v,p,20);round_(v,c,58,50,12,3,0);bead(v,c); /* no seam: its arms are the cell */
}
static void rings_of_age(const view *v){ /* Cello: a cut through a tree, that grows a ring a year: wide if it was played a lot */
    const bg_ui *const u=v->u;const pt c={CX-120+v->h*2,CY+40};const int32_t grow=u->grown/64;
    int32_t at=568+v->m*9/10;
    for(int32_t j=-1;j<14;++j){ /* from the bark inwards; id stays with the ring */
        if(j>=0)at-=(40+(j?u->year[lim(j-1,0,8)]:u->calm/65)/4)*(j?1024:grow)/1024*(100+v->m/7)/100;
        if(at<26)break;
        const int32_t id=j<0?4:u->lap-j+900,own=id&3,rung=j<1?0:u->ring[own],R=at+S(id*2500-(int32_t)v->a*6)*(8+v->e/6)/16384;pt p[30];
        for(int32_t i=0;i<30;++i){
            const int32_t a=i*TURN/30,d=a-6000,bark=j<0?i*7%3*18+10:0;
            const int32_t knot=lim((C(d)-13500)*(80+v->t)/3000,0,999),k=R+knot*at/560+rs(6+at*(12+v->b/9)/250,a*3+id*900)+bark+(rung?rs(swing(v,own,lim(at/13,3,18),0),a*5):0);
            p[i]=(pt){c.x+rc(k*3/2,a),c.y+rs(k,a)};
        }
        if(j<0)shade(v,p,30);
        if(j!=0||grow>300)curve(v,p,30,1,rung>12||j<0||id%3==1?0:id%3?1:2);
        if(rung>25){for(int32_t i=0;i<30;++i)p[i]=mid(p[i],c,lim(1400/at,1,20));curve(v,p,30,1,rung>50?0:1);} /* the wood of some years sounds along, as in a soundboard */
    }
    for(int32_t i=0;i<3;++i){const int32_t a=i*21000+9000+v->t*20;const pt o={c.x+rc(700+v->hit,a+500),c.y+rs(470+v->hit,a+500)};line(v,(pt){c.x+rc(100,a),c.y+rs(66,a)},o,0);line(v,(pt){c.x+rc(700,a-500),c.y+rs(470,a-500)},o,0);}
}
static void branch(const view *v,pt p,int32_t a,int32_t len,int32_t depth,int32_t open,int32_t seed,int32_t sway,int32_t own){
    a+=swing(v,own,depth>3?0:depth==3?1300:600,depth*9000);         /* each string has a part of the roots, that turns to it and back */
    const pt q=limb(v,p,a,len,rs(3000,seed*7919),sway,(int32_t)v->a*2+seed*5000,3,depth>1?0:1);
    if(!depth)return;
    branch(v,q,a-open-rs(1200,seed*4001),len*(70+seed%3*5)/100,depth-1,open,seed*3+1,sway,depth>3?(own*2)&3:own);
    branch(v,q,a+open+rs(1200,seed*6007),len*(74-seed%3*5)/100,depth-1,open,seed*3+2,sway,depth>3?(own*2+1)&3:own);
    if((depth==2||depth==3)&&v->u->ring[own]>12)for(int32_t i=1;i<4;++i){ /* and root hairs stand on it */
        const pt m=mid(p,q,i*27);const int32_t w=16+v->u->ring[own]*(depth==3?34:20)/100;line(v,(pt){m.x-rs(w,a),m.y+rc(w,a)},(pt){m.x+rs(w,a),m.y-rc(w,a)},0);
    }
}
static void roots(const view *v){ /* Contrabass: roots that look for depth */
    earth(v,10*PX,SOIL);
    for(int32_t x=0;x<16;++x){const int32_t y=150+rs(16,x*9000);line(v,(pt){x*137,y},(pt){x*137+137,150+rs(16,(x+1)*9000)},0);line(v,(pt){x*137+40,y},(pt){x*137+20+rs(20+v->b/4,x*7000+(int32_t)v->a*3),y-60-(x*29)%50-v->b/5},0);}
    for(int32_t i=0;i<3;++i)branch(v,(pt){CX+(i-1)*(300+v->h),150},16384-(i-1)*(2600+v->h*12),270+v->m+v->e/2,4,3900+v->t*18,i+1,500+v->e*20+v->hit*20,i);
    for(int32_t i=0;i<9;++i)grain(v,(pt){100+(i*463)%1900,300+(i*271)%680});
}
static void cochlea(const view *v){ /* Sitar: the snail whose shell is in the ear */
    /* HARMONICS is its age: more turns. TIMBRE gives the shell none to five bands, as a grove snail has. With MORPH
     * it comes out of its shell or goes in, FM lifts its head. */
    enum{N=84,OX=760};
    static const int16_t back[13][2]={{110,944},{320,916},{560,880},{800,850},{1060,806},{1240,764},{1400,742},{1520,748},{1612,784},{1656,838},{1646,892},{1590,930},{1500,946}};
    const int32_t a0=(int32_t)v->a,shy=lim(v->hit*2/3,0,60),out=lim((v->m>0?v->m*3/10:v->m*8/10)-shy/3,-80,30),up=v->b*6/5+rs(16,a0);
    pt p[22];
    for(int32_t i=0;i<22;++i){ /* the sole lies flat; what it pulls in gets thicker, what it stretches thinner */
        const int32_t x0=i<13?back[i][0]:1500-(i-12)*139,y0=i<13?back[i][1]:946,far=lim(x0-1200,0,460);
        p[i]=(pt){1000+(x0-1000)*(100+(x0>1000?out:out/2))/100+(i>6&&i<12?rs(12,a0*2)*far/460:0),lim(y0-(i<12?up*far/460+(946-y0)*-out/300:0),0,946)};
    }
    const pt top=p[7],snout=p[9];
    {   view w=*v;pt from={0,0};const int32_t t=(int32_t)(v->a/12u+5500u)&65535,end=t<32768?t:32768; /* the trail shines */
        for(int32_t i=0;i<=8;++i){where(&w,end*i/8);const pt q=afar(&w,(pt){CX,940});if(i)add(v->u,BG_UI_SEGMENTS,from,q,1);from=q;}
    }
    const int32_t reach=lim(100+out*5/4-shy,0,140);                        /* touched, it draws them in from the tip */
    if(reach>12)for(int32_t k=0;k<2;++k){                                  /* long feelers, that see, and short ones, that taste */
        const pt t=limb(v,(pt){top.x-20+k*64,top.y+10+k*10},53600+k*3000-v->b*18,(330-k*30)*reach/100,1100+v->b*14,500,a0+k*16000,5,0);
        bead(v,t);
        limb(v,(pt){snout.x-8-k*26,snout.y+k*22},5200+k*3600,84*reach/100,-1800,500,a0*2+k*9000,3,0);
    }
    inside(v,p,22,WET);curve(v,p,22,1,0);
    for(int32_t i=0;i<9;++i){const pt q=mid(p[3+i*5/9],p[21-i*7/9],76);line(v,q,(pt){q.x+44,q.y+2},1);}        /* the edge of its foot */
    for(int32_t i=0;i<20;++i){const pt q=mid(p[4+i%5],p[15-i%4],14+i*37%56);line(v,q,(pt){q.x+18,q.y+12},1);} /* a skin of warts, in rows */
    /* The shell. Every turn is wider than the one before by the same factor. The last one
     * comes over the top and down in front, and opens on the back: it winds to the right. */
    const int32_t turns=196000+v->h*450,once=(int32_t)((int64_t)TURN*N/turns),a1=6200,R=455+v->h/3,OY=912-R;
    pt wall[N+1];int32_t r=R*256;
    for(int32_t i=0;i<=N;++i){const int32_t a=a1-(int32_t)((int64_t)turns*i/N);const int32_t in_=R-r/256;wall[i]=(pt){OX-in_/5+rc(r/256*11/10,a),OY-in_/7+rs(r/256,a)};r-=r/44;}
    const pt in=wall[once],lip=wall[0];
    {   const pt c=mid(in,lip,56);round_(v,(pt){c.x+34,c.y+40},150,74,16,1,0);} /* the mantle: a soft collar that fills the opening */
    for(int32_t i=0;i+8<N;i+=once){ /* every turn lies on top of the one before */
        pt all[40];int32_t k=0;for(;k<40&&k<=once&&i+k<=N;++k)all[k]=wall[i+k];
        inside(v,all,k,i?ROUND:FUR);
    }
    for(int32_t i=3;i+once+2<=N;i+=3){ /* lines of growth, each once the edge of the opening */
        const pt m=mid(mid(wall[i],wall[i+once],50),mid(wall[i+2],wall[i+2+once],50),70);
        line(v,mid(wall[i],m,8),mid(wall[i],m,90),2);
    }
    const int32_t bands=(v->t+110)/50;
    for(int32_t k=0;k<bands;++k){pt was={0,0};for(int32_t i=0;i+once<=N;i+=2){
        const int32_t own=mag(i-43+k*9),at=(k*2+1)*50/bands+(own<5?swing(v,k,34*(5-own)/5,i*9000):0);
        const pt q=pulled(v,mid(wall[i],wall[i+once],at));
        if(i){add(v->u,BG_UI_SEGMENTS,was,q,ERASE);if(i<once)add(v->u,BG_UI_SEGMENTS,(pt){was.x,was.y+PX},(pt){q.x,q.y+PX},ERASE);}
        was=q;
    }}
    curve(v,wall,N+1,0,0);
    /* Every note has its own place along the spiral, as in the ear: the low ones near the top. There it
     * opens up, and the hairs that hear it stand in a row. */
    for(int32_t k=0;k<5;++k){
        const int32_t on=v->u->ring[k],c=43-k*9;if(on<13)continue;
        pt patch[14];int32_t n=0;for(int32_t i=-3;i<4;++i)patch[n++]=mid(wall[c+i],wall[c+i+once],50-on*(16-i*i)/40);
        for(int32_t i=3;i>-4;--i)patch[n++]=mid(wall[c+i],wall[c+i+once],50+on*(16-i*i)/40);
        hide(v,patch,n);
        for(int32_t i=-5;i<6;++i){
            const pt o=mid(wall[c+(i-5)/2+2],wall[c+(i+6)/2-3+1],i&1?50:0),u=mid(wall[c+(i-5)/2+2+once],wall[c+(i+6)/2-2+once],i&1?50:0);
            const int32_t tall=on*(36-i*i)/90,lean=swing(v,k,16,i*5000);line(v,mid(o,u,50-tall),mid(o,u,50+tall+lean),0);
        }
    }
    pt edge[7];                                      /* the lip, thick and turned out */
    for(int32_t i=0;i<7;++i){const pt q=mid(in,lip,i*100/6);const int32_t out=rs(46+v->m/8,i*32768/6);edge[i]=(pt){q.x+out/3,q.y+out};}
    curve(v,edge,7,0,0);for(int32_t i=0;i<7;++i)edge[i].y+=14;curve(v,edge+1,5,0,0);
}
static void pelican(const view *v){ /* Mandolin: a pelican on the water, in more feathers than one */
    /* It comes towards you, past you on the left. The bag under its bill fills with the sound, a
     * stroke makes it clap, and loud playing spreads its wings. */
    static const dots trunk={{-28,-6},{-37,-24},{-28,-41},{-8,-49},{18,-49},{44,-46},{70,-45},{86,-43},{76,-30},{58,-14},{34,-2},{2,4},{-18,2}},
        neck={{-31,-22},{-33,-44},{-24,-56},{-16,-66},{-20,-74},{-27,-78},{-14,-90},{-4,-81},{-1,-66},{-6,-54},{-11,-42},{0,-22}},
        skull={{-37,-84},{-34,-93},{-24,-98},{-13,-95},{-8,-87},{-12,-78},{-24,-74},{-34,-77}},
        beak={{-35,-91},{-62,-67},{-86,-45},{-90,-37},{-85,-28},{-76,-30},{-69,-36},{-46,-58},{-26,-78}},
        wing={{-8,-32},{4,-44},{24,-47},{48,-45},{72,-41},{90,-34},{68,-23},{42,-13},{18,-10},{0,-18}},wide={{-8,-32},{6,-52},{26,-72},{50,-88},{78,-98},{98,-96},{88,-74},{66,-48},{38,-24},{4,-16}},
        far_={{-20,-34},{-16,-46},{0,-52},{16,-53},{40,-48},{20,-42},{0,-38},{-10,-32}},away={{-24,-32},{-34,-50},{-50,-68},{-70,-86},{-88,-99},{-82,-76},{-62,-50},{-34,-30}};
    const bg_ui *const u=v->u;
    /* Now and then it dips its bill, comes up with a fish in the bag, and swallows that. */
    const int32_t life_=life(v->u,0),dip=during(life_,560,640)*(100-during(life_,700,790))/100,got=during(life_,690,710)*(100-during(life_,900,990))/100,gulp=during(life_,890,990);
    const int32_t a=(int32_t)v->a,bob=rs(14+v->e/5,a*2),nod=rs(12+v->e/8,a*2+14000)-v->h/8,full=lim(70+v->e*2+v->hit/2+v->h/2+rs(12+v->e/6,a*6)+got,24,290),
        gape=lim(22+v->t*2/3+v->hit/2+dip*2/3,0,90),spread=lim(v->e*5/4+v->hit-14+v->m/4+rs(v->e/8,a*5),0,104),ruff=v->b/3+v->hit/5;
    const pt o={CX,826+bob},h={CX+nod/2-dip/2,826+bob+nod+dip*3};pt q[13];
    form(v,q,far_,away,spread,8,o,100,100,HOLLOW);
    for(int32_t i=1;i<4;++i)line(v,mid(q[i+1],q[7-i],45),q[7-i],i&1);
    form(v,q,trunk,trunk,0,13,o,100,100,ROUND);
    for(int32_t i=0;i<3;++i)line(v,mid(q[6],q[8],20+i*28),mid(q[7],q[8],i*26),1);                     /* a short tail */
    form(v,q,neck,neck,0,12,h,100,100,OPEN);
    for(int32_t i=0;i<12;++i){ /* its foot stays on the body, and what it swallows goes down in it */
        const int32_t y=-neck[i][1],stay=lim(150-y*5/2,0,100),lump=gulp?lim(13-mag(y-76+gulp/2),0,13)*5:0;
        q[i].x+=dip*stay/200+(i<6?-lump:lump);q[i].y-=dip*3*stay/100;
    }
   inside(v,q,12,ROUND);curve(v,q,6,0,0);curve(v,q+6,6,0,0);
    for(int32_t i=0;i<4;++i){const pt c={h.x-90+i*22,h.y-760+i*34};line(v,c,(pt){c.x+64+ruff,c.y-26+i*16-ruff+rs(8,a*7+i*9000)},0);} /* a tuft at the back of its head */
    {   /* the bag: bare skin between the two thin bones of the lower jaw and the throat */
        const pt from={h.x-170,h.y-620},to={h.x-610,h.y-262+gape*3/2};
        for(int32_t i=0;i<12;++i){const pt m=mid(from,to,i*100/11);int32_t sag=rs(full,i<6?i*2730:16384+(i-6)*3277);for(int32_t k=0;k<4;++k)sag+=sag*swing(v,k,44,i*9000)/100;q[i]=(pt){m.x+sag/2,m.y+sag};}
        inside(v,q,12,WET);curve(v,q,12,1,0);
        for(int32_t k=0;k<4;++k){pt r[7];for(int32_t i=0;i<7;++i)r[i]=mid(mid(from,to,8+i*13),q[1+i*3/2],82-k*20+rs(3+v->b/16,i*16000-a*18)+swing(v,k,30,i*14000));if(k&1||u->ring[k]>12)curve(v,r,7,0,u->ring[k]>12?0:1);} /* folds in it, each on a string: it flutters its throat, as they do in the heat */
        if(got>20&&gulp<20){const pt f=mid(mid(from,to,45),q[5],52);const int32_t w=rs(10,a*40);apart(v);round_(v,f,88,34,10,1,0);line(v,(pt){f.x+80,f.y},(pt){f.x+136,f.y-34+w},0);line(v,(pt){f.x+80,f.y},(pt){f.x+136,f.y+34+w},0);line(v,(pt){f.x+136,f.y-34+w},(pt){f.x+136,f.y+34+w},0);}
    }
    form(v,q,beak,beak,0,9,h,100,100,0);                                                               /* long, flat, and wider where it is near, with a hook at the end */
    {const pt under[6]={mid(q[0],q[8],45),mid(q[3],q[5],45),q[5],q[6],q[7],q[8]};hide(v,under,6);inside(v,under,6,HOLLOW);curve(v,under,6,1,0);} /* the side that is in the shade */
    form(v,q,skull,skull,0,8,h,100,100,0);
    eye(v,(pt){h.x-262,h.y-712},8);eye(v,(pt){h.x-160,h.y-700},10);
    form(v,q,wing,wide,spread,10,o,100,100,HOLLOW);
    for(int32_t i=1;i<9;++i){ /* rows of feathers, that open */
        const pt up=mid(q[1+i/2],q[2+i/2],i%2*50),dn=mid(q[9-i/2],q[8-i/2],i%2*50),m=mid(up,dn,46+rs(3+ruff/4,i*9000+a*6));
        line(v,m,(pt){dn.x+ruff/2,dn.y-4},i&1);if(i<8)line(v,m,mid(mid(q[1+(i+1)/2],q[2+(i+1)/2],(i+1)%2*50),mid(q[9-(i+1)/2],q[8-(i+1)/2],(i+1)%2*50),46),0);
    }
    hide(v,(const pt[4]){{640-dip*5,836},{1800,836},{1800,1040},{640-dip*5,1040}},4);
    for(int32_t i=0;i<7;++i){ /* it lies in the water, and the rings run away from it */
        const int32_t k=(int32_t)((v->a*2u+(uint32_t)i*9362u)&65535u),y=838+k/420,w=330+k/60+v->m/3,x=1080+rs(40,i*21000);const unsigned gap=k>44000?2:k>20000;
        line(v,(pt){x-w,y},(pt){x-w/9,y+rs(8,k*3)},gap);line(v,(pt){x+w/9-60,y+4},(pt){x+w,y},gap);
    }
}
static int flies(const bg_ui *u){const int32_t t=life(u,760);return u->shift||(t>=700&&t<1010);}
static void imago(const view *v,int32_t open){ /* the moth, seen from above; its wings unfold, open in percent */
    static const int8_t wing[2][11][2]={ /* in pixels from the hinge: the long fore wing, and the round one under it */
        {{2,-5},{17,-11},{33,-18},{46,-22},{50,-19},{48,-11},{43,-3},{37,4},{25,8},{12,7},{2,3}},{{2,2},{14,4},{26,5},{33,10},{34,17},{29,22},{22,24},{15,23},{9,19},{5,13},{2,7}}};
    const int32_t wide=PX*(500+v->h)/500*open/100;
    for(int32_t s=-1;s<2;s+=2)for(int32_t w=1;w>=0;--w){
        const int32_t a=v->b*(v->b>0?w?6:14:w?18:58)-(100-open)*70;pt p[11]; /* FM sweeps them: back as at rest, or forward as in flight */
        for(int32_t i=0;i<11;++i){const int32_t x=wing[w][i][0]*wide,y=wing[w][i][1]*PX*open/100;p[i]=(pt){CX+s*(x*C(a)+y*S(a))/16384,CY-50+(y*C(a)-x*S(a))/16384+x*v->m/900};}
        body(v,p,11,0);
        for(int32_t i=3;i<8;++i){ /* five veins, and each has its string: it shivers to it */
            const int32_t own=i-3,on=v->u->ring[own];pt l=mid(p[0],p[i],25);
            if(on<13)line(v,l,mid(p[0],p[i],90),2);
            else for(int32_t k=1;k<6;++k){pt e=mid(p[0],p[i],25+k*12);e.y+=swing(v,own,38,k*11000);line(v,l,e,0);l=e;}
        }
        if(open<60)continue;
        /* No spots that stare at you: dark bands across, as most moths have. TIMBRE makes them narrow or broad. */
        const int32_t broad=(w?5:3)+(v->t+100)*(w?10:13)/200;
        for(int32_t k=0;k<(w?1:3);++k){pt q[12];const int32_t at=w?66:30+k*24;
            for(int32_t i=0;i<12;++i){const int32_t j=i<6?i:11-i,n=j*12/5,in_=at+(j&1?3:-2)+(i<6?-broad/2:(broad+1)/2);q[i]=mid(p[0],mid(p[2+n/2],p[lim(3+n/2,2,8)],n%2*50),in_);}
            inside(v,q,12,ERASE);if(k==1)curve(v,q+6,6,0,1);}
        if(!w){const pt c=mid(p[0],mid(p[3],p[7],30),56);curve(v,(const pt[3]){{c.x-s*26,c.y-34},{c.x+s*14,c.y},{c.x-s*22,c.y+34}},3,0,0);} /* the kidney mark */
    }
    { /* a stout body, and a collar of fur */
        pt q[12];for(int32_t i=0;i<12;++i){const int32_t k=i<6?i:11-i;static const uint8_t thick[6]={40,58,60,50,34,8};q[i]=(pt){CX+(i<6?-1:1)*thick[k],CY+20+k*(52+v->e/12)};}
        body(v,q,12,0);for(int32_t i=1;i<5;++i)line(v,q[i],q[11-i],i&1?1:0);
    }
    round_(v,(pt){CX,CY-56},82,104,14,1,0);round_(v,(pt){CX,CY-166},46,40,10,1,0);
    for(int32_t i=-3;i<4;++i)line(v,(pt){CX+i*22,CY-112+mag(i)*8},(pt){CX+i*26,CY-62+mag(i)*6},0);
    for(int32_t s=-1;s<2;s+=2){const pt r={CX+s*26,CY-192};pt l=r;for(int32_t i=1;i<11;++i){ /* it hears with its feelers: a comb, and every string has its own teeth, the low ones at the foot */
        const int32_t own=(i-1)/2,on=v->u->ring[own],w=26+(i<6?i*6:(11-i)*6)+on/3,d=swing(v,own,26,i*5000);
        const pt q={r.x+s*(i*22+i*i*(2+v->b/80))+d/2,r.y-i*34+i*i*2+d/3};line(v,l,q,0);
        line(v,q,(pt){q.x+s*w/2,q.y-w+d},on>12?0:1);line(v,q,(pt){q.x+s*w,q.y+w/2+d},on>12?0:1);l=q;
    }}
}
static void moth(const view *v0){ /* Viola: egg, caterpillar, pupa, moth, and off it goes */
    view w=*v0;const view *const v=&w;const int32_t t=life(v->u,760),a=(int32_t)v->a;
    if(t>=960){w.near_=lim((1023-t)*17,70,1024);w.aside=(t-960)*7;w.turn[3]=0;w.turn[2]=16384;}
    if(t<720){ /* a twig, with a leaf to eat; it sinks away when the moth is there */
        view still=*v;still.turn[0]=0;still.near_=1700;still.aside=0;                  /* from close by */const view *const q=&still;
        const int32_t down=during(t,640,720)*6,eaten=during(t,130,400),y=CY-50+down;
        arm(q,(pt){-60,y+50},65536-500,2300,700,200,a,34,22);
        const int32_t l=(420+v->h)*(100-eaten*7/10)/100;pt leaf[9];
        for(int32_t i=0;i<9;++i){const int32_t k=i<5?i:8-i;leaf[i]=(pt){1150+l*k/4,y+10-k*26+(i<5?-1:1)*rs(120+v->t/2,k*8192)};}
        inside(q,leaf,9,ROUND);curve(q,leaf,9,1,0);line(q,leaf[0],leaf[4],3);
        if(t<130){const int32_t hatch=during(t,90,130);for(int32_t i=0;i<9;++i){const pt e={1260+i%3*62+(i/3&1)*30+rs(4+v->b/12+v->hit/8,a*9+i*9000)+swing(v,i%5,36,i*9000),y-36-i/3*30-i%3*10};round_(q,e,(30+v->e/8)*(100-hatch*(i!=4))/100,(26+v->b/12)*(100-hatch*(i!=4))/100,8,1,0);}}
        else if(t<420){ /* it loops along: the back goes up, and then the front goes on */
            const int32_t g=during(t,130,380)*(100-during(t,400,420))/100,r=20+g*(50+v->h/8)/100,x0=1150-r*6,hump=rs(r*3/2+v->e+v->hit,a*12)+r*3/2;
            for(int32_t i=10;i>=0;--i){
                const int32_t x=x0+(5-i)*(r*5/4-hump/10)+rs(10+v->b/6,i*9000+a*9),c=rs(hump,i*3277);const pt b={x,y-r+10-c};
                if(i<3||i>7)for(int32_t k=0;k<2;++k)line(q,(pt){b.x-8+k*16,b.y+r-8},(pt){b.x-14+k*22,b.y+r+14},0);
                round_(q,b,r*(i==0||i==10?80:100)/100,r,10,1,0);if(i&&g>30)for(int32_t k=-1;k<2;++k){const int32_t own=i%5,on=v->u->ring[own];line(q,(pt){b.x+k*r/2,b.y-r+6},(pt){b.x+k*r*3/4+rs(8,a*12+i*7000)+swing(v,own,40,k*3000),b.y-r-20-v->t/8-on*2/5},on>12?0:1);} /* the hairs it hears with */
                if(!i)eye(q,(pt){b.x+r/2,b.y-r/4-8},6);
            }
        }else if(t<640){ /* the pupa hangs by its tail, and wriggles when it hears you */
            const int32_t g=during(t,420,450),sway=rs(30+v->e+v->hit*2+v->b/3,a*6)+swing(v,0,90,0)+swing(v,1,80,0)+swing(v,2,70,0)+swing(v,3,60,0)+swing(v,4,50,0),len=(250+v->h/2)*g/100,wide=(84+v->t/4)*g/100;pt p[14];
            #define ON(X,Y) (pt){CX+(X)+sway*(Y)/360,y+26+(Y)}
            for(int32_t i=0;i<14;++i){const int32_t k=i<7?i:13-i;p[i]=ON((i<7?-1:1)*rs(wide,2200+k*k*700+k*600),len*k/6);}
            line(q,(pt){CX-20,y+20},p[0],0);inside(q,p,14,CHITIN);curve(q,p,14,1,0);
            for(int32_t k=1;k<4;++k)line(q,p[k],p[13-k],1);
            const pt m=ON(0,len*55/100);curve(q,(const pt[4]){p[3],m,mid(m,p[6],60),p[6]},4,0,0);curve(q,(const pt[3]){p[10],m,mid(m,p[8],50)},3,0,1);   /* the wings show through already */
            #undef ON
        }
    }
    if(t>=640)imago(v,20+during(t,640,740)*80/100);
}
static void amoeba(const view *v){ /* Hollywood Boombass: an amoeba that flows, and eats */
    static const int16_t meal[6][4]={{250,980,-60,8},{390,700,-60,84},{500,330,-50,80},{820,-250,70,36},{930,-560,90,30},{1000,-880,110,6}}; /* when, where, how large */
    const int32_t t=life(v->u,0),reach=during(t,300,420)*(100-during(t,480,580))/100;
    pt p[40];const pt c={CX+rs(100,(int32_t)v->a),CY};
    for(int32_t i=0;i<40;++i){
        const int32_t a=i*TURN/40;int32_t arm=S(a*3+(int32_t)v->a*2)+S(a*5-(int32_t)v->a*3)/2+S(a*2+30000+(int32_t)v->a)/2;arm=arm>0?arm:arm/3;
        const int32_t k=250+v->h/2+v->e+arm*(210+v->t+v->hit)/16384+rs(v->b/8+12,i*26000+(int32_t)v->a*4)+lim(C(a+3500)-9000,0,7400)*reach/5200;p[i]=(pt){c.x+rc(k*9/5,a),c.y+rs(k,a)};
    }
    body(v,p,40,0);
    pt q[40];for(int32_t i=0;i<40;++i)q[i]=mid(p[i],c,14);curve(v,q,40,1,2);
    for(int32_t i=0;i<34;++i){ /* grains stream into the arms */
        const int32_t z=(int32_t)((v->a*(2u+(uint32_t)i%3u)+(uint32_t)i*13000u)&65535u);const pt g=mid(c,q[(i*7+(int32_t)(v->a>>13))%40],20+z*72/65536);if(i%5)grain(v,g);else bead(v,g);
    }
    round_(v,(pt){c.x-60,c.y+20},110+v->m/3,90+v->m/4,16,1,0);round_(v,(pt){c.x-40,c.y+10},36,30,8,0,0);
    const int32_t beat=60+S((int32_t)v->a*3)*40/16384;round_(v,(pt){c.x+230,c.y-60},beat,beat,12,1,0);
    for(int32_t i=0;i<5;++i)if(t>=meal[i][0]&&t<meal[i+1][0]){ /* it flows round its meal, which gets smaller; what is left stays behind */
        const int32_t k=during(t,meal[i][0],meal[i+1][0]),r=meal[i][3]+(meal[i+1][3]-meal[i][3])*k/100;
        const pt m=mid((pt){c.x+meal[i][1],c.y+meal[i][2]},(pt){c.x+meal[i+1][1],c.y+meal[i+1][2]},k);
        if(i>0&&i<4)round_(v,m,r+30,r+26,14,2,1);
        round_(v,m,r,r*9/10,12,1,0);for(int32_t g=0;g<3&&r>20;++g)bead(v,(pt){m.x+rc(r/2,g*21845+(int32_t)v->a*3),m.y+rs(r/2,g*21845+(int32_t)v->a*3)});
    }
}
static void cell(const view *v,pt c,int32_t rx,int32_t ry,int32_t waist,int nucleus){
    pt p[40],q[40];
    for(int32_t i=0;i<40;++i){
        const int32_t a=i*TURN/40,pinch=mag(C(a)),wild=rs(10+v->e/3+v->hit/2,a*6+(int32_t)v->a*12),k=waist+(100-waist)*pinch/16384;
        p[i]=(pt){c.x+rc(rx+wild,a),c.y+rs(ry+wild,a)*k/100*(pinch<9000?100:104)/100};q[i]=mid(p[i],c,7);
    }
    body(v,p,40,0);curve(v,q,40,1,1);
    if(nucleus){const int32_t r=150+v->t/2+v->m/4;round_(v,c,r*11/10,r,18,3,0);for(int32_t i=0;i<9;++i)bead(v,(pt){c.x+rc(r*(i%3+1)/4,i*25000+(int32_t)v->a*2),c.y+rs(r*(i%3+1)/4,i*25000+(int32_t)v->a*2)});}
}
static void mitosis(const view *v){ /* Singing Bowl: one cell becomes two; one goes its way, the other grows and does it again */
    const int32_t t=life(v->u,330),cycle=during(t,200,600),d=100+cycle*3+v->h*3/2,waist=lim(100-cycle*95/100-v->b/6,4,130);
    if(t>=600){
        const int32_t k=during(t,600,900);
        cell(v,(pt){CX+500+k*17+v->h,CY+rs(30,(int32_t)v->a*2)},425,400,100-v->b/6,1);
        cell(v,(pt){CX-(500+v->h)*(100-k)/100,CY},425+k*(125+v->h*3/2)/100,400+k/4,100-v->b/6,1);return;
    }
    cell(v,(pt){CX,CY},425+d*5/4,425,waist,t<110);if(t<110)return;
    const pt l={CX-d*5/4-190,CY},r={CX+d*5/4+190,CY};const int32_t ready=during(t,110,200);
    for(int32_t i=-4;i<=4;++i){ /* the spindle and what it pulls apart */
        const int32_t y=CY+i*(50+v->t/5)*waist/100;const pt m={CX,y};
        if(ready==100){line(v,l,m,i&1?2:1);line(v,m,r,i&1?2:1);}
        if(i&1)continue;
        for(int32_t s=-1;s<2;s+=2){
            const int32_t k=s*(16+v->m/8);const pt c={CX+s*(20+cycle*3+(v->h*3/2+20)*ready/100)+(100-ready)*(i*3%5)/2,CY+i*(34+v->t/8)*lim(waist+30,40,100)/100};
            for(int32_t up=-26;up<27;up+=52){line(v,(pt){c.x-s*40-k,c.y+up},c,0);line(v,(pt){c.x-s*56-k,c.y+up},(pt){c.x-s*16,c.y},0);}
        }
    }
    for(int32_t s=0;s<2&&ready==100;++s)for(int32_t i=0;i<8;++i){const pt c=s?r:l;const int32_t a=i*8192;line(v,(pt){c.x+rc(24,a),c.y+rs(24,a)},(pt){c.x+rc(70+v->m/4,a),c.y+rs(70+v->m/4,a)},0);}
}
static void mycelium(const view *v){ /* Gravity Harp: threads under the forest */
    static const int8_t at[11][2]={{-54,16},{-38,-14},{-22,10},{-14,-22},{-2,22},{2,-4},{18,14},{22,-20},{38,2},{50,-18},{54,20}};
    static const uint8_t tie[17][2]={{0,1},{0,2},{1,2},{1,3},{2,4},{2,5},{3,5},{3,7},{4,5},{4,6},{5,7},{5,6},{6,8},{7,8},{7,9},{8,9},{8,10}};pt p[11];
    for(int32_t i=0;i<11;++i)p[i]=(pt){CX+at[i][0]*PX*(100+v->h/4)/100+rs(26,(int32_t)v->a*2+i*7000),CY+at[i][1]*PX+rs(26+v->e/2,(int32_t)v->a*3+i*11000)};
    for(int32_t k=0;k<17;++k){
        const pt a=p[tie[k][0]],b=p[tie[k][1]];const int32_t own=k%5,on=v->u->ring[own],run=(int32_t)((v->time*(60u+(uint32_t)own*10u)+(uint32_t)k*9001u)&65535u)*11/65536,hum=swing(v,own,36,0); /* it lies in the soil and hardly stirs, but it carries word of it */
        const int32_t pulse=(int32_t)((v->a*(5u+(uint32_t)k%3u)+(uint32_t)k*9001u)&65535u)*11/65536;pt l=a;
        for(int32_t i=1;i<=10;++i){
            pt q=mid(a,b,i*10);const int32_t sag=rs(60+v->m*2/3,i*3277),s=k&1?1:-1;q.y+=sag*s+hum*S(i*3277)/16384;q.x+=rs(20+v->t/4,i*13000+k*5000)*(i<10);
            line(v,l,q,k%3==2&&on<13?1:0);if(on>12&&i==run)round_(v,q,18+on/4,18+on/4,6,4,0);if(i==pulse)round_(v,q,16+v->e/5+v->hit/5,16+v->e/5+v->hit/5,6,1,0);
            if(i==4||i==7)limb(v,q,(s>0?16384:49152)+k*1500,100+v->t/2+v->b/2,2600,900,(int32_t)v->a*2+k*4000,3,1);
            l=q;
        }
    }
    for(int32_t i=0;i<11;++i)round_(v,p[i],24+(i%3)*8,24+(i%3)*8,8,1,0);
}
/* ---------------------------------------------------------- what is struck --- */
/* These move with the object itself: heights come straight from its grid. */
static int32_t height(const view *v,int32_t x,int32_t y){return 2*v->u->surface[lim(y,0,8)*9+lim(x,0,8)];}
static int32_t rim(const view *v,int32_t a,int32_t r){return height(v,4+(rc(r,a)+(C(a)>0?50:-50))/100,4+(rs(r,a)+(S(a)>0?50:-50))/100);}
static void heart(const view *v){ /* Kick: a heart */
    static const int8_t out[22][2]={{2,-14},{8,-20},{16,-20},{22,-14},{23,-5},{20,5},{13,15},{4,24},{-4,28},{-9,25},{-16,15},{-21,5},{-22,-5},{-18,-13},{-11,-17},{-8,-26},{-3,-30},{3,-30},{6,-26},{4,-20},{0,-18},{0,-15}};
    const int32_t beat=100+v->hit/4+v->e/9+S((int32_t)v->a*4)/2600+v->g/4;pt p[22]; /* and the second beat */
    for(int32_t i=0;i<22;++i){const int32_t k=beat+height(v,(i*5)%9,i%9)/6+v->m/12;p[i]=(pt){CX+out[i][0]*(20+v->h/14)*k/100,CY+20+out[i][1]*16*k/100+(out[i][1]>10?v->m:0)};}
    for(int32_t k_=0;k_<3;++k_){const int32_t s=k_==2?1:k_*2;const pt b={CX+(s*110-90)*beat/100,CY-300};const int32_t a=49152+(s-1)*4200+v->t*8;tube(v,b,a,240,(s-1)*3000,300,34,0);}
    body(v,p,22,0);
    const pt top={CX+30,CY-170}; /* the vessels that feed it */
    for(int32_t i=0;i<4;++i){pt q=limb(v,top,16384+(i*2-3)*(2300+v->t*8),210*beat/100,(3-i*2)*900,1200,i*9000+(int32_t)v->a,4,0);
        for(int32_t s=-1;s<2;s+=2)limb(v,q,16384+s*(3500+v->b*20)+(i*2-3)*700,160+v->b,s*1500,900,i*5000,4,v->b>20?0:1);}
    for(int32_t i=0;i<5;++i)line(v,(pt){CX-250+i*14,CY-60+i*70},(pt){CX-200+i*22,CY-80+i*66},1);
}
static void fishbone(const view *v){ /* Snare: a skeleton, ribs that rattle */
    pt c[17];
    for(int32_t i=0;i<17;++i)c[i]=(pt){420+i*82,CY+rs(40+v->e/2,i*3000-(int32_t)v->a*3)+height(v,i/2,4)};
    {   /* and the flesh there was, as an x-ray shows it */
        pt q[24];for(int32_t i=0;i<12;++i){const int32_t n=i*14/11,w=60+rs(300+v->h*2/3,5000+i*2450);q[i]=(pt){c[n].x,c[n].y-w};q[23-i]=(pt){c[n].x,c[n].y+w};}
        inside(v,q,24,GHOST);
    }
    curve(v,c,17,0,0);
    for(int32_t i=1;i<16;++i){
        const int32_t len=(380-i*21+v->h)*(i<3?80:100)/100,shake=rs((10+v->hit+v->e/2)*(100+v->b)/90,i*21000+(int32_t)v->a*9),b=9500+v->t*28;
        round_(v,c[i],20,28,6,1,0);
        if(i<13)for(int32_t s=-1;s<2;s+=2)limb(v,(pt){c[i].x,c[i].y+s*28},s*b+shake*5,len*(s<0?85:100)/100,-s*(2600+v->m*16),0,0,4,0);
    }
    const pt h=c[0];pt k[9]={{h.x+30,h.y-150},{h.x-110,h.y-170},{h.x-260,h.y-80},{h.x-350,h.y+10},{h.x-250,h.y+40},{h.x-330,h.y+90},{h.x-190,h.y+150},{h.x-20,h.y+140},{h.x+50,h.y}};
    k[5].y+=v->hit/2+v->e/3;body(v,k,9,0);round_(v,(pt){h.x-150,h.y-60},44,44,10,0,0);bead(v,(pt){h.x-150,h.y-60});line(v,k[0],k[7],1);
    const pt t=c[16];for(int32_t s=-1;s<2;s+=2)for(int32_t i=0;i<4;++i)line(v,t,(pt){t.x+190+v->m/3-i*24,t.y+s*(210-i*52+v->h/3)},i?1:0);
}
static void tortoise(const view *v){ /* Tom: plates of a tortoise shell */
    const int32_t rx=700+v->h,ry=420+v->m/3;pt o[28];
    for(int32_t s=-1;s<2;s+=2)for(int32_t k=-1;k<2;k+=2){const int32_t w=rs(1500+v->e*20+v->hit*20,(int32_t)v->a*5+(s*k)*9000);const pt b={CX+k*rx*6/10,CY+s*ry*7/10};tube(v,b,s*(k>0?9000:22000)+w,230,0,0,60,0);}
    round_(v,(pt){CX+rx+90+v->e,CY+rs(40,(int32_t)v->a*3)},110,80,12,2,0);
    for(int32_t i=0;i<28;++i)o[i]=(pt){CX+rc(rx+rim(v,i*TURN/28,400)*2,i*TURN/28),CY+rs(ry+rim(v,i*TURN/28,400)*2,i*TURN/28)};
    body(v,o,28,0);pt q[28];for(int32_t i=0;i<28;++i)q[i]=mid(o[i],(pt){CX,CY},15);curve(v,q,28,1,0);
    for(int32_t i=0;i<28;i+=2)line(v,o[i],q[i],0);
    for(int32_t c=0;c<5;++c){ /* hexagons with rings of growth */
        const pt m={CX+(c-2)*(rx*36/100),CY};const int32_t h=height(v,c*2,4),r=(rx*19/100)*(100+h/4)/100;pt x[6];
        for(int32_t i=0;i<6;++i)x[i]=(pt){m.x+rc(r,i*10923+v->b*14),m.y+rs(r*5/4,i*10923+v->b*14)};
        curve(v,x,6,1,0);
        for(int32_t k=1;k<3;++k){pt y[6];for(int32_t i=0;i<6;++i)y[i]=mid(x[i],m,k*(24+v->t/8));curve(v,y,6,1,k==1?1:2);}
        for(int32_t s=0;s<2;++s){const int32_t j=s?1:4;if(c&&c<4){line(v,x[j],(pt){x[j].x+(c-2)*30,CY+(s?1:-1)*(ry*80/100-(c==2?0:40))},0);line(v,x[j+1],(pt){x[j+1].x+(c-2)*30,CY+(s?1:-1)*(ry*80/100-(c==2?0:40))},0);}}
    }
}
/* One trap: two lobes on a hinge, each a deep spoon seen from the side and a little from
 * above: its round back, and past the near edge the hollow inside up to the far edge.
 * up: the way it points. */
static void trap(const view *v,pt at,int32_t up,int32_t len,int32_t open,int fine){
    for(int32_t s=-1;s<2;s+=2){
        const int32_t a=up+s*open,step=fine?1:2,tooth=len*(fine?34+v->b/9:44)/100;pt back[11],near_[11],far_[11],p[22];
        for(int32_t k=0;k<=10;++k){
            const int32_t x=len*(k*k>81?96:k*10)/100,b=rs(100,k*3277)+(k>5?rs(16,(k-5)*6554):0);
            #define ON(q) (pt){at.x+(x*C(a)-s*(q)*S(a))/16384,at.y+(s*(q)*C(a)+x*S(a))/16384}
            back[k]=ON(b*len*(44+height(v,k,2)/14)/10000);near_[k]=ON(b*len*6/10000);far_[k]=ON(-b*len*(19+v->t/60)/10000);
            #undef ON
        }
        for(int32_t k=fine?2:3;k<=10;k+=step){                           /* teeth: they cross like fingers when it shuts */
            const int32_t b=a-s*(15000-k*1200)+rs(500+v->e*8,(int32_t)v->a*4+k*8000);
            const pt r=far_[k],m={r.x+rc(tooth/2,b),r.y+rs(tooth/2,b)};
            line(v,r,m,0);line(v,m,(pt){m.x+rc(tooth/2,b-s*1900),m.y+rs(tooth/2,b-s*1900)},0);
        }
        for(int32_t k=0;k<=10;++k){p[k]=far_[k];p[21-k]=near_[k];}
        if(fine)inside(v,p,22,HOLLOW);
        curve(v,far_,11,0,0);
        for(int32_t k=0;k<=10;++k){p[k]=back[k];p[21-k]=near_[k];}
        inside(v,p,22,ROUND);curve(v,p,22,1,0);
        if(fine)for(int32_t k=3;k<9;k+=2)line(v,mid(near_[k],back[k],22),mid(near_[k],back[k>5?k-1:k],76),3); /* veins */
        if(fine)for(int32_t k=3;k<8;k+=2){ /* three hairs: touch two and it shuts */
            const pt m=mid(near_[k],far_[k],50);const int32_t b=a-s*13000+rs(700,(int32_t)v->a*5+k*9000);line(v,m,(pt){m.x+rc(len/8,b),m.y+rs(len/8,b)},3);
        }
    }
}
/* The stalk is a leaf too: narrow, then broad, and narrow again where the trap begins. */
static void stalk(const view *v,pt foot,pt h,int32_t wide){
    pt all[22],rib[11];
    for(int32_t k=0;k<=10;++k){
        const int32_t f=k*10,w=10+rs(wide,k*k*32768/100*(k<10));
        const pt q={foot.x+(h.x-foot.x)*f/100,foot.y-(foot.y-h.y)*f*(200-f)/10000};rib[k]=q;
        const int32_t dx=k>2?h.x-foot.x:0,dy=(foot.y-h.y)*(200-2*f)/100+1,l=mag(dx)+mag(dy);     /* across the way it goes */
        const int32_t x=w*dy/l*5/4,y=w*dx/l*5/4;
        all[k]=(pt){q.x-x,q.y-y};all[21-k]=(pt){q.x+x,q.y+y};
    }
    inside(v,all,22,ROUND);curve(v,all,22,1,0);curve(v,rib+1,9,0,3);
}
static void flytrap(const view *v){ /* Tabla: a Venus flytrap, quick fingers, and now and then a meal */
    const int32_t t_=life(v->u,0),lands=during(t_,560,640),shut=during(t_,642,650)*(100-during(t_,860,990))/100;pt mouth={0,0};
    ground(v,17);
    const int32_t open=lim(10600-v->t*16+v->g*40-v->e*18-v->hit*55+rs(350,(int32_t)v->a*3),1900,12600);
    static const int16_t to[3][5]={{CX-620,650,250,-3400,80},{CX+630,700,220,3600,95},{CX+20,620,430,900,100}}; /* where, how large, leaning, how open */
    for(int32_t i=0;i<3;++i){
        const pt h={to[i][0]+rs(26,(int32_t)v->a*2+i*20000),to[i][1]-v->m*(i==2?1:0)-(i==2?v->hit/3:0)};
        stalk(v,(pt){CX+(i==2?0:(i*2-1)*40),FLOOR+6},(pt){h.x,h.y+10},i==2?84:62);
        trap(v,h,49152+to[i][3]+rs(500,(int32_t)v->a*2+i*9000),to[i][2]+v->h*to[i][2]/330,(i==2?open+(1700-open)*shut/100:open)*to[i][4]/100,i==2);
        mouth=(pt){h.x+40,h.y-150};
    }
    /* Somebody comes to look, and is gone when it snaps; but one of them sits down inside. */
    if(t_>=646&&t_<920)return;
    const int32_t away=v->hit*9+v->e*2,t=(int32_t)v->time*11;
    const pt f=mid((pt){CX+rs(330+away,t)+rs(60,t*5)+(100-during(t_<560?t_+1024:t_,920,1024)*(t_<560||t_>900)-(t_>=560&&t_<=900)*100)*14,150-away-v->h/3+rs(70,t*2)+rs(20,t*7)},mouth,lands*(t_<900));
    const int32_t flap=lands==100&&t_<900?10:v->time/60u&1u?70:20;apart(v);round_(v,f,34,24,8,1,0);bead(v,f);
    for(int32_t s=-1;s<2;s+=2){line(v,f,(pt){f.x+s*70,f.y-flap},0);line(v,(pt){f.x+s*70,f.y-flap},(pt){f.x+s*24,f.y-flap/2-20},0);}
}
/* Half a ring of strap-shaped florets, each with small teeth at its end: they leave the
 * head at angle at from upright, and bend by curl on their way. half: 0 behind, 1 in front. */
static void florets(const view *v,pt c,int32_t half,int32_t n,int32_t foot,int32_t at,int32_t curl,int32_t l){
    pt base[13],bend[13]={{0,0}},tip[13],all[30],edge[25];int32_t k=0;
    for(int32_t i=0;i<=n;++i){
        const int32_t a=(half?0:TURN/2)+i*(TURN/2)/n,own=at+rs(400+mag(v->b)*14,(int32_t)v->a*5+i*9001);
        int32_t r=foot,z=0;pt *const to[3]={&base[i],&bend[i],&tip[i]};
        for(int32_t part=0;part<3;++part){
            *to[part]=(pt){c.x+rc(r,a),c.y-z*84/100+rs(r,a)*54/100}; /* we look down on it a little */
            const int32_t t=own+curl*(part+1)/2,far=l*(94+(i&1)*6)/200;r+=rs(far,t);z+=rc(far,t);
        }
    }
    for(int32_t i=0;i<=n;++i)all[k++]=tip[i];
    all[k++]=bend[n];for(int32_t i=n;i>=0;i-=n>6?3:n>4?2:1)all[k++]=base[i];
    all[k++]=bend[0];inside(v,all,k,ROUND);
    for(int32_t i=0;i<=n;++i){
        edge[i*2]=mid(base[i],tip[i],i&&i<n?82:100);
        if(i<n)edge[i*2+1]=mid(mid(bend[i],bend[i+1],50),mid(tip[i],tip[i+1],50),118);
        if(i&&i<n){ /* packed close together only the shadow between them is left */
            const int tight=mag(tip[i+1].x-tip[i-1].x)+mag(tip[i+1].y-tip[i-1].y)<7*PX;
            line(v,mid(base[i],bend[i],30),bend[i],tight||i&1?ERASE:0);line(v,bend[i],edge[i*2],tight?ERASE:0);
        }
    }
    curve(v,edge,2*n+1,0,0);
    for(int32_t i=0;i<=n;i+=n){line(v,base[i],bend[i],0);line(v,bend[i],tip[i],0);}
}
static void dandelion(const view *v){ /* Crash: a bud, a flower, and a seed head that lets go, over and over */
    /* How old it is: -100 a bud, 0 in flower, 36 shut again, 100 a clock, until 180 the seeds
     * leave, 215 bald, and from there the stalk sinks and the next bud comes up. */
    const int32_t old=(v->m+100+v->u->grown*360/65536)%360-100,m=old>232?-100:old,
        down=old>232?(260-old)*23:lim((old-215)*38,0,650);
    const int32_t sway=rs(30+v->e/3,(int32_t)v->a*2)+v->b*2,ripe=m-36;const pt c={CX+sway,CY+30-lim((m-10)*5,0,130)+down};
    const int32_t wide=m<0?100+m*9/10:lim(100-m*5/2,0,100);
    {   /* a hollow stem, up from the edge of the picture: it bends, its foot stays */
        pt q[14];for(int32_t i=0;i<7;++i)for(int32_t k=0;k<2;++k)q[k?13-i:i]=(pt){CX+(i<5?sway*(5-i)*(5-i)/25:0)+(i<6?rs(30+v->h/4,i*6553):0)+(k*2-1)*(17+i*3),i<6?c.y+40+lim(FLOOR-48-c.y,0,2000)*i/5:64*PX};
        inside(v,q,14,ROUND);curve(v,q,7,0,0);curve(v,q+7,7,0,0);
    }
    if(ripe<=0){
        const int32_t l=(440+v->h*3/2)*(66+wide*34/100)/100,flinch=v->hit*24,fold=v->t*(v->t<0?70:120)+rs(700+v->e*14,(int32_t)v->a*3);
        for(int32_t half=0;half<2;++half){
            if(half){ /* the green cup; its outer leaves always hang back: that is how you know a dandelion */
                const pt cup[7]={{c.x-84,c.y-20},{c.x-74,c.y+34},{c.x-40,c.y+72},{c.x,c.y+84},{c.x+40,c.y+72},{c.x+74,c.y+34},{c.x+84,c.y-20}};
                body(v,cup,7,0);
                for(int32_t k=-2;k<3;++k){const pt b={c.x+k*30,c.y+56-mag(k)*8},e={b.x+k*30,b.y+76-mag(k)*14};inside(v,(pt[3]){{b.x-16,b.y},{b.x+16,b.y},e},3,ERASE);line(v,(pt){b.x-16,b.y},e,0);line(v,(pt){b.x+16,b.y},e,0);}
            }
            for(int32_t j=0;j<3;++j){
                const int32_t ring=half&&wide<50?2-j:j; /* shut, the outer ones cover the rest */
                florets(v,(pt){c.x,c.y-20},half,12-ring*3,72-ring*18,lim((14600-ring*5000)*wide/100+fold*(3-ring)/6-flinch,300,23000),fold*(4-ring)/5,l*(20-ring*4)/20+height(v,4,ring*4)/2);
            }
        }
        return;
    }
    const int32_t size=lim(20+ripe*2,0,100),haze=(300+v->h/2)*size/100*lim(190-m,0,90)/90,wind=lim(80+v->b*3/2,-100,100);
    if(haze>60)round_(v,c,haze,haze,24,4,GLASS);
    for(int32_t i=0;i<46;++i){
        const int32_t far=(i*11)%17,r=60,fly=m-100-(i*19)%46*80/46,w=(62+v->h/4)*size/100;        /* each goes in its own time */
        if(fly>24)continue;
        const int32_t L=(190+far*7+v->h/2+rim(v,i*TURN/46,380)+(v->e+v->hit)/3*(far>5))*size/100,go=fly>0?fly*(60+far*2):0;
        int32_t a=i*TURN/46;if(fly>0)a+=((int32_t)((uint32_t)(49152-a)&65535u)-(a<16384||a>49152?65536:0))*lim(fly,0,8)/9+rs(1500,fly*5000+i*9000); /* and hangs from its umbrella */
        const pt o={c.x+go*wind/100,c.y-go*(112-mag(wind))/200+rs(go/12,fly*4000)},p={o.x+rc(r,a),o.y+rs(r,a)},q={o.x+rc(L,a),o.y+rs(L,a)};
        line(v,p,q,far&1?1:0); /* damp folds the little umbrellas, a dry wind spreads them */
        for(int32_t k=-1;k<2;++k)line(v,q,(pt){q.x+rc(w,a+k*(5600+v->t*24)),q.y+rs(w,a+k*(5600+v->t*24))},k?0:1);
    }
    for(int32_t i=-2;i<3;++i)line(v,(pt){c.x+i*16,c.y+40},(pt){c.x+i*38,c.y+104-mag(i)*12},0);          /* the leaves of the cup, bent right back */
    round_(v,c,58,50,12,1,0);for(int32_t i=0;i<5;++i)grain(v,(pt){c.x+rc(26,i*13107),c.y+rs(26,i*13107)});
}
/* One liberty cap: a tall soft hat with a crooked tip on a stem that goes its own way.
 * h is the middle of its rim, tilt how rakishly it sits, size how near it is; of the near
 * ones you see the underside. They dance: a stroke squashes them, then up they go again. */
static void bell(const view *v,int32_t foot,pt h,int32_t size,int32_t tilt,int32_t seed){
    static const int16_t out[8]={13,30,42,104,168,212,232,226},down[8]={0,20,72,122,210,312,414,462};
    const int32_t squash=lim(v->hit/5,-10,28),tall=size*(100+v->b/5-squash)/100,wide=size*(100+v->h/4+squash)/100; /* a cap is stiff: it swells when it is damp, and that is all */
    tilt+=rs(600+v->e*6,(int32_t)v->a*4+seed*11000);h.x+=rs(22+v->e/5,(int32_t)v->a*4+seed*11000);h.y+=squash*size/40;
    const int32_t c=C(tilt),n=S(tilt),rx=226*wide/100,ry=rx*3/11,crook=(tilt<0?-1:1)*size/2;const int near_=seed==3||seed==4;pt p[25],q[20];
    #define ON(X,Y) (pt){h.x+((X)*c-(Y)*n)/16384,h.y+((Y)*c+(X)*n)/16384}
    /* First the stem: out of the hat the way that sits, then in a bend to where it stands. */
    pt leg[14];const pt knee={h.x-(int32_t)((int64_t)n*size*4/16384),h.y+(64*PX-h.y)*6/10};
    for(int32_t i=0;i<7;++i){
        const int32_t k=i*100/6,e=100-(100-k)*(100-k)/100,g=100-(100-e)*(100-e)/100;pt m=mid(mid(h,knee,k),mid(knee,(pt){foot,64*PX},k),k);m.x=mid(mid(h,knee,e),(pt){foot,0},g).x;
        const int32_t w=size*(15+i)/100+5,x=m.x+rs((16+v->t/5)*size/100,i*10922+seed*20000);leg[i]=(pt){x-w,m.y};leg[13-i]=(pt){x+w,m.y};
    }
    for(int32_t i=0;i<8;++i){
        const int32_t give=i>2&&i<7?height(v,i,4)*size/420:0,y=(down[i]-462)*tall/100,x=i<3?crook*(3-i)*(3-i)/9:0,w=out[i]*wide/100+give;
        p[i]=ON(x-w,y);p[24-i]=ON(x+w,y);
    }
    for(int32_t i=1;i<10;++i)p[7+i]=ON(-rc(rx,i*3277),rs(ry,i*3277));    /* the near side of the rim */
    if(!near_)body(v,leg,14,0);
    body(v,p,25,0);
    line(v,mid(p[3],p[21],24),mid(p[5],p[19],17),0);                     /* it glistens */
    if(near_){
        for(int32_t i=0;i<20;++i)q[i]=ON(rc(rx-14,i*TURN/20),rs(ry-8,i*TURN/20));
        inside(v,q,20,HOLLOW);curve(v,q,20,1,0);                          /* gills, all round the stem */
        for(int32_t i=0;i<20;++i)line(v,mid(h,q[i],24),mid(h,q[i],lim(74+v->t/6,50,94)),3);
        body(v,leg,14,0);
    }
    #undef ON
}
static void toadstool(const view *v){ /* Ride: a dancing family of liberty caps, and their spores */
    static const int16_t at[5][5]={{-400,-770,690,54,-3900},{560,800,730,48,4300},{250,430,530,88,3000},{-190,-280,590,116,-1900},{60,110,840,38,2400}}; /* foot, hat, how near, how rakish */
    for(int32_t i=0;i<8+(v->b+100)/8+v->e/6;++i){const int32_t z=(int32_t)((v->a*3u+(uint32_t)i*10007u)&65535u);grain(v,(pt){CX-900+(i*331)%1800+rs(60,z+i*5000),700+z*300/65536});}
    for(int32_t i=0;i<5;++i){ /* they come up in turn, small and tight, and sink back when the spores are gone */
        const int32_t t=(life(v->u,330)+i*150)&1023,g=v->kind==LUNG?100:during(t,0,130)*(100-during(t,900,1010))/100;if(g<6)continue;
        bell(v,CX+at[i][0],(pt){CX+at[i][0]+(at[i][1]-at[i][0])*g/100,64*PX+60-(64*PX+60-at[i][2]+v->m*at[i][3]/300)*g/100},at[i][3]*(25+g*3/4)/100,at[i][4]*g/100,i+1);
    }
}
static void sunflower(const view *v){ /* Tam tam: seeds in their spirals, and when they are ripe the petals fall */
    const int32_t t=life(v->u,100),fresh=t>800?during(t,890,1015):100,seeds=116-(t>740?during(t,760,870)*(100-fresh)/100*8/10:0);
    const int32_t turn=24971+v->t*2;const pt c={CX,CY};
    arm(v,(pt){CX+30,64*PX+40},50000,420,-1200,0,0,44,40);
    for(int32_t i=0;i<24;++i){ /* two rings of petals, the far one shows between */
        const int32_t near_=i>11,a=(i%12)*TURN/12+near_*2730+rs(700,(int32_t)v->a*2+i*5000),l=(near_?290:330)+v->m/2+v->e,twist=v->b*14;
        const int32_t fall=t<890?t-560-i*7%24*8:0;if(fall>56||fresh<8)continue;const pt o={c.x+(fall>0?rs(50,fall*2300+i*9000):0),c.y+(fall>0?fall*fall/3+fall*3:0)};
        #define P(R,A) (pt){o.x+rc((350+(R)*fresh/100)*5/4,a+(A)),o.y+rs(280+(R)*fresh/100*4/5,a+(A))}
        const pt q[7]={P(near_?-20:90,-1500),P(l*4/10,-1750+twist/3),P(l*8/10,-700+twist),P(l,twist*5/4),P(l*8/10,800+twist),P(l*4/10,1750+twist/3),P(near_?-20:90,1500)};
        #undef P
        inside(v,q,7,near_?ROUND:HOLLOW);curve(v,q,7,0,0);if(near_)line(v,mid(q[0],q[6],50),mid(q[2],q[4],50),1);
    }
    round_(v,c,430,300,26,2,0);
    for(int32_t i=2;i<seeds;++i){ /* the ripe ones stand at the edge, the young ones in the middle; the light comes from the left */
        int32_t root=8;while(root*root<i*256)root+=4;
        const int32_t a=i*turn,h=rim(v,a,root*2)/3,r=root*(166+v->h/4)/100*(100+h/3)/100;
        const pt p={c.x+rc(r*14/10,a),c.y+rs(r,a)};if(i<30+v->hit/3||p.x-c.x+p.y-c.y>230)grain(v,p);else line(v,p,(pt){p.x+PX,p.y+(p.x-c.x+p.y-c.y<-60+v->g*2?PX:0)},0);
    }
}
static void manta(const view *v){ /* Steel Sheet: a manta ray on the wing */
    pt f[2][9],b[2][9];const int32_t beat=(int32_t)v->a*4;const pt c={CX,CY+rs(50,beat+20000)};
    for(int32_t s=0;s<2;++s)for(int32_t i=0;i<9;++i){
        const int32_t k=s?1:-1,x=i*(100+v->h/6),up=(i>5?v->b*(i-5)/3:0)+rs((120+v->e+v->m/2)*i*i/64,beat-i*(2200+v->t*10))-height(v,4+k*i/2,4)*i/9;
        f[s][i]=(pt){c.x+k*x,c.y-150+i*i*2-up};b[s][i]=(pt){c.x+k*x*(98-(i<8?v->b*i/50:0))/100,c.y+230-i*(44+v->t/8)+i*i*3-up};
    }
    pt all[36];for(int32_t i=0;i<9;++i){all[i]=f[0][8-i];all[9+i]=f[1][i];all[18+i]=b[1][8-i];all[27+i]=b[0][i];}
    limb(v,(pt){c.x,c.y+220},16384,420+v->b,0,2600+v->e*20,(int32_t)v->a*6,8,0);
    body(v,all,36,0);
    for(int32_t s=0;s<2;++s){
        const int32_t k=s?1:-1;
        for(int32_t i=1;i<8;++i)line(v,mid(f[s][i],b[s][i],12),mid(f[s][i],b[s][i],i>5?70:88),i&1?1:2);
        limb(v,(pt){c.x+k*90,c.y-150},49152+k*1500,150+v->hit/2,-k*(4000+v->b*20),0,0,4,0);limb(v,(pt){c.x+k*160,c.y-140},49152-k*600,120+v->hit/2,-k*4000,0,0,4,0);
        for(int32_t i=0;i<5;++i)line(v,(pt){c.x+k*70,c.y-40+i*40},(pt){c.x+k*(150-i*12),c.y-56+i*38+v->hit/6},0);
        bead(v,(pt){c.x+k*180,c.y-110});
    }
}
/* It found one, but not every time. */
static int with_ball(uint32_t lap){return lap%3u==0;}
static void beetle(const view *still){ /* Anvil: a dung beetle. With a ball it walks backwards, front legs on the ground, hind legs on the ball; without one it follows its head */
    const int32_t open=(still->hit*3/2+still->e/2)*12+still->m*16+1600+(still->g>0?still->g*14:still->g*6),h=height(still,4,4)*3;
    /* Nineteen steps to come round; it leans into every one of them. */
    const int32_t part=(int32_t)(still->u->path/100u*65536u/(ACROSS*STRIDE/100u)),push=with_ball(still->u->lap+(part>=TURN/2)),step=push?part*19:-part*19,lean=rs(900+still->e*7,step);
    view me=*still;me.axis=3;me.c=C(lean);me.s=S(lean);const view *v=still;
    const pt ball={CX-510,CY},c={CX+150+rs(16,step*2),CY+rs(16,step)};const int32_t R=226;
    /* It rolls as far as it goes: two turns for a round. */
    const int32_t roll=part*2;
    round_(v,ball,R,R,24,1,0);
    for(int32_t i=0;i<9;++i){ /* lumps, evenly over a sphere: a hollow with a lit edge */
        const int32_t q=(i-4)*R/6,a=i*40503+roll,w=R*C(q*9000/R)/16384,wide=62*C(a)/16384;if(wide<20)continue;
        const pt g={ball.x-w*S(a)/18000,ball.y+q};
        for(int32_t k=-2;k<3;++k){const int32_t x=k==-2?wide/2:wide;line(v,(pt){g.x-x,g.y+k*PX},(pt){g.x+x,g.y+k*PX},ERASE);}
        line(v,(pt){g.x-wide,g.y+2*PX},(pt){g.x+wide,g.y+PX},0);
    }
    still->u->ball=still->u->count;
    v=&me;
    for(int32_t s=-1;s<2;s+=2)for(int32_t i=0;i<3;++i){ /* three down, three up, in turn */
        const int32_t on=step+(s*(i==1?-1:1)>0?0:TURN/2),go=-rc(70+v->e/3,on),up=lim(-rs(90,on),0,90);
        const pt b={c.x+230-i*190,c.y+s*150};pt k,e;
        if(i==2&&!push){k=(pt){c.x-230+go/2,c.y+s*(330-up/3+v->t/2)};e=(pt){c.x-400+go,c.y+s*(420-up)};}
        else if(i==2){ /* hand over hand, along the ball */
            const int32_t a=s*(7600+go*50);k=(pt){c.x-310+go/2,c.y+s*(350+up/2+v->t/2)};e=(pt){ball.x+rc(R+up/3-8,a),ball.y+rs(R+up/3-8,a)};
        }else if(i){k=(pt){c.x+20+go/2,c.y+s*(350-up/3+v->t/2)};e=(pt){c.x-70+go,c.y+s*(480-up)};}
        else{k=(pt){c.x+400+go/2,c.y+s*(300-up/3+v->t/2)};e=(pt){c.x+530+go,c.y+s*(440-up)};}
        apart(v);line(v,b,k,0);line(v,(pt){b.x+24,b.y},(pt){k.x+16,k.y},0);line(v,k,e,0);
        line(v,e,(pt){e.x+(i==2?-60:50),e.y+(i==2?-s*20:s*30)},0);
    }
    for(int32_t s=-1;s<2;s+=2)apart(v),limb(v,(pt){c.x+560,c.y+s*50},s*(5000+v->b*30),330,-s*5000,1200,(int32_t)v->a*5,5,0);
    for(int32_t s=-1;s<2;s+=2){ /* wing cases that open from the shoulder */
        pt p[14];for(int32_t i=0;i<14;++i){const int32_t a=i*32768/13,x=-rc(330+v->h/2,a)-330-v->h/2,y=s*rs(270+v->h/2+h/3,a);const int32_t t=-s*open/2;p[i]=(pt){c.x+220+(x*C(t)-y*S(t))/16384,c.y+s*8+(y*C(t)+x*S(t))/16384};}
        body(v,p,14,0);
        for(int32_t k=1;k<4;++k){pt q[10];for(int32_t i=0;i<10;++i)q[i]=mid(p[i+2],mid(p[0],p[13],100-(i+2)*100/13),k*24);curve(v,q,10,0,k==2?1:2);}
    }
    round_(v,(pt){c.x+320,c.y},130,230+v->h/3,18,1,0);round_(v,(pt){c.x+470,c.y},90,110,14,1,0);
    for(int32_t s=-1;s<2;s+=2){bead(v,(pt){c.x+500,c.y+s*80});limb(v,(pt){c.x+545,c.y+s*40},s*3500,130+v->b/3,-s*(7000+v->hit*30),0,0,3,0);line(v,(pt){c.x+290,c.y+s*60},(pt){c.x+350,c.y+s*130},1);}
}
static void leaves(const view *v){
    for(int32_t i=0;i<3;i+=2){ /* leaves on the stem */
        const pt b={290-i*12,230+i*280};const int32_t a=(i?2500:-3500)+rs(1500+v->hit*20,(int32_t)v->a*3+i*20000)-v->t*20,L=330+v->t/2;pt p[12];
        for(int32_t j=0;j<12;++j){const int32_t t=j*TURN/12,x=L/2-rc(L/2,t),y=rs(96+v->t/6,t)*(C(t)>0?120:80)/100;p[j]=(pt){b.x+(x*C(a)-y*S(a))/16384,b.y+(y*C(a)+x*S(a))/16384};}
        body(v,p,12,0);line(v,p[0],p[6],0);for(int32_t j=1;j<4;++j){line(v,mid(p[0],p[6],j*25),mid(p[j+1],p[6],20),1);line(v,mid(p[0],p[6],j*25),mid(p[11-j],p[6],20),1);}
    }
}
static void tendril(const view *v){ /* Coil: a climbing tendril */
    const int32_t wound=(144+v->h)*(TURN/36)*2;    /* eight times round, and it winds without a jump */
    channel(v,(pt){270,-10},(pt){330,-10},(pt){236,1030},(pt){300,1030});
    line(v,(pt){330,-10},(pt){300,1030},0);line(v,(pt){270,-10},(pt){236,1030},0);
    leaves(v);
    /* Of every turn one half goes behind and the other comes back in front. */
    for(int32_t near_=0;near_<2;++near_){pt l={0,0},l2={0,0};int on=0;for(int32_t i=0;i<=170;++i){
        const int32_t k=i*80/170,h=v->u->surface[k],a=(int32_t)((int64_t)i*wound/170),grown=i<20?i:20,x=318+i*8+h*(3+v->b/50)*grown/20,r=(190+v->m/2+h/2)*(i<20?i:20)/20*(i>150?170-i:20)/20;
        const pt p={x+rc(r/2,a),CY+rs(r,a)+rs(70+v->e/2,k*900+(int32_t)v->a*2)*grown/20},q={p.x+22,p.y+26};
        const int here=(C(a-wound/340)>0)==near_;
        if(i&&here){if(!on)apart(v);line(v,l,p,0);if(near_)line(v,l2,q,S(a)>0?0:1);}
        on=i&&here;l=p;l2=q;
    }}
    apart(v);line(v,(pt){1690,CY},(pt){1690+280,CY-120+rs(40,(int32_t)v->a*2)},0);
}
/* The reverb: a pair of lungs, and for what grows a tree, which is a lung on its head: airways
 * that fork, and where the air goes in and out a leaf. h size, t tone, m decay, b mix.
 * There DECAY makes it grow leaves. Who lives in water has the sea, microbes a dish, and the
 * toadstools dream of themselves: see bg_wind_home(). The five homes share three acoustic profiles. */

static void bronchi(const view *v,pt p,int32_t a,int32_t len,int32_t depth,int32_t s,int32_t seed){
    const pt q=limb(v,p,a,len,0,300,(int32_t)v->a*2+seed*4000,2,depth>1?0:v->t>0?0:1);
    if(!depth){round_(v,q,14+(v->b+100)/7,14+(v->b+100)/7,7,0,seed&1?1:0);return;}
    bronchi(v,q,a-s*(2600+seed%3*500),len*3/4,depth-1,s,seed*2+1);bronchi(v,q,a+s*(6200-seed%2*900),len*3/4,depth-1,s,seed*2);
}
static void lung(const view *v){
    const int32_t air=S((int32_t)v->a*3)*3/1639,w=430+v->h*2+air,deep=2+(v->m+100)/60;
    channel(v,(pt){CX-40,-10},(pt){CX+40,-10},(pt){CX-40,190},(pt){CX+40,190});
    for(int32_t s=-40;s<41;s+=80)line(v,(pt){CX+s,-10},(pt){CX+s,190},0);
    for(int32_t i=0;i<4;++i)line(v,(pt){CX-40,20+i*46},(pt){CX+40,20+i*46},1);
    for(int32_t s=-1;s<2;s+=2){ /* its right one, at your left, has three lobes; the other two, and a notch for the heart */
        pt p[20];
        for(int32_t i=0;i<20;++i){const int32_t t=i*TURN/20;const int32_t notch=s>0&&C(t)<-6000&&S(t)>2000?70:0;p[i]=(pt){CX+s*(110+w/2+notch+rc(w/2,t)*(S(t)>0?115:80)/100),CY+40+rs(400+v->h/3+air,t)};}
        body(v,p,20,0);line(v,mid(p[13],p[14],50),p[4],1);if(s<0)line(v,mid(p[13],p[4],55),p[0],1);
        bronchi(v,(pt){CX+s*30,190},s>0?8600:32768-8600,185+v->h/2,lim(deep,1,4),s,s>0?1:2);
    }
}
static void tree(const view *v){
    static const int8_t at[8][2]={{-3,-20},{-24,-12},{23,-11},{-39,4},{38,5},{-15,1},{14,4},{1,-7}}; /* tufts of leaves, the near ones last */
    const int32_t n=(v->m+124)/25,big=100+v->h/4,r=(170+v->b*2/3)*(92+v->u->calm/1000)/100; /* the leaves open to the light, but nothing in it breathes */
    pt c[8],p[18];
    for(int32_t i=0;i<8;++i)c[i]=(pt){CX+at[i][0]*big*4/25+rs(24+v->e/3,(int32_t)v->a*2+i*2000),CY-20+at[i][1]*big*4/25+rs(12,(int32_t)v->a*3+i*9000)};
    for(int32_t i=0;i<8;++i){
        const pt b[3]={{CX-24,800-i*24},c[i],{CX+24,790-i*24}};shade(v,b,3);curve(v,b,3,0,0);
        for(int32_t k=-1;k<2;++k)limb(v,mid(b[0],c[i],70+k*k*20),49152+at[i][0]*180+k*5000,150,k*3000,0,0,2,0); /* twigs */
    }
    arm(v,(pt){CX,64*PX+30},49152,330,0,0,0,70,34);
    for(int32_t i=0;i<n;++i){
        for(int32_t k=0;k<18;++k){const int32_t a=k*TURN/18+i*3000,l=r*(k&1?84:108)/100;p[k]=(pt){c[i].x+rc(l*5/4,a),c[i].y+rs(l,a)};}
        shade(v,p,18);curve(v,p,18,1,v->t>-60?0:1);
    }
}
static void sea(const view *v){
    for(int32_t i=0;i<4;++i){ /* from the horizon to your feet: DECAY is how high they go, size how long they are */
        static const int16_t at[4][2]={{270,50},{350,80},{480,130},{680,210}};
        const int32_t near_=at[i][1],high=near_*(150+v->m+v->e)/160,wave=65536*20/(near_*(150+v->h/2)),y=at[i][1]/4+at[i][0]-high/2;pt p[25];
        for(int32_t k=0;k<23;++k){
            const int32_t x=k*100-60,a=x*wave+i*21000-(int32_t)v->a*(4-i);
            p[k]=(pt){x+rs(high/3,a),y+mag(rs(high,a/2))}; /* sharp on top and round below, as water is */
        }
        p[23]=(pt){2300,y+near_*2+high};p[24]=(pt){-200,y+near_*2+high};
        inside(v,p,25,ERASE);if(v->t>-60)inside(v,p,25,i&1?GLASS:HOLLOW);
        curve(v,p,23,0,0);
        if(v->t>-60)for(int32_t k=0;k<5;++k){ /* what drifts in it goes one way, as through gills */
            const int32_t at=(int32_t)(((uint32_t)k*13107u+(uint32_t)i*5000u+v->a*(6u-(uint32_t)i))&65535u)*22;const pt q=mid(p[at>>16],p[(at>>16)+1],(at&65535)*100>>16);
            line(v,(pt){q.x,q.y+near_/2},(pt){q.x+near_/2,q.y+near_/2},v->t>20?0:1);
        }
    }
}
static void colony(const view *v){ /* bacteria in a dish: they divide, and the louder it is, the more there are */
    const int32_t w=560+v->h*2,n=lim(5+(v->m+100)/7+v->u->calm/250,5,60);const pt c={CX,CY};
    round_(v,c,w+50,w*3/4+44,28,0,0);round_(v,c,w,w*3/4,28,4,v->t<0?HOLLOW:GLASS);round_(v,c,w,w*3/4,28,0,1);
    for(int32_t i=0;i<n;++i){
        int32_t root=8;while(root*root<i*256+128)root+=4;
        const int32_t a=i*25033,turn=i*14000+rs(3000,(int32_t)v->a*2+i*9000),l=36+(v->b+100)/8+i%3*8;
        const pt p={CX+rc(root*w/138,a)+rs(12,(int32_t)v->a*5+i*7000),CY+rs(root*w/184,a)};
        apart(v);
        for(int32_t k=-1;k<2;++k){const pt q={p.x-rs(k*14,turn),p.y+rc(k*14,turn)};const int32_t s=k?l-10:l;line(v,(pt){q.x-rc(s,turn),q.y-rs(s,turn)},(pt){q.x+rc(s,turn),q.y+rs(s,turn)},0);}
        if(i&1)line(v,(pt){p.x-rs(20,turn),p.y+rc(20,turn)},(pt){p.x+rs(20,turn),p.y-rc(20,turn)},ERASE); /* this one is two already */
    }
}
/* A dream has only half the dots. */
static void doze(uint8_t *f){
    for(unsigned i=0;i<1024u;i+=2u){
        const unsigned a=f[i],b=f[i+1u],one=a^b,two=a&b,q=(two|two>>1|(one&one>>1))&0x55u;f[i]=f[i+1u]=(uint8_t)(q*3u);
    }
}
static void (*const scenes[BG_ALL_MODELS])(const view *)={
    stentor,worm,medusa,anemone,diatom,xylem,paramecium,tadpoles,lamprey,chorus,
    fern,neuron,rings_of_age,roots,cochlea,pelican,moth,amoeba,mitosis,mycelium,
    heart,fishbone,tortoise,flytrap,dandelion,toadstool,sunflower,manta,beetle,tendril
};
/* ------------------------------------------------------------ lettering --- */
/* Strokes on a 5 x 7 grid, digits are x and y, a space lifts the pen. */
static const char *const letters[26]={
    "0602204246 0444","00063645443303 33424130 0030","4130100105163645","00062644422000","40000646 0333","400006 0333",
    "41301001051636454323","0006 4046 0343","1030 2026 1636","4045361605","0006 400346","000646","0600234046","06004640",
    "103041453616050110","06003041423303","103041453616050110 3446","06003041423303 2346","413010010213334445361605","0040 2026",
    "000516364540","002640","0016233640","0046 4006","002340 2326","00400646"};
static const char *const digits[10]={"103041453616050110 0541","112026 1636","013040420646 0110","00402242453616 0516","3630034304","400003324345361605",
    "4010010516364543320304","004026","12011030414233130405163645443313","42311001021343 4335260616"};
static void text(bg_ui *u,const char *s,int32_t x,int32_t y){
    for(;*s;++s,x+=6*PX){
        const char c=*s>='a'?(char)(*s-32):*s;
        if((c<'A'||c>'Z')&&(c<'0'||c>'9'))continue;
        pt last={0,0};int down=0;
        for(const char *g=c<='9'?digits[c-'0']:letters[c-'A'];*g;){
            if(*g==' '){down=0;++g;continue;}
            const pt p={x+(g[0]-'0')*PX,y+(g[1]-'0')*PX};g+=2;
            if(down)add(u,BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS,last,p,0);
            last=p;down=1;
        }
    }
}
static int32_t width(const char *s){int32_t n=0;while(s[n])++n;return n*6-1;}
/* -------------------------------------------------------------- frame --- */
void bg_ui_init(bg_ui *u){
    uint8_t *p=(uint8_t *)u;for(unsigned i=0;i<sizeof *u;++i)p[i]=0;
}
void bg_ui_notice(bg_ui *u,const char *s){u->notice=s;}
void bg_ui_begin(bg_ui *u,const bg_ui_input *in,unsigned ms){
    if(in->model>=BG_ALL_MODELS)return;
    if(ms>100u)ms=100u;
    u->plain=in->plain;u->beat=in->beat;
    if(u->shift!=in->shift){u->shift=in->shift;u->label=in->shift?7:5;u->label_ms=1600;for(unsigned i=0;i<5u;++i)u->room[i]=in->space[i];}
    if(!u->ready||u->model!=in->model){
        u->grown=0;u->flock=0;u->model=in->model;u->label=5;u->label_ms=1600;u->path=u->spin=0;u->lap=0; /* starts in the middle */
        for(unsigned i=0;i<9u;++i)u->year[i]=(uint8_t)(50u+i*7u%5u*20u);
        for(unsigned i=0;i<7u;++i)u->shown[i]=in->dial[i];
        if(!u->ready)for(unsigned i=0;i<4u;++i)u->knob[i]=in->dial[i];
        for(unsigned i=0;i<4u;++i)u->sway[i]=0;
        u->ready=1;
    }
    if(u->label>=5u&&u->label<8u&&u->label_ms>1450u)for(unsigned i=5;i<7u;++i)u->shown[i]=in->dial[i]; /* MODEL just changed what they are */
    for(unsigned i=0;i<7u;++i){
        const int32_t d=in->dial[i]-u->shown[i];
        if(d>600||d<-600){u->shown[i]=in->dial[i];u->label=(uint8_t)(i<5u?i:i+7u);u->label_ms=1300;}
    }
    if(in->shift)for(unsigned i=0;i<5u;++i){
        const int32_t d=in->space[i]-u->room[i];
        if(d>300||d<-300){u->room[i]=in->space[i];u->label=(uint8_t)(i<4u?8u+i:14u);u->label_ms=1300;}
    }
    if(u->notice&&u->label!=6u){u->label=6;u->label_ms=2000;}
    for(unsigned i=0;i<4u;++i){
        const int calm_=rooted(in->model);const int32_t moved=in->knob[i]-in->dial[i],far=in->model==29u?moved/8:calm_?moved/2:moved*3/4,was=u->sway[i]; /* cables, sources and its own life */
        const int32_t to=far-was,n=calm_?20:5;u->sway[i]=was+(to/n?to/n:to);
        const int32_t e=in->dial[i]-(u->knob[i]-was);                     /* and the hand */
        u->knob[i]=(int16_t)lim(u->knob[i]-was+(e/4?e/4:e)+u->sway[i],-32767,32767);
    }
    const int32_t level=in->energy>16384u?16384:in->energy;
    if(level>u->energy+2500)u->hit=16384;
    u->energy+=(level-u->energy)/(level>u->energy?2:8);
    const int32_t strained=(in->shift?0:in->effort)-u->effort;
    if(rooted(in->model)){const int32_t d=(in->shift?0:in->effort/3)-u->effort;u->effort+=d/20?d/20:d;}
    else u->effort+=strained/3?strained/3:strained;
    if(in->model==BG_TRANSVERSE_FLUTE)u->flock+=(lim(u->energy+u->effort/4,0,16384)-u->flock)/24;  /* they take their time */
    const int32_t gone=in->gill-u->gill;u->gill+=gone/2?gone/2:gone;
    u->hit-=u->hit*(int32_t)ms/180;if(u->hit<0)u->hit=0;
    if(in->model==BG_TRANSVERSE_FLUTE&&!in->shift){ /* loudness makes them grow up, MORPH and its cable push them on or hold them back */
        const int32_t aim=lim((u->energy+lim(u->effort,0,32767)/8)*2+(u->energy>600?u->knob[2]/3:0),0,32767),step=(int32_t)lim((int32_t)ms,0,100)*5/2;
        u->grown=(uint16_t)(u->grown+lim(aim-u->grown,-step,step));             /* thirteen seconds for a whole life, either way */
    }
    if(!in->shift&&lifetime[in->model]){
        const unsigned was=u->grown;u->grown=(uint16_t)(was+ms*lifetime[in->model]*(unsigned)(64+u->energy*5/256+u->hit*2/75)/4096u);
        if(in->model==12u&&u->grown<was){for(unsigned i=8;i>0;--i)u->year[i]=u->year[i-1u];u->year[0]=(uint8_t)(u->calm/65);++u->lap;} /* a good year makes a wide ring */
    }
    u->time+=ms;
    for(unsigned i=0;i<5u;++i){const int32_t r=lim(in->ring[i]-40,0,32767);u->ring[i]=(uint8_t)((u->ring[i]+r*100/(r+250)+1)/2);}
    /* Louder playing turns the scene faster, as far as its kind can go. */
    {
        const uint16_t *const pace=bg_tempo[in->shift?BG_ALL_MODELS:in->model];
        u->part+=ms*(pace[0]+(uint32_t)((pace[1]-pace[0])*u->energy)/16384u)/(!in->shift&&in->model==29u?4u:1u); /* a tendril feels about, in minutes rather than beats */
        u->turn+=u->part>>4;u->part&=15u;
        const int32_t more=u->energy-u->calm;u->calm+=more/32?more/32:(more>0)-(more<0); /* a plant swells and sinks in seconds */
    }
    const int still=!in->shift&&slow(in->model);
    const gait *const g=&gaits[u->model];const uint32_t all_round=round_of(g);
    const int sits=in->model==16u&&!in->shift&&u->energy<500&&u->path<all_round/40u; /* in silence the moth comes back to the middle, and rests */
    if(sits)u->spin=0;else u->path+=ms*g->pace*(8u+(uint32_t)u->energy/1600u);
    if(u->path>=all_round){u->path%=all_round;++u->lap;}
    if(u->spin<=REST&&u->spin+ms>REST){ /* it waits until it is well in sight */
        if(u->path<all_round/6u||u->path>all_round/6u*5u)u->spin+=ms;else u->spin=REST;
    }else u->spin=u->spin+ms<REST+SPIN?u->spin+ms:0u;
    if(in->model==16u&&!flies(u))u->path=u->spin=0;       /* an egg, a caterpillar and a pupa go nowhere */
    for(unsigned i=0;i<sizeof u->frame;++i)u->frame[i]=0;
    u->count=u->drawn=u->stage=u->ball=0;
    if(in->surface)for(unsigned i=0;i<81u;++i)u->surface[i]=(int8_t)(rooted(in->model)?(u->surface[i]*7+in->surface[i])/8:in->surface[i]); /* wood and stem do not flap */
    else for(unsigned i=0;i<81u;++i) /* no grid to look at: a quiet standing wave */
        u->surface[i]=(int8_t)(S((int32_t)(i%9u)*8192+(int32_t)u->turn)/256*(C((int32_t)(i/9u)*8192-(int32_t)u->turn*2)/256)/128);
    int32_t k4[4];for(unsigned i=0;i<4u;++i)k4[i]=in->shift?(2*in->space[i]-32767)*100/32767:u->knob[i]*100/32767;
    view v={u,k4[0],k4[1],k4[2],k4[3],
        (still?u->calm:u->energy)*100/16384,still?0:u->hit*100/16384,in->notes>5?5:in->notes,u->turn,u->time,in->shift?0:u->gill*100/32767,{0,0,0,0},in->shift?LUNG:u->model,0,16384,0,0,0};
    look_round(&v);if(v.kind==14u)walk(&v);
    if(!in->shift&&g->axis==3u){const int32_t a=heading(u->model,u->time);v.axis=3;v.c=C(a);v.s=S(a);}
    else if(!in->shift&&g->axis&&u->spin>REST){ /* starts and stops softly */
        const int32_t t=(int32_t)((u->spin-REST)*256u/SPIN),a=t*t*(768-2*t)/65536*256;v.axis=g->axis;v.c=C(a);v.s=S(a);
    }
    if(in->shift){static void (*const homes[5])(const view *)={lung,tree,sea,colony,toadstool};homes[bg_wind_home(u->model)](&v);}else scenes[u->model](&v);
    u->scene=u->count;
    int32_t left=9999,right=-9999,top=9999,low=-9999;
    for(const bg_ui_segment *s=u->line,*const end=s+u->count;s<end;++s)if(s->gap!=APART){
        const int32_t x0=s->x0<s->x1?s->x0:s->x1,x1=s->x0<s->x1?s->x1:s->x0,y2=printed(s)?s->y0:s->y1,y0=s->y0<y2?s->y0:y2,y1=s->y0<y2?y2:s->y0;
        if(x0<left)left=x0;
        if(x1>right)right=x1;
        if(y0<top)top=y0;
        if(y1>low)low=y1;
    }
    if(u->ball){left=lim(left,-9999,2*CX-right);right=lim(right,2*CX-left,9999);} /* the beetle may face the other way */
    u->reach[0]=(int16_t)left;u->reach[1]=(int16_t)right;u->reach[2]=(int16_t)top;u->reach[3]=(int16_t)low;
    if(!u->label_ms)return;
    u->label_ms=(uint16_t)(u->label_ms>ms?u->label_ms-ms:0u);
    if(u->label>=5u&&u->label<8u){
        static const char *const home[5]={"Lungs Air","Tree Wood","Sea Tide","Colony Air","Dream Choir"};
        const char *s=u->label==6u?u->notice:u->label==7u?home[bg_wind_home(u->model)]:bg_wind_info(u->model)->name;
        if(!s)return;
        if(u->label==6u&&!u->label_ms){u->notice=0;u->label=5;}
        text(u,s,(64-width(s)/2)*PX,55*PX);
    }else{
        static const char *const room[5][3]={{"Chest","Tone","Breath"},{"Crown","Light","Leaves"},{"Depth","Light","Current"},{"Dish","Stain","Growth"},{"World","Haze","Sleep"}},*const way[3]={"No slide","Slide","Steps"};
        const unsigned let=u->label==12u||u->label==13u,gliss=u->label==14u; /* what the attenuverter lets in */
        const char *s=gliss?way[in->gliss%3u]:let?u->shift?u->label==12u?"Harm CV":bg_wind_source_name(u->model,2u):bg_wind_source_name(u->model,u->label-12u):u->label==11u?"Mix":u->label>=8u?room[bg_wind_home(u->model)][u->label-8u]:u->label==4u?"Tune":bg_wind_knob_name(u->model,u->label);
        text(u,s,2*PX,55*PX);
        const pt a={68*PX,58*PX},b={124*PX,58*PX},c={96*PX,55*PX},d={96*PX,61*PX};
        const int32_t x=96*PX+(gliss?2*u->room[4]-32767:let?u->shown[u->label-7u]:u->label>=8u?2*u->room[u->label-8u]-32767:u->shown[u->label])*28/2048;
        const unsigned all=BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS;
        add(u,all,a,b,1);add(u,all,c,d,0);
        for(int32_t i=-1;i<2;++i)add(u,all,(pt){x+i*PX,55*PX},(pt){x+i*PX,61*PX},0);
        add(u,all,(pt){96*PX,58*PX},(pt){x,58*PX},0);
    }
}
/* What a dot of a body sends back of the light, 65536 for all of it. k from side to
 * side and h from top to foot, +-256; gx and gy stay with the body, for its texture. */
static int32_t rough(int32_t gx,int32_t gy){uint32_t n=(uint32_t)gx*374761393u+(uint32_t)gy*668265263u;n=(n^n>>13)*1274126177u;return (int32_t)(n>>24)-128;}
#define EDGE() (hh+(k*k>>8)*((65536-hh)>>8))                          /* how near the edge, squared */
static inline int32_t lit(unsigned made,int32_t k,int32_t h,int32_t hh,int32_t gx,int32_t gy){
    if(made==SOIL)return 6000-h*20+rough(gx,gy)*34;
    if(made==GROUND)return 11000+h*34-(k*k>>3)+rough(gx,gy)*36;       /* lit in the middle */
    if(made==WOOD)return 10000+((EDGE()*9>>16)&1)*8000+rough(gx,gy)*24-k*14;
    if(made==GHOST){const int32_t r=EDGE()>>8;return r*r*3/8+2500-(h+k)*18;}
    int32_t y=38400-((hh+k*k)*75>>8)-h*130-k*110;
    if(h+k>40){const int32_t r=EDGE();if(r>44000)y+=(r-44000)*3/4;}   /* what is around it lights its dark side a little */
    if(made<=HOLLOW)return y;
    if(made==FUR)return y+rough(gx,gy)*100;
    if(made==SCALES)return y+(4-((gx+(gy&4))&7))*2300+(2-(gy&3))*2900;
    const int32_t near_=4600-(k+100)*(k+100)-(h+110)*(h+110),glint=near_>0?near_*11:0;
    if(made==WET)return y*9/8-5000+glint;
    if(made==GLASS){const int32_t r=EDGE()>>8;return y/3+r*r*3/8+glint;}
    if(made==RINGED)return y*9/8-3000+glint+(mag((gx&7)-4)-2)*5200;
    return y*5/4-13000+glint*3/2+lim(2600-mag(h-(96-k/5))*70,0,2600)*9; /* CHITIN is polished: the sky, and the ground in it */
}
#undef EDGE
/* A level row of a body: cleared, or printed in greys along it from one side to the
 * other. Only what is on the screen is worked out. */
static void row(uint8_t *frame,unsigned made,int32_t h,int32_t light,int32_t x,int32_t x1,int32_t y,int32_t along,int32_t under){
    if(x>x1){const int32_t q=x;x=x1;x1=q;}
    const int32_t from=lim(x,0,128),to=lim(x1,-1,127),all=x1-x;
    uint8_t *at=&frame[(y>>3)*128+from],*const end=&frame[(y>>3)*128+to];const uint8_t bit=(uint8_t)(1u<<(y&7)),rest=(uint8_t)~bit;
    if(made==ERASE){for(;at<=end;++at)*at&=rest;return;}
    if(made>=SOIL)light=44;                        /* the earth does not mind how loud it is */
    const int32_t side=made==HOLLOW?-1:1,step=all?side*131072/all:0;int32_t q=all?(from-x)*step-side*65536:0,dots[8];
    /* How far a dot is lit, times what the light is: it has to beat the raster. */
    for(int32_t i=0;i<8;++i)dots[i]=(bg_raster(i-along,y-under)<<16)/light; /* it travels along, so it does not crawl */
    const int32_t top=made>=SOIL?25000:INT32_MAX;h*=side;const int32_t hh=h*h; /* the earth is dark: most dots need no sum */
    for(int32_t i=from;at<=end;++i,++at,q+=step){
        const int32_t dot=dots[i&7];
        *at=(uint8_t)(dot<top&&lit(made,q>>8,h,hh,i-along,y-under)>dot?*at|bit:*at&rest);
    }
}
/* From x to x1, and from a row above y to a row below it, dark. */
static void dark(uint8_t *frame,int32_t x,int32_t x1,int32_t y){
    const int32_t from=lim(x,0,128),to=lim(x1,-1,127),page=(y>0?y-1:0)>>3;
    const uint32_t gone=y>0?7u<<((y-1)&7):3u; /* seen from its own page: a shift past 31 is nothing on the module */
    const uint8_t up=(uint8_t)~gone,down=(uint8_t)~(gone>>8);uint8_t *const at=&frame[page*128];
    for(int32_t i=from;i<=to;++i)at[i]&=up;
    if(down!=255u&&page<7)for(int32_t i=from;i<=to;++i)at[128+i]&=down;
}
/* how: 1 is the dark edge only, except close to here, where it grows out of something;
 * 2 is seen in a mirror. */
static int32_t place(int32_t x,int how){return ((how&2?2*CX-x:x)+8)>>4;}
static void stroke(bg_ui *u,const bg_ui_segment *s,int32_t along,int32_t under,int how,const bg_ui_segment *here){
    uint8_t *const frame=u->frame;
    const int32_t light=!u->shift&&slow(u->model)?34+u->calm/740:34+u->energy/740+u->hit/2000;
    int32_t x=place(s->x0,how)+along,y=((s->y0+8)>>4)+under;
    const int32_t x1=place(s->x1,how)+along,y1=printed(s)?y:((s->y1+8)>>4)+under;const int clear=how&1;
    if(s->gap==APART)return;
    if((x<0&&x1<0&&s->gap!=STRIP)||(y<0&&y1<0)||(x>127&&x1>127)||(y>63&&y1>63))return;
    if(s->gap==STRIP){
        const int32_t up=y<y1?y:y1,low=y<y1?y1:y;if(up==low)return;
        for(int32_t r=lim(up,0,63);r<=low&&r<64;++r){
            const int32_t l=x+(x1-x)*(r-y)/(y1-y);row(frame,s->wide<4u?ERASE:ROUND,-50,light,l,l+s->wide,r,along,under); /* a stalk or a pipe is round */
        }
        return;
    }
    if(clear){
        if(s->gap>=ERASE)return;                        /* that hides by itself */
        const int16_t *const b=u->box;                  /* nothing there to clear */
        if(!here&&((x<b[0]&&x1<b[0])||(x>b[1]&&x1>b[1])||(y<b[2]&&y1<b[2])||(y>b[3]&&y1>b[3])))return;
    }
    if(s->gap>=ERASE){if((uint32_t)y<64u)row(frame,s->gap,s->y1,light,x,x1,y,along,under);return;}
    const int32_t hx=here?place(here->x0,how)+along:-999,hy=here?((here->y0+8)>>4)+under:-999;
    if(clear&&y==y1&&(uint32_t)y<64u&&(mag(y-hy)>2||hx<(x<x1?x:x1)-2||hx>(x<x1?x1:x)+2)){dark(frame,(x<x1?x:x1)-1,(x<x1?x1:x)+1,y);return;}
    const int32_t dx=mag(x1-x),dy=-mag(y1-y),sx=x<x1?1:-1,sy=y<y1?1:-1;
    int32_t err=dx+dy;
    for(;;){
        /* Dots sit on a fixed grid, so they do not crawl along the line. */
        const int32_t gx=x-along,gy=y-under;
        if(clear){if((uint32_t)x<128u&&(uint32_t)y<64u&&(mag(x-hx)>2||mag(y-hy)>2))dark(frame,x-1,x+1,y);}
        else if((uint32_t)x<128u&&(uint32_t)y<64u&&(!s->gap||(s->gap==1?!((gx+gy)&1):!((gx+2*gy)&3))))frame[(y>>3)*128+x]|=(uint8_t)(1u<<(y&7));
        if(x==x1&&y==y1)break;
        const int32_t e2=2*err;
        if(e2>=dy){err+=dy;x+=sx;}
        if(e2<=dx){err+=dx;y+=sy;}
    }
}
/* Who goes round has a young one, half a round behind: the very same picture, three
 * eighths the size. The beetle has its ball to look after. */
static int has_young(unsigned model){return gaits[model].pace&&model!=28u;}
static void young(bg_ui *u,const bg_ui_segment *s,int clear){
    const gait *const g=&gaits[u->model];
    const int32_t loop=(int32_t)(round_of(g)/STRIDE),behind=(int32_t)((u->path/STRIDE+(uint32_t)loop/2u)%(uint32_t)loop);
    bg_ui_segment p=*s;
    if(p.gap==1||p.gap==2||p.gap==APART)return;         /* no room for shading */
    if(p.gap==STRIP)p.wide=(uint8_t)(p.wide*3/8);
    const int32_t dx=p.x1-p.x0,dy=p.y1-p.y0;
    if(p.gap<ERASE&&(u->model==8u||u->model==22u)&&dx*dx+dy*dy<(u->model==8u?130*130:90*90)&&u->drawn%3u)return; /* nor for every tooth */
    const int32_t sway=rs(5*PX,(int32_t)(u->time*9u&65535u)),aside=g->across?g->down?0:sway+(u->model&1u?14*PX:-14*PX):sway+38*PX;
    #define SMALL(v,m) ((int16_t)(m+(v-m)*3/8))
    p.x0=SMALL(p.x0,CX);p.x1=SMALL(p.x1,CX);p.y0=SMALL(p.y0,CY);if(!printed(s))p.y1=SMALL(p.y1,CY);
    #undef SMALL
    if(g->across){p.y0=(int16_t)(p.y0+aside);if(!printed(s))p.y1=(int16_t)(p.y1+aside);}else{p.x0=(int16_t)(p.x0+aside);p.x1=(int16_t)(p.x1+aside);}
    for(int32_t at=behind;at>-loop;at-=loop)stroke(u,&p,g->across*at,g->across?g->down*(at*SLANT/ACROSS):g->down*at,clear,0);
}
/* From the back to the front: whoever was in the frame already, the small one, the one
 * that still goes out, the one that comes in, and the words. Each clears its own outline
 * with an edge before it is drawn, if there is anything to clear. */
enum {SMALL_EDGE,SMALL_ONE,OUT_EDGE,GOES_OUT,IN_EDGE,COMES_IN,WORDS,DONE};
/* What part of the screen has something on it already; zero if none has. */
static int taken(bg_ui *u){
    int32_t left=128,right=-1,top=64,low=-1;
    for(int32_t p=0;p<8;++p)for(int32_t x=0;x<128;++x)if(u->frame[p*128+x]){
        if(x<left)left=x;
        if(x>right)right=x;
        if(p*8<top)top=p*8;
        low=p*8+7;
    }
    u->box[0]=(int16_t)(left-1);u->box[1]=(int16_t)(right+1);u->box[2]=(int16_t)(top-1);u->box[3]=(int16_t)(low+1);
    return right>=0;
}
/* The scene as it is, moved so far: is any of it on the screen? */
static int seen(const bg_ui *u,int32_t along,int32_t under){
    const int16_t *const r=u->reach;
    return r[1]+along*PX>=-PX&&r[0]+along*PX<=129*PX&&r[3]+under*PX>=-PX&&r[2]+under*PX<=65*PX;
}
void bg_ui_sign(bg_ui *u){
    static const uint8_t pulse[9]={0,0x40,0x40,0x7e,0x02,0x7e,0x40,0x40,0};
    if(u->shift||!bg_wind_struck(u->model)||(u->label_ms&&u->label!=5u))return;
    for(unsigned i=0;i<9u;++i)u->frame[7u*128u+119u+i]=(uint8_t)(i==4u&&u->beat?0x7e:pulse[i]);
}
int bg_ui_raster(bg_ui *u,unsigned n){
    const gait *const g=&gaits[u->model];
    const int32_t all_round=(int32_t)(round_of(g)/STRIDE),here=u->shift?0:(int32_t)(u->path/STRIDE);
    while(n&&u->stage<DONE){
        const unsigned end=u->stage==WORDS?u->count:u->scene,stage=u->stage;
        if(stage==WORDS?u->drawn<u->scene:!u->drawn){
            if(stage==WORDS){
                u->drawn=u->scene;if(u->shift&&bg_wind_home(u->model)==BG_DREAM)doze(u->frame);
                if(u->drawn<end)for(unsigned i=0;i<128u;++i){u->frame[6u*128u+i]&=0x1fu;u->frame[7u*128u+i]=0;} /* a strip for the label */
            }else if((stage<=SMALL_ONE&&(u->shift||u->plain||!has_young(u->model)))||
                ((stage==OUT_EDGE||stage==GOES_OUT)&&(!here||!seen(u,g->across*(here-all_round),g->across?g->down*((here-all_round)*SLANT/ACROSS):g->down*(here-all_round))))||
                ((stage==IN_EDGE||stage==COMES_IN)&&!seen(u,g->across*here,g->across?g->down*(here*SLANT/ACROSS):g->down*here))||
                ((stage==SMALL_EDGE||stage==OUT_EDGE||stage==IN_EDGE)&&!taken(u))){++u->stage;continue;}
        }
        if(u->drawn>=end){++u->stage;u->drawn=0;continue;}
        --n;
        const bg_ui_segment *s=&u->line[u->drawn++];
        if(stage==WORDS)stroke(u,s,0,0,0,0);
        else if(stage<=SMALL_ONE)young(u,s,stage==SMALL_EDGE);
        else{
            const int32_t at=stage>=IN_EDGE?here:here-all_round,along=g->across*at,under=g->across?g->down*(at*SLANT/ACROSS):g->down*at;
            const int clear=stage==OUT_EDGE||stage==IN_EDGE,alone=u->ball&&!with_ball(u->lap+(stage<IN_EDGE));
            if(alone){ /* no ball, and the other way round */
                if(u->drawn<=u->ball)continue;
            }
            if(s->gap==APART&&!clear)for(const bg_ui_segment *k=s+1;k<&u->line[end]&&k->gap<ERASE;++k)stroke(u,k,along,under,1|alone<<1,s+1);
            stroke(u,s,along,under,clear|alone<<1,0);
        }
    }
    return u->stage<DONE;
}
