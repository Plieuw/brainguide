/* SPDX-License-Identifier: GPL-3.0-only */
#include "vector_display.h"
#include "../core/wind.h"
#define PX 16
#define CX (64*PX)
#define CY (32*PX)
#define TURN 65536
typedef struct {int32_t x,y;} pt;
/* Scene inputs: h, t, m, b are -100..100, e and hit 0..100. */
typedef struct {bg_ui *u;int32_t h,t,m,b,e,hit,n;uint32_t a,time;} view;
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
static int32_t S(int32_t a){return bg_sine_q15((uint32_t)a<<16)/2;}         /* +-16383, 65536 per turn */
static int32_t C(int32_t a){return S(a+16384);}
static int32_t rs(int32_t r,int32_t a){return r*S(a)/16384;}
static int32_t rc(int32_t r,int32_t a){return r*C(a)/16384;}
static void add(bg_ui *u,unsigned limit,pt p,pt q,unsigned gap){
    if(u->count>=limit)return;
    bg_ui_segment *s=&u->line[u->count++];
    s->x0=(int16_t)lim(p.x,-4000,6000);s->y0=(int16_t)lim(p.y,-4000,6000);
    s->x1=(int16_t)lim(q.x,-4000,6000);s->y1=(int16_t)lim(q.y,-4000,6000);s->gap=(uint8_t)gap;
}
/* The whole picture bends with the force of playing: small and still when barely
 * touched, thrown about by a travelling wave when it is too much. */
static pt pulled(const bg_ui *u,pt p){
    const int32_t e=u->effort;
    if(e<0){p.x=CX+(p.x-CX)*(32768+e/3)/32768;p.y=CY+(p.y-CY)*(32768+e/3)/32768;}
    else if(e){
        const int32_t x=lim(p.x-CX,-2000,2000),y=lim(p.y-CY,-2000,2000),push=e/328;
        p.x+=x*push/500+push*S(y*48+(int32_t)u->time*90)/16384;
        p.y+=y*push/700+push*S(x*32-(int32_t)u->time*70)/24000;
    }
    return p;
}
static void line(const view *v,pt p,pt q,unsigned gap){add(v->u,BG_UI_SEGMENTS,pulled(v->u,p),pulled(v->u,q),gap);}
static pt polar(int32_t r,int32_t a){return (pt){CX+rc(r,a),CY+rs(r,a)};}
static void diamond(const view *v,pt p,int32_t r){
    const pt a={p.x,p.y-r},b={p.x+r,p.y},c={p.x,p.y+r},d={p.x-r,p.y};
    line(v,a,b,0);line(v,b,c,0);line(v,c,d,0);line(v,d,a,0);
}
/* Rotate around y then x, perspective. Units: 1/16 pixel at the centre. */
static pt solid(int32_t x,int32_t y,int32_t z,int32_t ya,int32_t xa,int32_t *depth){
    static int32_t oy=-1,ox=-1,cy,sy,cx,sx; /* the camera seldom changes between points */
    if(ya!=oy){oy=ya;cy=C(ya);sy=S(ya);}
    if(xa!=ox){ox=xa;cx=C(xa);sx=S(xa);}
    const int32_t x1=(x*cy+z*sy)/16384,z1=(z*cy-x*sy)/16384;
    const int32_t y1=(y*cx-z1*sx)/16384,z2=(z1*cx+y*sx)/16384;
    const int32_t d=lim(z2+1500,300,4000);
    if(depth)*depth=z2;
    return (pt){CX+x1*1500/d,CY+y1*1500/d};
}
/* ------------------------------------------------------------- scenes --- */
static void flare(const view *v){ /* stars rushing outward */
    const int32_t k=6+(v->h+100)/40,inner=62-v->t*3/10;
    for(int32_t i=0;i<6;++i){
        const int32_t z=(int32_t)((v->a*3u+(uint32_t)i*TURN/6u)&65535u);
        const int32_t r=40+(z>>4)*(z>>4)/(16800-v->e*70),tw=v->m*z/400+(int32_t)v->a/2;
        pt last=polar(r,tw);
        for(int32_t j=1;j<=2*k;++j){
            const int32_t rr=j&1?r*inner/100:r+(v->b*r/260)*((j>>1)&1);
            const pt p=polar(rr,tw+j*TURN/(2*k));
            line(v,last,p,z<20000?1:0);last=p;
        }
    }
}
static void slide(const view *v){ /* a square tunnel that telescopes */
    pt old[4]={{0,0},{0,0},{0,0},{0,0}};
    for(int32_t i=0;i<11;++i){
        const int32_t z=260+i*230-(int32_t)((v->a*4u&65535u)*230u/TURN),r=300000/z+v->hit*2;
        const int32_t cx=CX+rs((v->h*5)*(z-260)/900,(int32_t)v->a*2+i*2500),cy=CY+rs((v->h*2+60)*(z-260)/1200,(int32_t)v->a*3+i*3600);
        const int32_t tw=8192+v->t*i*30+v->b*S((int32_t)v->a*6+i*9000)/500,wide=100+v->m*7/10;
        pt now[4];
        for(int32_t j=0;j<4;++j)now[j]=(pt){cx+rc(r*3/2,tw+j*16384),cy+rs(r*3/2,tw+j*16384)*wide/130};
        for(int32_t j=0;j<4;++j){line(v,now[j],now[(j+1)&3],i>7?1:0);if(i)line(v,old[j],now[j],i>5?2:1);}
        for(int32_t j=0;j<4;++j)old[j]=now[j];
    }
}
static void bloom(const view *v){ /* rose curves breathing in counterpoint */
    const int32_t k=3+(v->h+100)/50;
    for(int32_t s=0;s<2;++s){
        pt last={0,0};const int32_t size=(s?250:400)+v->m+v->e*2,open=30+v->t/4;
        for(int32_t i=0;i<=120;++i){
            const int32_t a=i*TURN/120,w=open*164+C(k*a+(int32_t)v->a*(s?-2:1))*(100-open)/100+S(a*k*3)*lim(v->b,-60,100)/300;
            const pt p=polar(size*w/16384,a+(int32_t)v->a/(s?-2:3));
            if(i)line(v,last,p,s?1:0);
            last=p;
        }
    }
}
static void well(const view *v){ /* a grid falling into a mass */
    static pt g[9][13];
    const int32_t px=rs(260+v->m*2,(int32_t)v->a),pz=rc(200,(int32_t)v->a*2),mass=(200+v->h*3/2+v->e*5+v->hit*2);
    for(int32_t j=0;j<9;++j)for(int32_t i=0;i<13;++i){
        const int32_t x=(i-6)*130,z=(j-4)*150,d=((x-px)*(x-px)+(z-pz)*(z-pz))/(700+v->t*4);
        const int32_t y=-150+mass*100/(60+d)+rs(v->b/2+(v->b<0?-v->b:0),(int32_t)v->a*8+d*90);
        g[j][i]=solid(x,y,z,(int32_t)v->a/5,-5200,0);
    }
    for(int32_t j=0;j<9;++j)for(int32_t i=0;i<13;++i){
        if(i<12)line(v,g[j][i],g[j][i+1],0);
        if(j<8)line(v,g[j][i],g[j+1][i],1);
    }
}
static void helix(const view *v){ /* two strands and their rungs */
    pt last[2]={{0,0},{0,0}};const int32_t twist=1500+v->h*11,r=250+v->e*2+v->b;
    for(int32_t i=0;i<=40;++i){
        const int32_t x=i*56-6*PX,a=i*twist+(int32_t)v->a*3,sw=rs(90+v->m,i*1300-(int32_t)v->a*2);
        const pt p={x,CY+rs(r,a)+sw},q={x,CY+rs(r,a+30000+v->t*110)+sw};
        if(i){line(v,last[0],p,C(a)<0?1:0);line(v,last[1],q,C(a)>0?1:0);}
        if(!(i&1))line(v,p,q,2);
        last[0]=p;last[1]=q;
    }
}
static void aurora(const view *v){ /* curtains of light */
    const int32_t w=900+v->h*6;
    for(int32_t i=0;i<62;++i){
        const int32_t x=i*33+rs(70+v->m/2,i*1700+(int32_t)v->a*2);
        const int32_t top=CY-90+rs(130,i*w+(int32_t)v->a*3)+rs(70+v->t/2,i*w*3-(int32_t)v->a*5);
        const int32_t len=130+(S(i*w*2-(int32_t)v->a*4)+16384)*(120+v->e*4+v->hit*2)/16384+(v->b*((i*37)%17-8))/6;
        line(v,(pt){x,top-len/3},(pt){x+rs(40,(int32_t)v->a*2+i*600),top+len},i%3?(i%3==1?1:2):0);
    }
}
static void lissajous(const view *v){ /* a spatial Lissajous figure */
    const int32_t p=2+(v->h+100)/67,q=3+(v->t+100)/50;pt last={0,0};
    for(int32_t i=0;i<=200;++i){
        const int32_t a=i*TURN/200;int32_t z;
        const int32_t s=520+v->e*2+rs(v->b*2,a*9+(int32_t)v->a*6);
        const pt w=solid(rs(s*5/4,a*p),rs(s*3/4,a*q+(int32_t)v->a*2),rs(300+v->m*2,a*(p+q)),(int32_t)v->a,2500,&z);
        if(i)line(v,last,w,z>260?1:0);
        last=w;
    }
}
static void stream(const view *v){ /* air parting around a sphere */
    const int32_t R=170+v->e+v->hit,cx=CX+v->h*5,cy=CY+rs(40+v->m/2,(int32_t)v->a*2);
    for(int32_t j=0;j<11;++j){
        pt last={0,0};
        for(int32_t i=0;i<=20;++i){
            const int32_t x=i*104-20,y0=(j*2-10)*56+7;
            const int32_t dx=x-cx,rr=(dx*dx+y0*y0)/16+R*R/40;
            int32_t y=y0+(int32_t)((int64_t)y0*(R*R/10)/rr)*(rr<R*R?1:1);
            y=lim(y,-2000,2000);
            if(dx>0)y+=rs((30+v->t/3+v->b/3)*lim(dx,0,700)/300,(dx*60-(int32_t)v->a*12)+(y0>0?0:9000));
            const pt p={x,cy+y};
            if(i)line(v,last,p,((i+j-(int32_t)(v->a>>11))&3)==0?1:0);
            last=p;
        }
    }
    for(int32_t i=0;i<18;++i){const pt p={cx+rc(R*7/10,i*3641),cy+rs(R*7/10,i*3641)},q={cx+rc(R*7/10,(i+1)*3641),cy+rs(R*7/10,(i+1)*3641)};line(v,p,q,0);}
}
static void vortex(const view *v){ /* galaxy arms */
    const int32_t arms=4+(v->h+100)/50;
    for(int32_t k=0;k<arms;++k){
        pt last={CX,CY};
        for(int32_t i=1;i<=26;++i){
            const int32_t r=i*i*(10+v->e/12)/8+i*6,a=k*TURN/arms+i*(1500+v->t*11)-(int32_t)v->a*2+rs(v->m*14,i*5000+(int32_t)v->a*5);
            const int32_t j=(i&1)?v->b*r/260:0;
            const pt p={CX+rc(r+j,a)*3/2,CY+rs(r+j,a)*3/4};
            line(v,last,p,(k&1)?1:0);last=p;
        }
    }
}
static void crystal(const view *v){ /* nested icosahedra that explode */
    static const int8_t vx[12][3]={{-52,85,0},{52,85,0},{-52,-85,0},{52,-85,0},{0,-52,85},{0,52,85},{0,-52,-85},{0,52,-85},{85,0,-52},{85,0,52},{-85,0,-52},{-85,0,52}};
    static const uint8_t ed[30][2]={{0,1},{0,5},{0,7},{0,10},{0,11},{1,5},{1,7},{1,8},{1,9},{2,3},{2,4},{2,6},{2,10},{2,11},{3,4},{3,6},{3,8},{3,9},{4,5},{4,9},{4,11},{5,9},{5,11},{6,7},{6,8},{6,10},{7,8},{7,10},{8,9},{10,11}};
    for(int32_t s=0;s<3;++s){
        pt p[12];int32_t z[12];const int32_t k=s==0?46+v->e/6:s==1?28+v->m/9:12+v->hit/8,ya=(int32_t)v->a*(s&1?-2:1)+v->t*s*90,xa=(int32_t)v->a/2+s*7000;
        for(int32_t i=0;i<12;++i)p[i]=solid(vx[i][0]*k*(100+v->h/2)/1000,vx[i][1]*k*(100-v->h/3)/1000,vx[i][2]*k/10,ya,xa,&z[i]);
        for(int32_t i=0;i<30;++i){
            pt a=p[ed[i][0]],b=p[ed[i][1]];
            const int32_t f=lim(v->b,-60,100),mx=((a.x+b.x)/2-CX)*f/220,my=((a.y+b.y)/2-CY)*f/220;
            a.x+=mx;b.x+=mx;a.y+=my;b.y+=my;
            line(v,a,b,z[ed[i][0]]+z[ed[i][1]]>150?1:0);
        }
    }
}
static void web(const view *v){ /* straight threads, curved envelope */
    const int32_t n=20,arms=3+(v->h+100)/50,size=560+v->e*2;
    for(int32_t k=0;k<arms;++k){
        const int32_t a=(int32_t)v->a+k*TURN/arms,b=a+TURN/arms+v->t*50;
        for(int32_t i=0;i<=n*2/arms+4;++i){
            const int32_t c=n*2/arms+4,p=size*i/c,q=size*(c-i)/c+rs(v->hit*2+v->b/2,i*9000+(int32_t)v->a*20);
            line(v,(pt){CX+rc(p,a)*5/4,CY+rs(p,a)*(100+v->m/4)/110},(pt){CX+rc(q,b)*5/4,CY+rs(q,b)*(100+v->m/4)/110},i&1?1:0);
        }
    }
}
static void knot(const view *v){ /* torus knots */
    static const uint8_t wind[7][2]={{2,3},{3,4},{2,5},{3,5},{4,5},{3,7},{4,7}}; /* coprime */
    const unsigned i0=(unsigned)lim((v->h+100)*7/201+(v->h==0?-1:0),0,6);
    const int32_t p=wind[i0][0],q=wind[i0][1];pt last={0,0};
    for(int32_t i=0;i<=230;++i){
        const int32_t a=i*TURN/230;int32_t z;const int32_t r=400+rc(170+v->t/2+v->e,a*q)+rs(v->b/2,a*23+(int32_t)v->a*9);
        const pt w=solid(rc(r,a*p)*3/2,rs(r,a*p),rs(210+v->m,a*q),(int32_t)v->a,(int32_t)v->a/3+4000,&z);
        if(i)line(v,last,w,z>120?1:0);
        last=w;
    }
}
static void ribbon(const view *v){ /* a twisting band */
    pt o[3]={{0,0},{0,0},{0,0}};const int32_t half=3+(v->h+100)/50;
    for(int32_t i=0;i<=58;++i){
        const int32_t a=i*TURN/58,tw=a*half/2+(int32_t)v->a*2+v->t*60,w=130+v->e*2+v->hit;pt p[3];
        const int32_t R=400+rs(60+v->m/2,a*2+(int32_t)v->a*3);
        for(int32_t k=0;k<3;++k){const int32_t o1=(k-1)*w,r=R+rc(o1,tw);p[k]=solid(rc(r,a)*5/4,rs(o1,tw)+rs(v->b,a*7+(int32_t)v->a*6),rs(r,a),(int32_t)v->a/2,-5000,0);}
        if(i)for(int32_t k=0;k<3;++k)line(v,o[k],p[k],k==1?2:0);
        line(v,p[0],p[2],1);
        for(int32_t k=0;k<3;++k)o[k]=p[k];
    }
}
static void pendulums(const view *v){ /* a pendulum wave seen from the side */
    pt last={0,0};
    for(int32_t i=0;i<21;++i){
        const int32_t len=430+rs(v->h,i*3000)+i*(12+v->m/12),a=(int32_t)(v->time*(uint32_t)(60+i*(3+(v->t+100)/50))/12u);
        const int32_t sw=S(a)*(3300+v->e*45)/16384+v->b*S(a*3)/900,x=CX+(i-10)*88;
        const pt top={x,-20},p={x+rs(len,sw)*2/3,-20+rc(len,sw)*9/5-(len*2/5)};
        line(v,top,p,2);diamond(v,p,22+v->hit/4+(i==10?14:0));
        if(i)line(v,last,p,1);
        last=p;
    }
}
static void mandala(const view *v){ /* mirrored sectors in rotation */
    const int32_t k=6+(v->h+100)/34;
    static const int16_t R[6]={60,150,230,310,390,500};
    for(int32_t s=0;s<k;++s)for(int32_t mirror=-1;mirror<2;mirror+=2){
        const int32_t c=s*TURN/k+(int32_t)v->a;pt last=polar(R[0],c);
        for(int32_t i=1;i<6;++i){
            const int32_t w=(TURN/k)*(i&1?50+v->t/3:8)/100+rs(TURN/k*(20+v->m/5)/100,(int32_t)v->a*4+i*13000);
            const pt p=polar(R[i]+v->e*i/3+((i==3)?v->b*3/2:0)+(i==5?v->hit:0),c+mirror*w);
            line(v,last,p,i&1?0:1);last=p;
        }
    }
}
static void moire(const view *v){ /* two beating fans of lines */
    const int32_t d=70+v->h*6/5+rs(60+v->e,(int32_t)v->a*2),n=44+v->t/10,rot=(int32_t)v->a/2;
    for(int32_t s=-1;s<2;s+=2)for(int32_t i=0;i<n;++i){
        const int32_t a=i*TURN/n+(s<0?-rot:rot)*(100+v->m)/60,r=1300,in=60+v->hit*2+((i&1)?v->b+100:0);
        const pt c={CX+s*d,CY+rs(d/3,(int32_t)v->a*3)};
        line(v,(pt){c.x+rc(in,a),c.y+rs(in,a)},(pt){c.x+rc(r,a),c.y+rs(r,a)},0);
    }
}
static void harmonograph(const view *v){ /* a pen on swinging arms */
    pt last={0,0};const int32_t f=2+(v->h+100)/67,off=v->t*5+(int32_t)(v->a/9u);
    for(int32_t i=0;i<250;++i){
        const int32_t a=i*(2300+f*17),env=16384-i*(38+v->m/6),k=(500+v->e*2)*env/16384;
        const pt p={CX+rs(k,a)+rs(k*2/3,a*f/2+(int32_t)v->a),CY+rs(k*3/5,a*f/2+off+16384)+rc(k*2/5+rs(v->b,(int32_t)v->a*5),a+off)};
        if(i)line(v,last,p,i>170?1:0);
        last=p;
    }
}
static void shock(const view *v){ /* rings over a plain and a column of force */
    for(int32_t i=0;i<7;++i){
        const int32_t z=(int32_t)((v->a*4u+(uint32_t)i*TURN/7u)&65535u),r=z*(900+v->h*3)/TURN,lift=(16384-(z>>2))*(60+v->e*3+v->hit*3)/16384;
        pt last={0,0};
        for(int32_t j=0;j<=22;++j){
            const int32_t a=j*TURN/22,j2=(j&1)?lift*(20+v->b)/120:0;
            const pt p={CX+rc(r,a),CY+230+rs(r,a)/3-lift-j2};
            if(j)line(v,last,p,z>40000?1:0);
            last=p;
        }
    }
    for(int32_t i=0;i<28;++i){
        const int32_t a=i*2341+(int32_t)v->a*6,w=70+v->t*3/5+i*(6+v->t/20),up=14+v->e/12+v->m/8;
        const pt p={CX+rc(w,a),CY+230-i*up},q={CX+rc(w,a+30000),CY+230-i*up};
        line(v,p,q,i&1?1:0);
    }
}
static void water(const view *v){ /* standing waves in a bowl */
    const int32_t n=2+(v->h+100)/40,k2=n*2+1;
    for(int32_t r=1;r<=6;++r){
        pt last={0,0};
        for(int32_t i=0;i<=40;++i){
            const int32_t a=i*TURN/40,am=(20+v->e*2+v->hit)*r/6;
            const int32_t y=rc(am*C((int32_t)v->a*8)/16384,a*n)+rc((am/2+v->t/8)*C((int32_t)v->a*13+r*9000)/16384,a*k2)+rs(16+v->b/10,r*14000-(int32_t)v->a*10);
            const int32_t R=r*(100+v->m/6);
            const pt p=solid(rc(R,a),y-60+r*r*3,rs(R,a),(int32_t)v->a/3,-6500,0);
            if(i)line(v,last,p,r&1?1:0);
            last=p;
        }
    }
}
static void orbits(const view *v){ /* bodies tied by strings of light */
    const int32_t n=6+v->n;pt p[12];
    for(int32_t i=0;i<n&&i<12;++i){
        const int32_t R=(210+i*58)*(100-v->h/3)/100+v->e,a=(int32_t)(v->time*(uint32_t)(900/(i+2)+v->m+110)/14u)+i*17000,inc=i*5200+v->t*70;
        p[i]=solid(rc(R,a)*3/2,rs(rs(R,a),inc),rc(rs(R,a),inc),(int32_t)v->a/4,3000,0);
        diamond(v,p[i],26+v->hit/5+(i==0?12:0));
        pt last={0,0};
        for(int32_t j=0;j<=14;++j){
            const int32_t b=a-j*1800;const pt q=solid(rc(R,b)*3/2,rs(rs(R,b),inc),rc(rs(R,b),inc),(int32_t)v->a/4,3000,0);
            if(j)line(v,last,q,j>8?2:j>4?1:0);
            last=q;
        }
    }
    const int32_t reach=520+v->b*5;
    for(int32_t i=0;i<n&&i<12;++i)for(int32_t j=0;j<i;++j){
        const int32_t dx=p[i].x-p[j].x,dy=p[i].y-p[j].y;
        if((dx<0?-dx:dx)+(dy<0?-dy:dy)<reach)line(v,p[i],p[j],1);
    }
}
/* ------------------------------------------------------- struck solids --- */
/* These show the object itself: heights come straight from its grid. */
static int32_t height(const view *v,int32_t x,int32_t y){return 2*v->u->surface[lim(y,0,8)*9+lim(x,0,8)];}
/* A sheet of 9 x 9 points through any placement. */
typedef pt (*place)(const view *,int32_t x,int32_t y,int32_t h);
static void sheet(const view *v,place at,unsigned across,unsigned along){
    pt g[9][9];
    for(int32_t y=0;y<9;++y)for(int32_t x=0;x<9;++x)g[y][x]=at(v,x-4,y-4,height(v,x,y));
    for(int32_t y=0;y<9;++y)for(int32_t x=0;x<9;++x){
        if(x<8)line(v,g[y][x],g[y][x+1],across);
        if(y<8)line(v,g[y][x],g[y+1][x],along);
    }
}
static void rings(const view *v,int32_t count,int32_t tilt,int32_t lift,int32_t spin,unsigned gap){
    for(int32_t r=1;r<=count;++r){
        pt last={0,0};
        for(int32_t i=0;i<=28;++i){
            const int32_t a=i*TURN/28+spin,x=4+(rc(r*100,a)*4/count+(C(a)>0?50:-50))/100,y=4+(rs(r*100,a)*4/count+(S(a)>0?50:-50))/100;
            const pt p=solid(rc(r*620/count,a),-height(v,x,y)*lift/40,rs(r*620/count,a),0,tilt,0);
            if(i)line(v,last,p,r==count?0:gap);
            last=p;
        }
    }
}
static void kick(const view *v){ /* looking down a pressure tunnel */
    for(int32_t k=0;k<8;++k){
        const int32_t z=(int32_t)((v->a*2u+(uint32_t)k*8192u)&65535u),R=60+(z>>5)*(z>>5)/5200;pt last={0,0};
        for(int32_t i=0;i<=24;++i){
            const int32_t a=i*TURN/24,h=height(v,4+C(a)*3/16384,4+S(a)*3/16384);
            const pt p=polar(R*(130+v->m/2)/130+(h*(3+v->b/40)+v->hit*2)*(65536-z)/65536+rs(R*v->t/500,a*6-(int32_t)v->a*3),a+v->h*z/900);
            if(i)line(v,last,p,z<22000?1:0);
            last=p;
        }
    }
}
static void snare(const view *v){ /* the head, with wires that jump beneath */
    rings(v,4+v->m/40,-6200,60+v->h/3,(int32_t)v->a/4,1);
    for(int32_t i=-4;i<=4;++i){
        pt last={0,0};
        for(int32_t j=0;j<=10;++j){
            const int32_t jump=(S((int32_t)v->a*9+j*21000+i*9000)/170)*(v->e+v->hit+10)*(100+v->b)/12000;
            const pt p=solid((j-5)*116,150+jump+v->t/2,i*(62+v->t/5)+(j-5)*v->t/4,(int32_t)v->a/4,-6200,0);
            if(j)line(v,last,p,0);
            last=p;
        }
    }
}
static pt drumhead(const view *v,int32_t x,int32_t y,int32_t h){
    return solid(x*(130+v->h/4),-h*(60+v->b/3)/30,y*(130+v->h/4),(int32_t)v->a/2+v->t*60,-5600+v->m*14,0);
}
static void tom(const view *v){sheet(v,drumhead,0,0);}
static void tabla(const view *v){ /* a heavy eye in the skin */
    rings(v,7+v->b/40,-9000+v->m*16,90+v->b/2,(int32_t)v->a/3,0);
    for(int32_t i=0;i<14;++i){const int32_t a=i*TURN/14-(int32_t)v->a,r=90+v->e;line(v,polar(r*(120+v->h/2)/200,a),polar(r,a+3000+v->t*30),0);}
}
static void crash(const view *v){ /* a disc that breaks into rays */
    for(int32_t i=0;i<60;++i){
        const int32_t a=i*TURN/60+(int32_t)v->a/3,h=height(v,4+C(a)*4/17000,4+S(a)*4/17000),h2=height(v,4+S(a)*2/16384,4-C(a)*2/16384);
        const int32_t r=120+v->h/2+h2+rs(v->b/2,i*TURN/15),q=r+110+(h<0?-h:h)*(3+v->m/50)+v->hit*3+v->e*2;
        line(v,(pt){CX+rc(r,a)*3/2,CY+rs(r,a)},(pt){CX+rc(q,a+v->t*(40+h/4))*3/2,CY+rs(q,a+v->t*(40+h/4))},i&1?1:0);
    }
}
static void ride(const view *v){ /* a tilted disc with its bell */
    const int32_t lean=-4200-v->m*22-(S((int32_t)v->a*2)*(v->e+20))/1500;
    rings(v,5,lean,70,(int32_t)v->a,1);
    for(int32_t i=0;i<4+(v->b+100)/20;++i)diamond(v,solid(rc(520,i*9973+(int32_t)v->a),0,rs(520,i*9973+(int32_t)v->a),0,lean,0),34);
    pt last={0,0};
    for(int32_t i=0;i<=16;++i){const pt p=solid(rc(150+v->h/2,i*4096),-90-v->hit/2,rs(150+v->h/2,i*4096),0,-4200,0);if(i)line(v,last,p,0);if(!(i&1))line(v,p,solid(0,-170-v->t/2,0,0,-4200,0),0);last=p;}
}
static pt hung(const view *v,int32_t x,int32_t y,int32_t h){
    /* round, seen from the front, breathing towards you */
    const int32_t m=(x<0?-x:x)>(y<0?-y:y)?(x<0?-x:x):(y<0?-y:y),d=x*x+y*y;
    int32_t root=1;while(root*root<d*256)++root;
    const int32_t R=m?m*16*120/root:0;
    return solid(x*R*(110+v->h/4)/100,y*R*(105+v->m/5)/110,-h*(5+v->b/40),S((int32_t)v->a)/5+v->t*40,S((int32_t)v->a*2)/12+v->t*20,0);
}
static void tam(const view *v){sheet(v,hung,1,0);}
static pt flag(const view *v,int32_t x,int32_t y,int32_t h){
    const int32_t wave=rs(60+v->m/2+v->e,x*(6000+v->t*20)-(int32_t)v->a*6);
    return solid(x*215,y*70+wave/2+rs(30,(int32_t)v->a*3+x*4000),wave+h*(6+v->h/30),1500,2600+v->b*12,0);
}
static void steel(const view *v){sheet(v,flag,0,1);}
static void anvil(const view *v){ /* a ringing beam and the sparks from it */
    pt o[4]={{0,0},{0,0},{0,0},{0,0}};
    for(int32_t i=0;i<=20;++i){
        const int32_t x=(i-10)*96,h=v->u->surface[i*4]*(6+v->m/40)/3;pt p[4];
        for(int32_t k=0;k<4;++k)p[k]=solid(x,(k&2?70:-70)-h/2+rs(v->b/2,x*60+(int32_t)v->a*4),((k+1)&2?90:-90)*(110+v->h/2)/100,(int32_t)v->a/3,2600+v->t*45,0);
        for(int32_t k=0;k<4;++k){if(i)line(v,o[k],p[k],0);if(!(i&3)||i==20)line(v,p[k],p[(k+1)&3],1);o[k]=p[k];}
    }
    for(int32_t i=0;i<18;++i){
        const int32_t age=(100-v->hit)*6+i*9,a=i*3641+i*i*900,r=age*(3+i%4)/3;
        if(v->hit>4)line(v,polar(r,a),polar(r+30+v->t/3,a),0);
    }
}
static void coil(const view *v){ /* the spring itself, compressed where it is */
    pt last={0,0};const int32_t turns=9+v->h/16;
    for(int32_t i=0;i<=230;++i){
        const int32_t k=i*80/230,h=v->u->surface[k],a=i*turns*TURN/230+(int32_t)v->a;
        const int32_t x=(i-115)*8+h*(3+v->b/50),r=170+v->m/2+h/2+rs(v->b/3,k*4000);
        const pt p=solid(x,rs(r,a)+rs(40+v->e,k*1600+(int32_t)v->a*2),rc(r,a),2200+v->t*20,1800,0);
        if(i)line(v,last,p,C(a)>5000?1:0);
        last=p;
    }
}
/* The reverb: a room whose echoes recede. h size, t tone, m decay, b mix. */
static void chamber(const view *v){
    const int32_t wide=170+v->h*3/2,count=3+(v->m+100)/14;
    pt old[4]={{0,0},{0,0},{0,0},{0,0}};
    for(int32_t i=0;i<count;++i){
        const int32_t z=(int32_t)((v->a*2u&65535u)/257u),d=150+(i*256-z+256)*(60+v->h/3)/100,r=(int32_t)((int64_t)wide*520/d);
        const int32_t sway=rs(26,(int32_t)v->a+i*5000);pt p[4];
        for(int32_t k=0;k<4;++k)p[k]=(pt){CX+sway+((k+1)&2?-r:r)*9/5,CY+(k&2?r:-r)};
        for(int32_t k=0;k<4;++k){
            line(v,p[k],p[(k+1)&3],i>count*(130+v->t)/260?2:i&1?1:0);
            if(i)line(v,old[k],p[k],1);
            old[k]=p[k];
        }
    }
    for(int32_t i=0;i<(v->b+110)/9;++i){ /* what stays in the air */
        const int32_t a=i*9973+(int32_t)v->a,r=40+(i*137+(int32_t)(v->time/9u))%(480+v->h);
        diamond(v,polar(r,a),12);
    }
}
static void (*const scenes[BG_ALL_MODELS])(const view *)={
    flare,slide,bloom,well,helix,aurora,lissajous,stream,vortex,crystal,
    web,knot,ribbon,pendulums,mandala,moire,harmonograph,shock,water,orbits,
    kick,snare,tom,tabla,crash,ride,tam,steel,anvil,coil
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
    if(u->shift!=in->shift){u->shift=in->shift;u->label=in->shift?7:5;u->label_ms=1600;for(unsigned i=0;i<4u;++i)u->room[i]=in->space[i];}
    if(!u->ready||u->model!=in->model){
        u->model=in->model;u->label=5;u->label_ms=1600;
        for(unsigned i=0;i<7u;++i)u->shown[i]=in->dial[i];
        if(!u->ready)for(unsigned i=0;i<4u;++i)u->knob[i]=in->knob[i];
        u->ready=1;
    }
    for(unsigned i=0;i<7u;++i){
        const int32_t d=in->dial[i]-u->shown[i];
        if(d>600||d<-600){u->shown[i]=in->dial[i];u->label=(uint8_t)(i<5u?i:i+7u);u->label_ms=1300;}
    }
    if(in->shift)for(unsigned i=0;i<4u;++i){
        const int32_t d=in->space[i]-u->room[i];
        if(d>300||d<-300){u->room[i]=in->space[i];u->label=(uint8_t)(8u+i);u->label_ms=1300;}
    }
    if(u->notice&&u->label!=6u){u->label=6;u->label_ms=2000;}
    for(unsigned i=0;i<4u;++i){
        const int32_t e=in->knob[i]-u->knob[i];
        u->knob[i]=(int16_t)(u->knob[i]+(e/4?e/4:e));
    }
    const int32_t level=in->energy>16384u?16384:in->energy;
    if(level>u->energy+2500)u->hit=16384;
    u->energy+=(level-u->energy)/(level>u->energy?2:8);
    const int32_t strained=(in->shift?0:in->effort)-u->effort;
    u->effort+=strained/3?strained/3:strained;
    u->hit-=u->hit*(int32_t)ms/180;if(u->hit<0)u->hit=0;
    u->time+=ms;
    /* Louder playing turns the scene faster. */
    u->turn+=ms*(3u+(uint32_t)u->energy/1600u);
    for(unsigned i=0;i<sizeof u->frame;++i)u->frame[i]=0;
    u->count=u->drawn=0;
    if(in->surface)for(unsigned i=0;i<81u;++i)u->surface[i]=in->surface[i];
    else for(unsigned i=0;i<81u;++i) /* no grid to look at: a quiet standing wave */
        u->surface[i]=(int8_t)(S((int32_t)(i%9u)*8192+(int32_t)u->turn)/256*(C((int32_t)(i/9u)*8192-(int32_t)u->turn*2)/256)/128);
    int32_t k4[4];for(unsigned i=0;i<4u;++i)k4[i]=in->shift?(2*in->space[i]-32767)*100/32767:u->knob[i]*100/32767;
    const view v={u,k4[0],k4[1],k4[2],k4[3],
        u->energy*100/16384,u->hit*100/16384,in->notes>5?5:in->notes,u->turn,u->time};
    if(in->shift)chamber(&v);else scenes[u->model](&v);
    u->scene=u->count;
    if(!u->label_ms)return;
    u->label_ms=(uint16_t)(u->label_ms>ms?u->label_ms-ms:0u);
    if(u->label>=5u&&u->label<8u){
        const char *s=u->label==6u?u->notice:u->label==7u?"Space":bg_wind_info(u->model)->name;
        if(!s)return;
        if(u->label==6u&&!u->label_ms){u->notice=0;u->label=5;}
        text(u,s,(64-width(s)/2)*PX,55*PX);
    }else{
        static const char *const room[4]={"Size","Tone","Decay","Mix"};
        const unsigned let=u->label>=12u; /* what the attenuverter lets in */
        const char *s=let?bg_wind_source_name(u->model,u->label-12u):u->label>=8u?room[u->label-8u]:u->label==4u?"Tune":bg_wind_knob_name(u->model,u->label);
        text(u,s,2*PX,55*PX);
        const pt a={68*PX,58*PX},b={124*PX,58*PX},c={96*PX,55*PX},d={96*PX,61*PX};
        const int32_t x=96*PX+(let?u->shown[u->label-7u]:u->label>=8u?2*u->room[u->label-8u]-32767:u->shown[u->label])*28/2048;
        const unsigned all=BG_UI_SEGMENTS+BG_UI_LABEL_SEGMENTS;
        add(u,all,a,b,1);add(u,all,c,d,0);
        for(int32_t i=-1;i<2;++i)add(u,all,(pt){x+i*PX,55*PX},(pt){x+i*PX,61*PX},0);
        add(u,all,(pt){96*PX,58*PX},(pt){x,58*PX},0);
    }
}
int bg_ui_raster(bg_ui *u,unsigned n){
    while(n--&&u->drawn<u->count){
        if(u->drawn==u->scene)for(unsigned i=0;i<128u;++i){ /* clear a strip for the label */
            u->frame[6u*128u+i]&=0x1fu;u->frame[7u*128u+i]=0;
        }
        const bg_ui_segment *s=&u->line[u->drawn++];
        int32_t x=(s->x0+8)>>4,y=(s->y0+8)>>4;
        const int32_t x1=(s->x1+8)>>4,y1=(s->y1+8)>>4;
        if((x<0&&x1<0)||(y<0&&y1<0)||(x>127&&x1>127)||(y>63&&y1>63))continue;
        const int32_t dx=x1>x?x1-x:x-x1,dy=y1>y?y-y1:y1-y,sx=x<x1?1:-1,sy=y<y1?1:-1;
        int32_t err=dx+dy;
        for(;;){
            /* Dots sit on a fixed grid, so they do not crawl along the line. */
            if((uint32_t)x<128u&&(uint32_t)y<64u&&(!s->gap||(s->gap==1?!((x+y)&1):!((x+2*y)&3))))
                u->frame[(y>>3)*128+x]|=(uint8_t)(1u<<(y&7));
            if(x==x1&&y==y1)break;
            const int32_t e2=2*err;
            if(e2>=dy){err+=dy;x+=sx;}
            if(e2<=dx){err+=dx;y+=sy;}
        }
    }
    return u->drawn<u->count;
}
