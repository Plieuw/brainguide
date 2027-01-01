/* SPDX-License-Identifier: GPL-3.0-only */
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops","no-tree-loop-im","no-move-loop-invariants","no-schedule-insns2") /* room for the sound */
#include "guests.h"
#include "canvas.h"
/* Who comes to have a look at you, in three dimensions: x along the body with the
 * head at -x, y down, z away from you. */
typedef struct {int32_t x,y,z;} solid_;
typedef struct {int32_t x,y,far,c,s;} eye_;       /* where it is, and which way it looks */
static solid_ seen(const eye_ *e,int32_t x,int32_t y,int32_t z){
    const int32_t across=(x*e->c-z*e->s)/16384,deep=(x*e->s+z*e->c)/16384,d=lim(e->far+deep,40,2000);
    return (solid_){e->x+across*100/d,e->y+y*100/d,deep};
}
static void stick(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t z,int32_t x1,int32_t y1,int32_t z1){
    const solid_ a=seen(e,x,y,z),b=seen(e,x1,y1,z1);bg_line(f,a.x,a.y,b.x,b.y);
}
/* A chain of points, on one side or the other. */
static void chain(uint8_t *f,const eye_ *e,const int8_t (*p)[3],int32_t n,int32_t side){
    for(int32_t i=0;i+1<n;++i)stick(f,e,p[i][0],p[i][1],p[i][2]*side,p[i+1][0],p[i+1][1],p[i+1][2]*side);
}
/* The skin of a wing or a fin: it hides what is behind it. */
static void sheet(uint8_t *f,const eye_ *e,const int8_t (*p)[3],int32_t n,int32_t side){
    solid_ q[8];for(int32_t i=0;i<n;++i)q[i]=seen(e,p[i][0],p[i][1],p[i][2]*side);
    for(int32_t y=0;y<64;++y){
        int32_t from=200,to=-200;
        for(int32_t i=0;i+1<n;++i){
            const solid_ a=q[i],b=q[i+1];if((a.y<=y)==(b.y<=y))continue;
            const int32_t x=a.x+(b.x-a.x)*(y-a.y)/(b.y-a.y);if(x<from)from=x;if(x>to)to=x;
        }
        for(int32_t x=lim(from,0,128);x<=to&&x<128;++x)bg_dot(f,x,y,0);
    }
    chain(f,e,p,n,side);
}
/* One slice of a body: white at the edge, grey inside, lit from the left above, and
 * dark around it so that it comes loose from the picture. */
static void bead(uint8_t *f,int32_t x,int32_t y,int32_t w,int32_t h,int part){ /* 0 the dark, 1 the edge, 2 the inside, 3 the same of a slice: lit by its height only, so that slices make one body */
    const int32_t in=part>2?2:part;w=in==2&&w<2?0:w+1-in;h+=1-in;if(w<0||h<0)return;
    const int32_t ww=w*w+w+1,hh=h*h+h+1;
    for(int32_t b=-h;b<=h;++b)for(int32_t a=-w;a<=w;++a){
        const int32_t d=(a*a*64)/ww+(b*b*64)/hh;if(d>64)continue;
        if(part<2)bg_dot(f,x+a,y+b,part);else bg_ink(f,x+a,y+b,part==3?lim(34-b*b*20/hh-b*26/(h+1),2,58):lim(38-d/2-a*20/(w+1)-b*24/(h+1),2,58));
    }
}
/* A body out of rings {x, y, height, width}, what is behind first. It may bend
 * sideways: by so much at the tail, in a wave with this phase. */
static int32_t wag(int32_t x,int32_t bend,int32_t phase){return bend?rs(bend*(x+40)/70,x*500-phase):0;}
static void hull(uint8_t *f,const eye_ *e,const int8_t (*ring)[4],int32_t n,int32_t bend,int32_t phase){
    const int32_t thin=mag(e->s);
    for(int part=0;part<3;++part)for(int32_t i=0;i<(n-1)*12+1;++i){
        const int32_t at=e->s>0?(n-1)*12-i:i,r=at/12<n-1?at/12:n-2,k=at-r*12;
        #define AT(q) (ring[r][q]*12+(ring[r+1][q]-ring[r][q])*k)
        if(part==2&&(!at||at==(n-1)*12))continue;
        const int32_t x=AT(0)/12;const solid_ c=seen(e,x,AT(1)/12,wag(x,bend,phase));const int32_t d=lim(e->far+c.z,40,2000);
        bead(f,c.x,c.y,AT(3)*(thin/64)/256*100/12/d,AT(2)*100/12/d,part==2&&thin<11000?3:part);
        #undef AT
    }
}
/* A ring drawn on it, only where it faces you. */
static void band(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t high,int32_t wide){
    for(int32_t k=0;k<16;++k){
        solid_ q[2];int32_t faces=-(x*e->s)/16384*2;
        for(int32_t h=0;h<2;++h){q[h]=seen(e,x,y+rs(high,(k+h)*4096),rc(wide,(k+h)*4096));faces+=q[h].z;}
        if(faces<=0)bg_line(f,q[0].x,q[0].y,q[1].x,q[1].y);
    }
}
static int32_t root(int32_t n){int32_t r=0;while((r+1)*(r+1)<=n)++r;return r;}
/* A ball, turning: in a clear one the light is at the edge, a firm one has pits. */
static void globe(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t R,int32_t roll,int clear){
    const int32_t n=26;const solid_ m=seen(e,x,y,0);const int32_t d=lim(e->far+m.z,40,2000),r=R*100/d;
    for(int32_t b=-r;b<=r;++b)for(int32_t a=-r;a<=r;++a)if(a*a+b*b<=r*r+r/2){
        const int32_t q=(a*a+b*b)*64/(r*r+1);bg_dot(f,m.x+a,m.y+b,a*a+b*b>(r-1)*(r-1)+(r-1)/2||(clear?q*q/190+2:lim(40-q/2-(a*16+b*22)/(r+1),3,58))>bg_raster(m.x+a,m.y+b));}
    for(int32_t i=0;i<n;++i){ /* evenly over a sphere, like the seeds of a sunflower */
        const int32_t v=(2*i+1-n)*64/n,q=root(4096-v*v),u=rc(q,i*40503),w=rs(q,i*40503);
        const int32_t a=(u*rc(256,roll)-v*rs(256,roll))/256,b=(u*rs(256,roll)+v*rc(256,roll))/256;
        const solid_ in=seen(e,x+a*R/64,y+b*R/64,w*R/64);if(in.z>=m.z)continue;
        bg_dot(f,in.x,in.y,clear);if(i%3==0||!clear){bg_dot(f,in.x+1,in.y,clear);bg_dot(f,in.x+1,in.y+1,clear);}
    }
}
static void grasshopper(uint8_t *f,const eye_ *e,int32_t air,int32_t t){
    static const int8_t ring[6][4]={{-33,-1,4,3},{-27,-2,8,6},{-19,-2,9,7},{-8,-1,9,7},{12,0,6,5},{34,2,1,1}};
    static const int8_t rings[7][4]={{-26,-2,7,5},{-14,-2,8,6},{-6,-1,7,6},{3,0,6,5},{11,0,5,4},{18,1,4,3},{25,1,3,2}};
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1;                  /* what is behind the body first */
        if(pass){hull(f,e,ring,6,0,0);if(e->far<220)for(int32_t i=0;i<7;++i)band(f,e,rings[i][0],rings[i][1],rings[i][2],rings[i][3]);}
        const int8_t kx=(int8_t)(15+air*8/256),ky=(int8_t)(-21+air*22/256),fx=(int8_t)(19+air*32/256),fy=(int8_t)(15-air*4/256);
        const int8_t hind[4][3]={{0,2,6},{kx,ky,12},{fx,fy,14},{(int8_t)(fx+5),(int8_t)(fy+1),14}};chain(f,e,hind,4,s);stick(f,e,2,7,6*s,kx,ky,12*s);
        const int8_t front[3][3]={{-18,5,5},{-24,-1,13},{(int8_t)(-27-air*6/256),(int8_t)(15-air*6/256),16}};chain(f,e,front,3,s);
        const int8_t middle[3][3]={{-9,6,5},{-6,-1,14},{(int8_t)(-3+air*6/256),(int8_t)(15-air*4/256),17}};chain(f,e,middle,3,s);
        const int8_t feeler[3][3]={{-32,-6,3},{-42,(int8_t)(-20+rs(3,t*37)),7},{-55,(int8_t)(-26+rs(5,t*37)),14}};chain(f,e,feeler,3,s);
        if(air>40){ /* the wings, out only in the air, and beating */
            const int32_t up=rs(14,t*700);const int8_t wing[6][3]={{-13,-8,4},{-6,(int8_t)(-16-up),30},{12,(int8_t)(-15-up),36},{26,(int8_t)(-9-up/2),20},{16,-6,5},{-13,-8,4}};
            sheet(f,e,wing,6,s);stick(f,e,-13,-8,4*s,12,-15-up,36*s);stick(f,e,-13,-8,4*s,26,-9-up/2,20*s);
        }else{static const int8_t cover[3][3]={{-14,-9,3},{33,-6,3},{30,1,5}};chain(f,e,cover,3,s);} /* folded away */
        if(pass||mag(e->c)<9000){const solid_ o=seen(e,-29,-4,6*s);bg_disc(f,o.x,o.y,e->far<200?2:1,1);}
    }
}
/* A beetle on the ground (y 0), backwards and head down, pushing its ball with its
 * hind legs. */
static void beetle(uint8_t *f,const eye_ *e,int32_t t,int ball){
    static const int8_t b[6][4]={{-25,-4,3,5},{-18,-7,6,9},{-10,-10,8,12},{2,-14,10,14},{13,-18,9,12},{21,-20,2,4}};
    const int32_t roll=t*22;
    if(ball&&e->s>0)globe(f,e,43,-16,16,roll,0);
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1,g=rs(4,t*150+(s>0?0:32768)),up=lim(rc(4,t*150+(s>0?0:32768)),0,4);
        if(pass){
            hull(f,e,b,6,0,0);band(f,e,-9,b[2][1],8,12);band(f,e,-18,b[1][1],6,9);
            for(int32_t i=2;i<5;++i)stick(f,e,b[i][0],b[i][1]-b[i][2],0,b[i+1][0],b[i+1][1]-b[i+1][2],0); /* where the wing cases meet */
            stick(f,e,-23,-6,0,-29,-14,0);
        }
        const int8_t front[3][3]={{-14,(int8_t)(b[1][1]+3),8},{-20,-9,17},{(int8_t)(-24+g),(int8_t)-up,20}};chain(f,e,front,3,s);
        const int8_t middle[3][3]={{-3,-6,11},{-5,-13,21},{(int8_t)(-6-g),(int8_t)(up-4),25}};chain(f,e,middle,3,s);
        const int8_t hind[3][3]={{12,-13,9},{21,(int8_t)(ball?-27:-20),16},{(int8_t)(31+g/2),(int8_t)(ball?-27+g:-up),(int8_t)(ball?8:18)}};chain(f,e,hind,3,s);
        if(pass&&e->far<200){const solid_ o=seen(e,-23,b[0][1]-2,5*s);bg_disc(f,o.x,o.y,1,1);}
    }
    if(ball&&e->s<=0)globe(f,e,43,-16,16,roll,0);
}
/* It lands beside the plant, behind it, and from there leaps to the front. */
static void leaps(uint8_t *f,int32_t t,int front){
    static const int16_t stop[4][3]={{-330,720,19600},{-135,270,19600},{4,108,21500},{230,96,31000}}; /* across, how far, which way */
    static const int16_t when[3][2]={{0,1300},{1900,3000},{6200,7600}};
    if(t>=7600||(t>=1900)!=(front!=0))return;
    const int32_t leg=t<1900?0:t<6200?1:2,k=ease(t,when[leg][0],when[leg][1]),flat=lim((t-when[leg][0])*256/(when[leg][1]-when[leg][0]),0,256);
    const int32_t far=stop[leg][1]+(stop[leg+1][1]-stop[leg][1])*flat/256,x=stop[leg][0]+(stop[leg+1][0]-stop[leg][0])*flat/256,arc=flat*(256-flat)/64;
    const int32_t turn=leg==0?19600:leg==1?19600+(21500-19600)*k/256+ease(t,3300,5900)*(65536+9500)/256:31000;
    const eye_ e={64+x*100/far,28+20*100/far-arc*(leg==2?6:9)/100*100/far*(far>200?2:1),far,rc(16384,turn),rs(16384,turn)};
    grasshopper(f,&e,lim(arc,0,256),t);
}
/* ----------------------------------------------------- everybody else --- */
/* Whoever has a head, a body of rings and something on both sides. */
enum {WALKS,SWIMS,FLIES};
enum {BANDS=1,EYES=2,FEELERS=4,TAIL=8,WINGS=16,OARS=32,SPOTS=64,HUMPS=128,HIND=256,HORNS=512,FINS=1024};
typedef struct {const int8_t (*ring)[4];uint8_t n,way;uint16_t has;uint8_t legs,reach,bend;} kin;
static const int8_t fish[6][4]={{-32,0,2,1},{-25,0,6,4},{-12,-1,10,6},{3,-1,9,5},{18,0,4,3},{28,0,2,1}},
 woodlouse[5][4]={{-24,-6,4,7},{-15,-8,8,12},{0,-9,9,14},{15,-8,8,12},{25,-5,3,6}},
 fly[5][4]={{-23,-12,6,8},{-14,-13,6,6},{-5,-14,8,8},{9,-12,9,9},{24,-9,3,3}},
 bark[4][4]={{-22,-9,6,8},{-12,-10,8,9},{10,-10,8,9},{21,-9,6,7}},
 dome[5][4]={{-22,-6,4,5},{-15,-8,7,9},{-3,-11,11,14},{9,-9,9,12},{18,-5,4,6}},
 copepod[6][4]={{-26,0,3,3},{-17,0,8,7},{-4,0,9,8},{7,0,5,4},{18,0,2,2},{27,0,1,1}},
 barrel[5][4]={{-27,0,2,2},{-19,0,5,5},{-15,0,13,13},{8,0,14,14},{21,0,8,8}},
 aphid[4][4]={{-20,-8,4,5},{-9,-10,7,8},{7,-13,11,12},{20,-12,4,4}},
 soft[7][4]={{-33,-5,4,4},{-24,-5,5,5},{-13,-5,5,5},{-2,-5,5,5},{9,-5,5,5},{20,-5,5,5},{31,-5,3,3}},
 mite[4][4]={{-15,-9,3,4},{-6,-12,9,10},{6,-13,11,12},{15,-11,6,7}},
 foot[4][4]={{-31,-8,4,4},{-19,-4,4,5},{4,-3,3,6},{32,-1,1,2}};
enum {FISH,WOODLOUSE,FLY,BARK,LADYBIRD,COPEPOD,DIDINIUM,APHID,WORM,CATERPILLAR,MITE,BEE,SNAIL,KINS,VOLVOX=KINS,POLLEN,BLOOD,STAR,CHROMOSOME,BEETLE,HOPPER,NOBODY};
static const kin kins[KINS]={
 {fish,6,SWIMS,EYES|TAIL|FINS,0,0,9},{woodlouse,5,WALKS,BANDS|FEELERS,7,18,0},{fly,5,FLIES,EYES|WINGS,3,20,0},{bark,4,WALKS,BANDS|FEELERS|EYES,3,16,0},
 {dome,5,WALKS,SPOTS|FEELERS|EYES,3,17,0},{copepod,6,SWIMS,OARS|TAIL,0,0,0},{barrel,5,SWIMS,HUMPS,0,0,0},{aphid,4,WALKS,FEELERS|EYES|HORNS,3,19,0},
 {soft,7,WALKS,BANDS,0,0,0},{soft,7,WALKS,BANDS|EYES|HUMPS,6,7,0},{mite,4,WALKS,0,4,22,0},{fly,5,FLIES,BANDS|WINGS|HIND|FEELERS|EYES,3,17,0},{foot,4,WALKS,FEELERS,0,0,0}};
/* Who lives there, or passes by: in the same pond or sea, on the same plant, in the same body. */
static const uint8_t lives[30][3]={
 {VOLVOX,DIDINIUM,COPEPOD},{WOODLOUSE,MITE,SNAIL},{COPEPOD,FISH,COPEPOD},{FISH,COPEPOD,FISH},{COPEPOD,VOLVOX,DIDINIUM},
 {APHID,LADYBIRD,BARK},{DIDINIUM,VOLVOX,COPEPOD},{NOBODY,NOBODY,NOBODY},{FISH,COPEPOD,FISH},{POLLEN,FLY,FISH},
 {FLY,SNAIL,APHID},{STAR,BLOOD,STAR},{BARK,LADYBIRD,WOODLOUSE},{WORM,MITE,WOODLOUSE},{WOODLOUSE,MITE,WORM},
 {FISH,FLY,FISH},{CATERPILLAR,BEE,FLY},{VOLVOX,DIDINIUM,COPEPOD},{CHROMOSOME,CHROMOSOME,CHROMOSOME},{FLY,MITE,WORM},
 {BLOOD,BLOOD,BLOOD},{COPEPOD,FISH,COPEPOD},{SNAIL,BEETLE,FLY},{FLY,BEE,FLY},{HOPPER,BEE,LADYBIRD},
 {SNAIL,BEETLE,FLY},{BEE,LADYBIRD,BEE},{FISH,COPEPOD,FISH},{BEETLE,WOODLOUSE,BEETLE},{LADYBIRD,APHID,BEE}};
static void creature(uint8_t *f,const eye_ *e,const kin *k,int32_t t){
    const int8_t (*const r)[4]=k->ring;const int32_t near_=e->far<200,head=r[0][0],top=r[0][1]-r[0][2],phase=t*90;
    int8_t body[7][4];for(int32_t i=0;i<k->n;++i)for(int32_t q=0;q<4;++q)body[i][q]=r[i][q];
    const int worm=k->ring==soft,crawls=worm&&(k->has&HUMPS);
    if(crawls)for(int32_t i=0;i<k->n;++i)body[i][1]=(int8_t)(body[i][1]-lim(rs(9,t*70-i*11000),0,9));
    else if(worm)for(int32_t i=0;i<k->n;++i){const int32_t w=t*40-i*13000;body[i][1]=(int8_t)(body[i][1]-2-rs(3,w/2));body[i][2]=body[i][3]=(int8_t)(body[i][2]+rs(2,w));} /* a squeeze runs along it */
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1;                  /* what is behind the body first */
        if(pass){
            hull(f,e,(const int8_t (*)[4])body,k->n,k->bend,phase);
            if((k->has&BANDS)&&near_)for(int32_t i=1;i+1<k->n;++i)for(int32_t q=0;q<2;++q){
                const int32_t h=q*3;if(k->bend)continue;
                band(f,e,(body[i][0]*(6-h)+body[i+1][0]*h)/6,(body[i][1]*(6-h)+body[i+1][1]*h)/6,(body[i][2]*(6-h)+body[i+1][2]*h)/6,(body[i][3]*(6-h)+body[i+1][3]*h)/6);
            }
            if(k->ring==foot){ /* its house, with the way in going round */
                const solid_ m=seen(e,8,-18,0);const int32_t d=lim(e->far,40,2000),R=1500/d;for(int part=0;part<3;++part)bead(f,m.x,m.y,R*(14+mag(e->c)/4096)/18,R,part);
                for(int32_t i=0;i<22;++i){const int32_t a=i*6200,q=14-i*6/10;stick(f,e,8+rc(q,a),-18+rs(q,a),(-3-i/4)*(e->c>0?1:-1),8+rc(q-1,a+6200),-18+rs(q-1,a+6200),(-3-i/4)*(e->c>0?1:-1));}
            }
        }
        for(int32_t i=0;i<k->legs;++i){ /* three and three, by turns */
            const int32_t x=body[0][0]+7+i*(k->legs>3?body[k->n-1][0]-body[0][0]-12:18)/(k->legs-1),g=rs(4,t*150+(i&1)*32768+(s>0?0:32768)),up=lim(rc(4,t*150+(i&1)*32768+(s>0?0:32768)),0,4),hang=k->way==FLIES;
            const int8_t leg[3][3]={{(int8_t)x,-6,6},{(int8_t)(x+(i*2-k->legs+1)*(k->legs>3?1:2)),(int8_t)(hang?-1:-10),(int8_t)(k->reach*2/3)},{(int8_t)(x+(i*2-k->legs+1)*(k->legs>3?1:3)+(hang?3:g)),(int8_t)(hang?7:-up),(int8_t)k->reach}};chain(f,e,leg,3,s);
        }
        if(k->has&FEELERS)stick(f,e,head,top,2*s,head-11,top-9+rs(2,t*60),6*s);
        if((k->has&EYES)&&(pass||mag(e->c)<9000)){const solid_ o=seen(e,head+3,r[0][1]-2,(r[1][3]*2/3+1)*s);bg_disc(f,o.x,o.y,k->ring==fly&&near_?3:1,k->ring==fly);if(near_)bg_dot(f,o.x,o.y,k->ring==fly);}
        if(k->has&WINGS){const int32_t up=rs(13,t*900);const int8_t w[5][3]={{-6,-20,3},{2,(int8_t)(-24-up),24},{17,(int8_t)(-22-up),30},{18,(int8_t)(-20-up/2),14},{-6,-20,3}};sheet(f,e,w,5,s);stick(f,e,-6,-20,3*s,17,-22-up,30*s);}
        if(k->has&OARS){const int32_t row_=lim(rs(26,t*60),-8,26);const int8_t w[4][3]={{-20,-3,5},{(int8_t)(-20+row_/3),-9,17},{(int8_t)(-14+row_),-10,30},{(int8_t)(-6+row_),-8,40}};chain(f,e,w,4,s);}
        if(k->has&HIND)stick(f,e,0,-19,3*s,22,-16-rs(9,t*900),20*s);       /* a bee has four wings, a fly two */
        if(k->has&HORNS)stick(f,e,12,-23,5*s,20,-32,7*s);                 /* where an aphid keeps its alarm */
        if(k->has&FINS){const int8_t w[4][3]={{-12,3,5},{-3,(int8_t)(9+rs(2,t*70)),15},{-4,4,5},{-12,3,5}};sheet(f,e,w,4,s);}
        if((k->has&SPOTS)&&(pass||mag(e->c)<9000))for(int32_t i=0;i<3;++i){const solid_ o=seen(e,-8+i*9,-15+i%2*4,(i%2?12:9)*s);if(near_)bg_disc(f,o.x,o.y,1,1);}
        if(k->has&TAIL){const int32_t z=wag(38,k->bend,phase);stick(f,e,27,0,wag(27,k->bend,phase),40,8*s,z+(k->bend?0:4*s));if(k->bend)stick(f,e,40,8*s,z,35,0,wag(35,k->bend,phase));}
    }
    if(k->ring==copepod){const solid_ o=seen(e,-25,-3,0);bg_disc(f,o.x,o.y,1,1);} /* one eye, in the middle */
    if(k->ring==fish){static const int8_t fin[5][3]={{-10,-11,0},{4,-18,0},{9,-8,0},{0,-9,0},{-10,-11,0}};sheet(f,e,fin,5,1);}
    if(k->ring==barrel)for(int32_t b=0;b<2;++b)for(int32_t i=0;i<16;++i){ /* two belts of cilia */
        const int32_t a=i*4096+t*30,x=b?8:-14,R=14;if(rc(R,a)*e->c/16384+(x*e->s)/16384>3)continue;
        const int32_t l=5+rs(2,t*160+i*9000);stick(f,e,x,rs(R,a),rc(R,a),x+l,rs(R+l,a),rc(R+l,a));
    }
}
/* A tube through points, thick as the fourth number says, the far end first. */
static void tube(uint8_t *f,const eye_ *e,const int8_t (*p)[4],int32_t n){
    for(int part=0;part<3;++part)for(int32_t far=1;far>=-1;--far)for(int32_t i=0;i<(n-1)*6+1;++i){
        const int32_t r=i/6<n-1?i/6:n-2,k=i-r*6;
        #define AT(q) ((p[r][q]*6+(p[r+1][q]-p[r][q])*k)/6)
        const solid_ c=seen(e,AT(0),AT(1),AT(2));if(part==2&&(c.z>5?1:c.z<-5?-1:0)!=far)continue;
        const int32_t w=AT(3)*100/lim(e->far+c.z,40,2000);bead(f,c.x,c.y,w,w,part);if(part<2&&far<1)break;
        #undef AT
    }
}
/* What has no head: it only turns over and over. */
static void thing(uint8_t *f,const eye_ *e,unsigned who,int32_t t){
    if(who==VOLVOX){globe(f,e,0,0,30,t*8,1);for(int32_t i=0;i<4;++i){const solid_ o=seen(e,rc(13,t*8+i*16384),rs(13,t*8+i*16384),i*4-6);const int32_t r=600/e->far;for(int part=0;part<3;++part)bead(f,o.x,o.y,r,r,part);}}
    else if(who==POLLEN){ /* breathed in: spines all round */
        globe(f,e,0,0,17,t*8,0);
        for(int32_t i=0;i<26;++i){const int32_t v=(2*i-25)*64/26,q=root(4096-v*v),x=rc(q,i*40503+t*6),z=rs(q,i*40503+t*6);stick(f,e,x*17/64,v*17/64,z*17/64,x*25/64,v*25/64,z*25/64);}
    }else if(who==BLOOD)for(int32_t i=2;i>=0;--i){ /* a coin with a dent */
        const int32_t tip=t*(9+i*3)+i*21000,x=i==1?-34:i==2?30:0,y=i==1?-9:i==2?11:0,R=i?13:19;const solid_ m=seen(e,x,y,i*12);const int32_t d=lim(e->far+m.z,40,2000);
        const int32_t h=R*100/d,w=h*(5+mag(C(tip))*11/16384)/16;for(int part=0;part<3;++part)bead(f,m.x,m.y,w,h,part);
        if(w*3>h)for(int32_t b=-h/2;b<=h/2;++b)for(int32_t a=-w/2;a<=w/2;++a)if(a*a*h*h+b*b*w*w<=w*w*h*h/4)bg_ink(f,m.x+a,m.y+b,lim(8+a*20/(w+1)+b*24/(h+1),0,40));
    }
    else if(who==STAR){ /* it feeds the nerves */
        for(int32_t i=0;i<9;++i){const int32_t v=(2*i-8)*7,q=v<0?64+v/3:64-v/3,a=i*25033,x=rc(q,a)/2,z=rs(q,a)/2,y=v/2;
            stick(f,e,0,0,0,x/2,y/2+2,z/2);stick(f,e,x/2,y/2+2,z/2,x,y,z);stick(f,e,x/2,y/2+2,z/2,x*3/4+6,y-7,z*3/4);stick(f,e,x*3/4,y*3/4,z*3/4,x-4,y+8,z);}
        static const int8_t core[2][4]={{-3,0,0,10},{3,1,0,10}};tube(f,e,core,2);
    }else{
        static const int8_t one[5][4]={{-17,-27,5,6},{-9,-13,2,6},{-3,0,0,4},{-10,13,-3,6},{-18,25,-6,6}},two[5][4]={{17,-26,-5,6},{9,-13,-2,6},{3,0,0,4},{10,13,3,6},{17,26,6,6}};
        tube(f,e,e->s>0?one:two,5);tube(f,e,e->s>0?two:one,5);
    }
}
/* Past you once: small and far away, behind whoever lives here, or large and in front.
 * So it never goes through anybody. way: 1 to the right, -1 to the left. */
static void round_you(uint8_t *f,unsigned who,int32_t pass,int front,int way,int32_t high){
    const int32_t takes=front?8500:7000;if(pass<0||pass>=takes)return;
    const int32_t part=pass*1024/takes,far=front?116:250,x=way*(part-512)*120/512*far/100,t=pass+high*97;const int ball=high&1;
    const int32_t look=rs(9000,part*64)+(way<0?0:32768); /* it has a look at you as it passes */
    if(who>=KINS&&who!=BEETLE){
        const int32_t tip=t*9;const eye_ e={64+x*100/far,30+high/2+rs(4,t*17),far+20,C(tip),S(tip)};thing(f,&e,who,t);
    }else if(who==BEETLE){ /* who rolls a ball goes tail first */
        const int32_t b=look+(ball?32768:0);const eye_ e={64+x*100/far,28+31*100/far,far,C(b),-S(b)};beetle(f,&e,t,ball);
    }else{
        const kin *const k=&kins[who];const int32_t b=look+rs(1500,t*30),low=k->way==WALKS?31:high+rs(6,t*(k->way==FLIES?60:21));
        const eye_ e={64+x*100/far,28+low*100/far,far,C(b),-S(b)};creature(f,&e,k,k->has&OARS?t*2:t);
    }
}
void bg_guests_pass(uint8_t f[1024],unsigned model,unsigned luck,int32_t t,uint8_t *work){
    if(model>=30u||t<0||t>=8500)return;
    const unsigned who=lives[model][(luck>>2)%3u];const int front=luck&1u,way=luck&2u?1:-1;const int32_t high=(int32_t)(luck>>4&15u)-8;
    if(who==NOBODY||(who!=HOPPER&&front!=(work!=0)))return;    /* only the grasshopper does both: it leaps from behind to the front */
    if(!work){if(who==HOPPER)leaps(f,t,0);else round_you(f,who,t,0,way,high);return;}
    /* On a sheet of its own first, which then goes on top with a dark edge round it. */
    uint8_t *const sheet_=work,*const cover=work+1024;
    for(unsigned i=0;i<1024u;++i)sheet_[i]=cover[i]=0;
    bg_cover=cover;if(who==HOPPER)leaps(sheet_,t,1);else round_you(sheet_,who,t,1,way,high);bg_cover=0;
    for(unsigned i=0;i<1024u;++i){
        unsigned hidden=0;
        for(unsigned k=i&127u?i-1u:i;k<=((i&127u)<127u?i+1u:i);++k)
            hidden|=cover[k]|(unsigned)cover[k]<<1|(unsigned)cover[k]>>1|(k>=128u?(unsigned)cover[k-128u]>>7:0u)|(k<896u?(unsigned)cover[k+128u]<<7:0u);
        f[i]=(uint8_t)((f[i]&~hidden)|sheet_[i]);
    }
}
/* Once in a minute and a half, but nobody knows when, who, from which side, or whether
 * it is behind or in front. */
void bg_guests_draw(uint8_t f[1024],unsigned model,uint32_t ms,uint8_t *work){
    uint32_t luck=(ms/90000u*32u+model+1u)*2654435761u;luck^=luck>>15;luck*=2246822519u;luck^=luck>>13;
    bg_guests_pass(f,model,luck>>16,(int32_t)(ms%90000u)-4000-(int32_t)(luck&65535u)*77/64,work);
}
