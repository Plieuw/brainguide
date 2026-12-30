/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef __arm__
#pragma GCC optimize("Os")
#endif
#include "splash.h"
#include "../core/sine.h"
/* The programme, in milliseconds. */
enum {BUG=1500,RUN=2500,BACK=4200,BURST=5000,MARCH=4900,HOME=7000,TOSS=7150,BEE=8100,PARTY=8500,LEAVE=14600,LATE=15100,IRIS=17300,DARK=18000,OVER=18200};
#define ROUND 164    /* pixels from one side to the other, and out of sight */
typedef const char *const picture;
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
static int32_t mag(int32_t v){return v<0?-v:v;}
/* r times the sine of a, 65536 to the turn. */
static int32_t rs(int32_t r,int32_t a){return r*(bg_sine_q15((uint32_t)a<<16)/2)/16384;}
static int32_t rc(int32_t r,int32_t a){return rs(r,a+16384);}
static uint32_t dice(uint32_t n){n=(n^61u)*2654435761u;n^=n>>15;n*=0x85ebca6bu;return n^(n>>13);}
/* 0 to 256 between two moments, soft at both ends. */
static int32_t ease(int32_t t,int32_t from,int32_t to){
    const int32_t x=lim((t-from)*256/(to-from),0,256);
    return x*x*(768-2*x)/65536;
}
static void dot(uint8_t *f,int32_t x,int32_t y,int on){
    if((uint32_t)x>127u||(uint32_t)y>63u)return;
    uint8_t *const at=&f[(y>>3)*128+x];const uint8_t bit=(uint8_t)(1u<<(y&7));
    *at=on?(uint8_t)(*at|bit):(uint8_t)(*at&~bit);
}
static void line(uint8_t *f,int32_t x,int32_t y,int32_t x1,int32_t y1){
    const int32_t dx=mag(x1-x),dy=mag(y1-y),n=dx>dy?dx:dy;
    if(!n)dot(f,x,y,1);
    else for(int32_t i=0;i<=n;++i)dot(f,x+((x1-x)*i*2+(x1<x?-n:n))/(2*n),y+((y1-y)*i*2+(y1<y?-n:n))/(2*n),1);
}
/* Draws with a dark rim, so that whoever stands in front hides what is behind.
 * '#' light, 'o' dark, anything else shows what was there. */
static void art(uint8_t *f,int32_t x,int32_t y,picture *rows,int32_t h,int turned){ /* 1: looks right, 2: upside down */
    int32_t w=0;while(rows[0][w])++w;
    for(int32_t pass=0;pass<2;++pass)for(int32_t j=0;j<h;++j)for(int32_t i=0;i<w;++i){
        const char c=rows[turned&2?h-1-j:j][turned&1?w-1-i:i];
        if(pass){if(c=='#')dot(f,x+i,y+j,1);else if(c=='o')dot(f,x+i,y+j,0);}
        else if(c=='#')for(int32_t k=0;k<9;++k)dot(f,x+i+k%3-1,y+j+k/3-1,0);
    }
}
/* Now and then who flies or jumps turns round once, about an upright axis (who walks does not): a soft start, a
 * soft end, and the feet stay where they are. 0 while it looks where it goes. */
static int32_t pirouette(int32_t t,int32_t every,int32_t takes){
    const int32_t in=t%every;return t<0||in>=takes?0:ease(in,0,takes)*256;
}
static void spun(uint8_t *f,int32_t x,int32_t y,picture *rows,int32_t h,int turned,int32_t a){
    if(!(a&65535)){art(f,x,y,rows,h,turned);return;}
    int32_t w=0;while(rows[0][w])++w;
    int32_t c=rc(1024,a);const int32_t s=rs(1024,a);if(mag(c)<110)c=c<0?-110:110; /* never thinner than a leaf */
    const int32_t half=w*mag(c)/2048+1;
    for(int32_t pass=0;pass<2;++pass)for(int32_t i=-half;i<=half;++i){
        const int32_t from=i*2048/c+w,col=from>>1;if(from<0||col>=w)continue;
        const int32_t near=256+(from-w)*s/80;              /* what comes forward grows */
        for(int32_t j=0;j<h*near/256;++j){
            const int32_t row=h-1-j*256/near;if(row<0)break;
            const char p=rows[turned&2?h-1-row:row][turned&1?w-1-col:col];
            const int32_t to=turned&2?y+j:y+h-1-j,px=x+w/2+i;
            if(pass){if(p=='#')dot(f,px,to,1);else if(p=='o')dot(f,px,to,0);}
            else if(p=='#')for(int32_t k=0;k<9;++k)dot(f,px+k%3-1,to+k/3-1,0);
        }
    }
}
#define SPUN(f,x,y,p,turned,a) spun(f,x,y,p,(int32_t)(sizeof(p)/sizeof((p)[0])),turned,a)
#define ART(f,x,y,p,turned) art(f,x,y,p,(int32_t)(sizeof(p)/sizeof((p)[0])),turned)
static void disc(uint8_t *f,int32_t x,int32_t y,int32_t r,int fill){
    for(int32_t j=-r;j<=r;++j)for(int32_t i=-r;i<=r;++i){
        const int32_t d=i*i+j*j;
        if(d<=r*r+r/2+(r<3))dot(f,x+i,y+j,fill||d>(r-1)*(r-1)+(r-1)/2+(r<4));
    }
}
/* ------------------------------------------------------------ the cast --- */
static picture ant[2][7]={
 {"#..#......",".#.#......","###....##.","#o#.#.####","###.######","..###.###.",".#..#.#..#"},
 {"..#.......",".#.#......","###....##.","#o#.#.####","###.######","..###.###.","..#.#..#.."}};
static picture bee[2][12]={
 {".....###..###..","....#...##...#.","....#...##...#.",".....#..#...#..","#.#...#.#..#...",".#.############","..##o##oo##oo#.",".#####o##oo##o#",".######oo##oo##","..#####oo##oo#.","....#o####o##..","....#..#...#..."},
 {"...............","...............","...............","...............","#.#....####....",".#.###########.","..##o##oo##oo#.",".#####o##oo##o#",".####.###.##oo#","..##.#...#..##.","....#...#...#..",".....###.###..."}};
static picture butterfly[3][11]={
 {"###.#...#.###","#..##...##..#","#.#.##.##.#.#","#...o###o...#",".#.#.###.#.#.","..####o####..",".#.#.###.#.#.","#..o##.##o..#","#.#.#...#.#.#",".#.#.....#.#.","..#.......#.."},
 {"..##.#.#.##..","..#.##.##.#..","..#.#####.#..","..#..###..#..","...#.###.#...","...###o###...","...#.###.#...","..#.##.##.#..","..#.#...#.#..","...#.....#...","............."},
 {".....#.#.....","....#.#.#....","....####.....","....#.##.....","....#.##.....",".....###.....","....#.##.....","....#.##.....","....####.....","......#......","............."}};
static picture dragonfly[2][9]={
 {".....###...###......",".....#..#.#..#......","......#.#.#.#.......",".##....#####........","#o#############.####","###.#########.##.###","......#.#.#.........",".....#..#..#........",".....####..##......."},
 {"....................","....................","....................",".##...#####.........","#o#############.####","###.#########.##.###","...##.##.##.........","..#...#.#..#........","..####...##........."}};
static picture ladybird[2][6]={
 {"#....####...",".#.###o####.","###o#######o","#o####o##o##","############","..#..#...#.."},
 {".#...####...",".#.###o####.","###o#######o","#o####o##o##","############",".#...#..#..."}};
static picture dung[2][8]={ /* it pushes with its hind legs, head down */
 {"##......","..##....",".####...","######..",".######.","..#####.",".#.#####","#...##o#"},
 {"#.......",".###....",".####...","######..",".######.","..#####.","..#.####",".#..##o#"}};
static picture hopper[2][9]={
 {"#..............",".#......#......","..#....#.#.....",".###..#...#....","#o####.##..#...","############.#.",".###########..#","..#..#...#.....",".#..#....##...."},
 {"...............","...............","#..............",".#.............",".###...........","#o###########..","###############","..#...##....###","...##...####..."}};
static picture stag[2][8]={
 {"#.#...........","#..#...####...",".#.#.##.####..","..####.######.","..#o##.#######",".#####.######.","..#..#...#....",".#...#....#..."},
 {"#.#...........","#..#...####...",".#.#.##.####..","..####.######.","..#o##.#######",".#####.######.","...#..#..#....","...#.#....#..."}};
static picture gnat[2][3]={{"#.#",".#.","#.."},{"...","###","#.."}};
static picture bang[8]={"###","###","###","###",".#.","...","###","###"};
/* Every letter is somebody: three pixels thick, so that there is room for eyes. */
static picture letters[9][14]={
 {"#########.","##########","###....###","###....###","###....###","#########.","#########.","##########","###....###","###....###","###....###","###....###","##########","#########."},
 {"#########.","##########","###....###","###....###","###....###","###....###","##########","#########.","######....","###.###...","###..###..","###..####.","###...####","###....###"},
 {"..######..",".########.","####..####","###....###","###....###","###....###","###....###","##########","##########","##########","###....###","###....###","###....###","###....###"},
 {".########.",".########.",".########.","...####...","...####...","...####...","...####...","...####...","...####...","...####...","...####...",".########.",".########.",".########."},
 {"###....###","####...###","####...###","#####..###","#####..###","######.###","###.##.###","###.######","###..#####","###..#####","###...####","###...####","###....###","###....###"},
 {"..#######.",".#########","####...###","###.......","###.......","###.......","###..#####","###..#####","###..#####","###....###","###....###","####...###",".#########","..######.."},
 {"###....###","###....###","###....###","###....###","###....###","###....###","###....###","###....###","###....###","###....###","###....###","####..####",".########.","..######.."},
 {"########..","#########.","###...####","###....###","###....###","###....###","###....###","###....###","###....###","###....###","###....###","###...####","#########.","########.."},
 {"##########","##########","##########","###.......","###.......","#########.","#########.","#########.","###.......","###.......","###.......","##########","##########","##########"}};
static const uint8_t word[10]={0,1,2,3,4,5,6,3,7,8};
static const uint8_t eyes[9][2]={{3,6},{3,6},{3,6},{3,6},{1,8},{4,7},{1,8},{3,6},{3,6}};
/* 48 across, bit 0 on the left. */
static const uint8_t brain[31][6]={
 {0x00,0x00,0xC0,0x00,0x00,0x00},
 {0x00,0x80,0xFF,0x1F,0x00,0x00},
 {0x00,0xFC,0x40,0xE0,0x03,0x00},
 {0x00,0x86,0x40,0x40,0x1C,0x00},
 {0x00,0x81,0x41,0x60,0x30,0x00},
 {0xE0,0x00,0x61,0x20,0x40,0x00},
 {0x30,0x01,0x43,0x30,0xB0,0x00},
 {0x0C,0x06,0x81,0x21,0x18,0x03},
 {0x04,0x84,0x00,0xC2,0x08,0x04},
 {0x06,0x44,0x00,0x02,0x09,0x08},
 {0x02,0x46,0x00,0x01,0x1B,0x08},
 {0x02,0x82,0x80,0x00,0x31,0x08},
 {0x03,0x02,0x83,0x80,0xC0,0x09},
 {0x01,0x04,0x80,0x01,0x00,0x08},
 {0xE1,0x08,0x00,0x03,0x00,0x10},
 {0x01,0x08,0x00,0x00,0x00,0x10},
 {0x02,0x0C,0x00,0x00,0xC0,0x11},
 {0x06,0x06,0x03,0xFF,0x73,0x09},
 {0x04,0xC0,0xFF,0x01,0x0C,0x04},
 {0x08,0x20,0x00,0x00,0x06,0x03},
 {0x18,0x10,0xE0,0x03,0xFE,0x01},
 {0xF0,0x00,0xFE,0x03,0x83,0x01},
 {0x80,0x0F,0x00,0x80,0x01,0x03},
 {0x00,0xF8,0xFF,0x7F,0xFF,0x04},
 {0x00,0x00,0x00,0x43,0x00,0x04},
 {0x00,0x00,0x00,0x42,0xC3,0x05},
 {0x00,0x00,0x00,0xC2,0x3C,0x06},
 {0x00,0x00,0x00,0x84,0x03,0x03},
 {0x00,0x00,0x00,0x84,0xFE,0x00},
 {0x00,0x00,0x00,0x84,0x00,0x00},
 {0x00,0x00,0x00,0x84,0x00,0x00}};
/* 5 x 7, a byte per column, bit 0 on top. */
static const char alphabet[]="byPLIEUWSK";
static const uint8_t glyph[10][5]={{0x7F,0x48,0x44,0x44,0x38},{0x0C,0x50,0x50,0x50,0x3C},{0x7F,0x09,0x09,0x09,0x06},{0x7F,0x40,0x40,0x40,0x40},{0x00,0x41,0x7F,0x41,0x00},
 {0x7F,0x49,0x49,0x49,0x41},{0x3F,0x40,0x40,0x40,0x3F},{0x3F,0x40,0x38,0x40,0x3F},{0x46,0x49,0x49,0x49,0x31},{0x7F,0x08,0x14,0x22,0x41}};
/* ----------------------------------------------------------- the scenes --- */
/* One gnat for every pixel of the brain. They come in spirals, sit still long
 * enough to be somebody, and leave in all directions. */
static void swarm(uint8_t *f,int32_t t,int32_t run,int32_t ox){
    if(t>=BURST+1100||ox<-70||ox>150)return;
    const int32_t jump=t>BUG&&t<BURST&&(run||t<RUN)?mag(rs(5,(t-BUG)*60)):0,oy=13-jump;
    uint32_t k=0;
    for(int32_t y=0;y<31;++y)for(int32_t x=0;x<48;++x){
        if(!((brain[y][x>>3]>>(x&7))&1u))continue;
        const uint32_t d=dice(++k);const int32_t late=(int32_t)(d&511u);
        int32_t away=256-ease(t,late,1000+late*4/5),turn=(int32_t)(d>>9&65535u)+t*22;
        if(t>BURST){const int32_t b=t-BURST-late/3;away=b>0?b*b/1100+b/8:0;turn=(int32_t)(d>>9&65535u)+b*9;}
        const int32_t r=away*(40+(int32_t)(d>>25))/256;
        dot(f,ox+x+rc(r,turn),oy+y+rs(r*2/3,turn+(int32_t)(d>>20&4095u)),1);
    }
    if(t<BUG||t>=BURST)return;
    /* It turns out to be an insect as well. */
    const int32_t grown=ease(t,BUG,BUG+300);
    for(int32_t i=0;i<3;++i)for(int32_t s=0;s<2;++s){
        const int32_t x=ox+13+i*7+s*3,y=oy+24+(i==0?-1:0),kick=rs(run?4:2,t*(run?320:90)+i*22000+s*32768);
        line(f,x,y,x-3*grown/256,y+5*grown/256);line(f,x-3*grown/256,y+5*grown/256,x+(kick-4)*grown/256,y+(10-(kick>0)+jump)*grown/256);
    }
    for(int32_t i=0;i<2;++i){
        const int32_t x=ox+9+i*7,y=oy+3,sway=rs(3,t*50+i*9000),tx=x-(5-i*3)*grown/256+sway,ty=y-11*grown/256;
        line(f,x,y,(x+tx)/2-1,(y+ty)/2);line(f,(x+tx)/2-1,(y+ty)/2,tx,ty);disc(f,tx,ty,1,1);
    }
    const int32_t blink=(t>BUG+650&&t<BUG+760)||(t>BUG+880&&t<BUG+970);
    for(int32_t i=0;i<2;++i){
        const int32_t x=ox+7+i*9,y=oy+13;
        for(int32_t j=-5;j<=5;++j)for(int32_t m=-5;m<=5;++m)if(j*j+m*m<27)dot(f,x+m,y+j,0);
        if(blink)line(f,x-3,y,x+3,y);else{disc(f,x,y,4,0);disc(f,x+(t>BACK?0:-1),y+(t>BACK?-1:run?0:1),1,1);}
    }
}
/* It goes for a run: in on the right while still going out on the left. */
static void thinker(uint8_t *f,int32_t t){
    const int32_t run=t>RUN&&t<BACK?ease(t,RUN,BACK)*142/256:0;
    swarm(f,t,run,40-run);if(run)swarm(f,t,run,182-run);
}
static void grass(uint8_t *f,int32_t t){
    const int32_t up=ease(t,BURST-500,BURST+300);
    for(int32_t x=0;x<128;++x){
        const uint32_t d=dice((uint32_t)x+900u);
        if(x<up/2)dot(f,x,63,1);
        if(up&&d%5u==0u){const int32_t h=(2+(int32_t)(d>>8&3u))*up/256,s=rs(2,t*14+x*900);line(f,x,63,x+s*h/6,63-h);}
    }
}
static int32_t flat(const int32_t t,int32_t i){return (t<HOME?(HOME-t)*140/(HOME-MARCH):0)+4+i*12;} /* where in the row */
/* The name: carried in, thrown up, and at home. */
static void name(uint8_t *f,int32_t t){
    if(t<MARCH||t>LEAVE+1500)return;
    for(int32_t i=0;i<10;++i){
        const int32_t ax=flat(t,i),step=(t/70+i)&1,go=t>TOSS+900?(t-TOSS-900)*(90+(i*37)%40)/1000:0;
        if(ax-go>-14&&ax-go<128){ /* the ant */
            const int32_t stands=t>HOME&&!go;
            ART(f,ax-go,56,ant[stands?0:step],0);
        }
        const int32_t up=t-TOSS-i*70;int32_t x=ax,y=41+(t<HOME?step:0),home=0;
        if(up>0){
            if(up<520){const int32_t s=up*256/520;y=41-(41-16)*s/256-26*s*(256-s)/16384;} /* thrown */
            else{home=up-520;y=16;if(home<420)y-=mag(rs(5*(420-home)/420,home*156));else y+=rs(2,t*30-i*7000)/2;}
        }
        const int32_t gone=t-LEAVE-((i*7)%10)*55;
        const unsigned who=word[i];
        if(home&&gone<0){ /* feet */
            const int32_t k=((t/160+i)&1);
            for(int32_t s=0;s<2;++s){line(f,x+2+s*5,y+14,x+2+s*5,y+16);dot(f,x+1+s*5+(s?2:0),y+16-(k==s),1);}
        }
        if(gone>0){ /* wings, and off */
            y-=gone*gone/9000+gone/90;x+=rs(4,gone*70+i*9000);
            const int32_t flap=(gone/45)&1?-5:3;
            for(int32_t s=0;s<3;++s){line(f,x,y+5+s,x-6,y+5+flap+s*2);line(f,x+9,y+5+s,x+15,y+5+flap+s*2);}
        }
        if(y<-16)continue;
        ART(f,x,y,letters[who],0);
        if(home){
            const uint32_t b=((uint32_t)t+dice((uint32_t)i)%2600u)%2600u;
            if(b>130u){const int32_t look=who==4u||who==6u?0:((t/900+i)%3==0);dot(f,x+eyes[who][0]+look,y+1,0);dot(f,x+eyes[who][1]+look,y+1,0);
                if(who==2u||who==5u)continue;
                dot(f,x+eyes[who][0]+look,y+(who==4u||who==6u?2:1),0);dot(f,x+eyes[who][1]+look,y+(who==4u||who==6u?2:1),0);}
        }
    }
}
/* A bumblebee is not built for this, and does it anyway. */
static void banner(uint8_t *f,int32_t t){
    if(t<BEE||t>LEAVE+1700)return;
    const char *const says="by PLIEUWSKI";
    int32_t x=131-(131-15)*ease(t,BEE,BEE+1500)/256;
    if(t>LEAVE)x-=(t-LEAVE)*(t-LEAVE)/9000;
    const int32_t y=37+rs(2,t*26);
    for(int32_t i=0;i<84;++i){
        const int32_t cx=x+20+i,wave=37+rs(2,(t-i*14)*26)+rs(i/40+1,t*40-i*2600);
        if(cx<0||cx>127)continue;
        const int32_t c=(i-4)/6,k=(i-4)%6;uint32_t ink=0;
        if(i>=4&&c<12&&k<5)for(int32_t g=0;g<10;++g)if(alphabet[g]==says[c])ink=glyph[g][k];
        const int32_t cut=i>79?(i-79):0; /* a swallow tail */
        for(int32_t j=-2;j<=12;++j){
            if(j<0||j>10){dot(f,cx,wave+j,0);continue;}
            if(cut&&mag(j-5)<cut)continue;
            dot(f,cx,wave+j,!(j>=2&&j<9&&((ink>>(j-2))&1u)));
        }
    }
    line(f,x+14,y+7,x+19,37+rs(2,t*26)+1);line(f,x+14,y+7,x+19,37+rs(2,t*26)+9);
    SPUN(f,x,y-1,bee[(t/40)&1],0,pirouette(t-BEE-2300,3900,900)); /* so pleased with itself */
}
static void flutter(uint8_t *f,int32_t t,int32_t from,int32_t seed,int left){
    if(t<from)return;
    const int32_t s=t-from,far=s/(left?26:22),lap=far/ROUND,x=left?132-far%ROUND:-16+far%ROUND,y=rs(5,s*13+seed)+rs(3,s*37+seed*3)+(left?1:3);
    static const uint8_t beat[4]={0,1,2,1};
    SPUN(f,x,y,butterfly[beat[(s/75)&3]],lap&1?2:0,pirouette(s-900,2900,1100));
}
/* How far round somebody is, or out of sight: nobody comes back in once the
 * letters have left. *over: this round is upside down, along the ceiling. */
static int32_t round_(int32_t w,int32_t from,int32_t slow,int *over){
    const int32_t far=(w-from)/slow,lap=far/ROUND;
    *over=lap&1;
    return w<from||(w>LEAVE-PARTY&&lap>(LEAVE-PARTY-from)/slow/ROUND)?-ROUND:far%ROUND;
}
static void garden(uint8_t *f,int32_t t){
    flutter(f,t,BURST+300,52000,0);
    if(t<PARTY)return;
    const int32_t s=t-PARTY,hurry=lim(t-LEAVE,0,2500),w=s+hurry*hurry/250; /* when the letters take off, everyone runs */
    int over;
    flutter(f,t,PARTY+900,40000,1);
    { /* a dragonfly goes in darts, and thinks in between */
        const int32_t leg=s/700,in=s%700;static const uint8_t px[10]={140,84,30,60,-24,96,40,70,8,-24},py[10]={2,3,1,5,3,0,4,2,1,0};
        if(leg<9){const int32_t e=ease(in,0,260),a=leg==4?140:px[leg],b=px[leg+1];SPUN(f,a+(b-a)*e/256,py[leg]+(py[leg+1]-py[leg])*e/256+rs(1,s*60),dragonfly[(s/35)&1],b>a,leg%3==2&&in>260?ease(in,270,690)*256:0);}
    }
    { /* a caterpillar: the hump runs through it */
        const int32_t at=round_(w,-300,34,&over),x=132-at;
        if(at>=0)for(int32_t i=6;i>=0;--i){
            const int32_t hump=lim(rs(5,w*30-i*9000),0,5),cx=x+i*4-hump/3,cy=60-hump;
            disc(f,cx,cy,2,0);if(i){dot(f,cx,cy,1);dot(f,cx-1,62,1);}
            else{disc(f,cx-1,cy-1,2,1);dot(f,cx-2,cy-1,0);line(f,cx-2,cy-3,cx-4,cy-6);line(f,cx,cy-3,cx+1,cy-6);}
        }
    }
    { /* what it pushes is its own business */
        const int32_t at=round_(w,0,29,&over),x=-7+at,a=w*32;
        if(at>=0){
        for(int32_t j=-6;j<=6;++j)for(int32_t i=-6;i<=6;++i)if(i*i+j*j<45)dot(f,x+i,57+j,0);
        disc(f,x,57,5,0);
        for(int32_t i=0;i<5;++i)dot(f,x+rc(i&1?2:4,a+i*13107),57+rs(i&1?2:4,a+i*13107),1);
        line(f,x,57,x+rc(3,a),57+rs(3,a));
        ART(f,x-13,56,dung[(w/110)&1],1);
        }
    }
    if(s>1000&&t<LEAVE+900){ /* hops */
        const int32_t u=s-1000,leg=u/620,in=u%620,air=in>220,e=air?(in-220)*256/400:0;
        SPUN(f,132-(leg*256+e)*41/256%ROUND,54-e*(256-e)*22/16384,hopper[air],0,air&&leg%2?e*256:0);
    }
    {const int32_t at=round_(w,300,18,&over);if(at>=0)SPUN(f,over?132-at:-14+at,over?0:58,ladybird[(w/90)&1],over?2:1,0);}
    {const int32_t at=round_(w,1300,16,&over);if(at>=0)SPUN(f,over?-16+at:132-at,over?0:56,stag[(w/80)&1],over?3:0,0);}
    for(int32_t i=0;i<9;++i){ /* gnats that stayed behind */
        const uint32_t d=dice((uint32_t)i+77u);
        const int32_t x=(int32_t)(d%128u)+rs(9,s*(15+i)+i*9000)+rs(4,s*61+i*5000),y=35+(int32_t)(d>>9&15u)+rs(5,s*(23-i)+i*7000)-(s<500?(500-s)/12:0);
        if(i<4)ART(f,x,y,gnat[(s/40+i)&1],i&1);else dot(f,x,y,1);
    }
    for(int32_t i=0;i<3;++i){ /* fireflies: light, a little halo, and out */
        const int32_t x=20+i*44+rs(8,s*9+i*20000),y=49+rs(4,s*13+i*30000),g=(s+i*430)%1300;
        if(g<420){dot(f,x,y,1);if(g>60&&g<340)for(int32_t k=0;k<4;++k)dot(f,x+(k-1)%2,y+(k-2)%2,1);if(g>120&&g<270)for(int32_t k=0;k<8;++k)dot(f,x+rc(4,k*8192),y+rs(4,k*8192),1);}
    }
}
/* Someone was to bring the exclamation mark. */
static void latecomer(uint8_t *f,int32_t t){
    if(t<LATE)return;
    const int32_t s=t-LATE,walk=1100,x=132-(132-58)*lim(s,0,walk)/walk,stands=s>walk;
    const int32_t back=s>walk+500&&s<walk+900;
    ART(f,x+1,56,ant[stands?(s/260)&1&&s<walk+900:(s/55)&1],back);
    ART(f,x+4+(back?1:0),46+(stands?0:(s/55)&1),bang,0);
}
static void iris(uint8_t *f,int32_t t){
    if(t<IRIS)return;
    const int32_t pause=t<IRIS+330?96-ease(t,IRIS,IRIS+330)*82/256:t<IRIS+520?14:14-(t-IRIS-520)*15/180,r=pause;
    for(int32_t y=0;y<64;++y)for(int32_t x=0;x<128;++x){
        const int32_t dx=x-64,dy=y-54,d=dx*dx+dy*dy;
        if(r<0||t>=DARK||d>r*r)dot(f,x,y,0);
        else if(d>(r-1)*(r-1))dot(f,x,y,1);
    }
}
int bg_splash_draw(uint8_t frame[1024],uint32_t ms){
    for(unsigned i=0;i<1024u;++i)frame[i]=0;
    if(ms>=OVER)return 0;
    const int32_t t=(int32_t)ms;
    grass(frame,t);thinker(frame,t);garden(frame,t);name(frame,t);banner(frame,t);latecomer(frame,t);iris(frame,t);
    return 1;
}
/* ------------------------------------------------- who else lives there --- */
/* The same garden comes to visit the models, everybody where it belongs: water fleas
 * in the pond, woodlice in the soil, bees on the flowers. They look left. */
static picture daphnia[2][11]={
 {"#...#......",".#.#..#....","..##.#.....",".#####.....","#oo####....","#oo#####...","#######o#..",".####o#o#..","..##o##o#..","...#####...",".......###."},
 {"...........","##...##....","..###......",".#####.....","#oo####....","#oo#####...","#######o#..",".####o#o#..","..##o##o#..","...#####...",".......###."}};
static picture copepod[2][9]={
 {"#..........#","##..........",".##...#.....","..######....",".#o#o####.##","..######....",".##...#.....","##..........","#..........#"},
 {"...........#","..##........","..#...#.....","..######....",".#o#o####.##","..######....","..#...#.....","..##........","...........#"}};
static picture slipper[2][7]={ /* a paramecium */
 {"..#.#.#.#...",".#########..","###o##oo###.","####oo#oo###","###########.",".#########..","..#.#.#.#..."},
 {".#.#.#.#....",".#########..","###o##oo###.","####oo#oo###","###########.",".#########..","...#.#.#.#.."}};
static picture tardigrade[2][9]={
 {"....#######...","..##########..",".####o###o###.","#o###o###o####","##########o###","#############.",".##.###.##.##.",".#..#...#...##","#..#...#......"},
 {"....#######...","..##########..",".####o###o###.","#o###o###o####","##########o###","#############.",".##.###.##.##.","..#...#..#..#.","..#...#..#..#."}};
static picture snail[2][9]={
 {".......####...","......#oooo#..",".....#o####o#.","#.#..#o#oo#o#.","#.#..#o#o##o#.",".##..#o#oooo#.","#o#...#o####..","#############.",".#############"},
 {".......####...","......#oooo#..",".....#o####o#.","....##o#oo#o#.","###..#o#o##o#.",".##..#o#oooo#.","#o#...#o####..",".############.","..############"}};
static picture spider[2][9]={
 {"#..#...#..#",".#..###..#.","..#######..","#.##o#o##.#",".#########.","..#######..",".#.#####.#.","#...###...#","...#...#..."},
 {".#.......#.","#...###...#",".#######.#.","..##o#o##..","###########","..#######..","##.#####.##","....###....","..#.....#.."}};
static picture woodlouse[2][7]={
 {"...######....",".##o##o##o#..","###o##o##o##.","#o#o##o##o###","############.","#.#.#.#.#.#.#",".#.#.#.#.#..."},
 {"...######....",".##o##o##o#..","###o##o##o##.","#o#o##o##o###","############.",".#.#.#.#.#.#.","#.#.#.#.#.#.."}};
static picture fish[2][7]={
 {"....##......","..######...#",".#######o.##","#o####o####.","########o.##","..#####....#","....#......."},
 {"....##......","..######..#.",".#######o##.","#o####o###..","########o##.","..#####...#.","....#......."}};
static picture shrimp[2][8]={
 {"##...........",".##..####....","...########..","..#o####o###.",".######o##o##","#..#.#.#..o##","..#.#.#....##","..........###"},
 {"#............","###..####....","...########..","..#o####o###.",".######o##o##","#...#.#.#.o##","...#.#.#...##","..........###"}};
static picture bacterium[2][5]={ /* a rod with its flagella */
 {".#####.......","##o#o##...##.","#######.##..#","##o#o###.....",".#####......."},
 {".#####....##.","##o#o##..#..#","#######.#....","##o#o####....",".#####......."}};
static picture redcell[2][8]={ /* a dimple, no nucleus; it tumbles along */
 {"..#####..",".#######.","###ooo###","##ooooo##","##ooooo##","###ooo###",".#######.","..#####.."},
 {".........","..#####..",".###o###.","###ooo###","###ooo###",".###o###.","..#####..","........."}};
static picture whitecell[2][13]={ /* with a nucleus in lobes, always after somebody */
 {"....##..##...","..########.##",".############","####oo#######","###oooo##ooo.","###oooo#oooo#","####oo##ooo##","######oo#o###",".####oooo####",".####oooo###.","##.###oo####.","...#######...","....##..#...."},
 {"...##...##...",".####.#####..","############.",".###oo#######",".##oooo##ooo#","###oooo#oooo#","####oo##ooo##","######oo#o##.","#####oooo####",".####oooo####","..####oo###..","..########.##","....#..##...."}};
static picture featherlouse[2][7]={
 {"....#..#..#...","....#..#..#...",".####.########","#o###o##o##o##",".####.########","....#..#..#...","....#..#..#..."},
 {"...#..#....#..","....#..#..#...",".####.########","#o###o##o##o##",".####.########","....#..#..#...",".....#..#..#.."}};
static picture worm[2][6]={ /* a small earthworm: long and thin, short and thick */
 {"....................","....................","...............###..","..####.......####o##",".###o####.####o#.###","###...######o##....."},
 {"....................",".......####.........","......##oo###.......","..######..###o####..",".###o###....####o###","..####.........###.."}};
/* The neighbours inside somebody. They stay where they are, and breathe. */
static picture lung[2][22]={ /* the left one of the picture; the other is its mirror image */
 {"............##..","......###...##..","....######..##..","...###o###..##..","..####oo###.##..","..#####oo#o###..",".#######ooo###..",".###o####oo##...",".####o##oo###...","#####oooo####...","######oo#o###...","####ooo##oo##...","###o##o###o##...","#####oo###o#....","####o##o##o#....","####o###o###....","#########o##....","###########.....","##########......","#######.........","####............","#..............."},
 {"............##..","............##..","......###...##..","....######..##..","...###oo##..##..","...####oo#o###..","..######ooo##...","..##o####oo##...","..###o##oo##....",".####oooo###....",".#####oo#o##....",".###ooo##oo#....",".##o##o###o#....",".####oo###o#....",".###o##o###.....",".###o###o##.....",".#########......",".########.......",".######.........",".###............",".#..............","................"}};
static picture kidney[2][11]={
 {"..####...",".######..","##o#####.","##oo###..","###oo#...","###oo####","##oo###.#","##o#####.",".######.#","..####..#","........#"},
 {"..####...",".######..","##o#####.","##oo###..","###oo#...","###oo####","##oo###.#","##o#####.",".######.#","..####...","........#"}};
static picture smallbrain[2][13]={
 {".......######.......","....####o##o####....","..###o##oo##o##o##..",".##o###o###o##o####.",".#oo#oo##oo##oo##o#.","###o###o###o###o##o#","##o##oo##oo##oo##o##","##oo####oooo###o####",".########..###oo###.","...####.....#######.","............##o#o##.","...........##.###...","...........##......."},
 {".......######.......","....####o##o####....","..###o###o##o##o##..",".##o##oo###o##o####.",".#o##oo##oo#oo##oo#.","###o###o###o###o##o#","##oo#oo##oo##oo##o##","##o#####oooo###o####",".########..###oo###.","...####.....#######.","............##o#o##.","...........##.###...","...........##......."}};
static picture ossicles[2][15]={ /* hammer, anvil and stirrup, knocking on the window */
 {"...............###..","..............#####.","........####..##.##.",".......#############","......######..#####.",".....####.##..####..","....##....##.###....","....#.....#..##.....","...##....##..##.....","..#####..#...##.....",".##...####...##.....",".#......#....##.....",".##...###.....##....","..#####........#....","...............#...."},
 {"...............###..","..............#####.",".......####...##.##.","......######.#######",".....##############.","....####.##...####..","...##....##..###....","...#.....#...##.....","..##....##...##.....",".#####..#.....##....","##...####.....##....","#......#......##....","##...###.......##...",".#####..........#...","................#..."}};
typedef struct {picture *a,*b;uint8_t h;} body_;
#define TWO(p) {p[0],p[1],(uint8_t)(sizeof(p[0])/sizeof(p[0][0]))}
enum {ANT,HUM,FLUTTER,DRAGON,LADY,DUNG,HOP,STAG,GNAT,FLEA,COPE,SLIP,BEAR,SNAIL,SPIDER,LOUSE,FISH,SHRIMP,GERM,RED,WHITE,LICE,WORM,LUNG,KIDNEY,THINK,BONES,CAST};
static const body_ cast[CAST]={TWO(ant),TWO(bee),TWO(butterfly),TWO(dragonfly),TWO(ladybird),TWO(dung),TWO(hopper),TWO(stag),TWO(gnat),TWO(daphnia),TWO(copepod),TWO(slipper),TWO(tardigrade),TWO(snail),TWO(spider),TWO(woodlouse),TWO(fish),TWO(shrimp),TWO(bacterium),TWO(redcell),TWO(whitecell),TWO(featherlouse),TWO(worm),TWO(lung),TWO(kidney),TWO(smallbrain),TWO(ossicles)};
/* Up to three kinds for everybody: who, and how many. Whoever really lives there: what eats
 * it, what it eats, or what shares the place. */
static const uint8_t visit[30][6]={
 {FLEA,4,SLIP,3},      /* Stentor: fresh water, and slippers are what it eats */
 {WORM,2,ANT,3,LOUSE,1},   /* Earthworm: soil */
 {FISH,6,SHRIMP,2},    /* Jellyfish: open sea */
 {FISH,5,SHRIMP,1},    /* Anemone: its fish and its cleaner shrimp */
 {COPE,5,SLIP,1},      /* Diatom: copepods graze on them */
 {ANT,7,STAG,1},       /* Xylem: who lives in wood */
 {LADY,2,SPIDER,1},    /* Stoma: a leaf */
 {FLEA,3,DRAGON,1,FISH,2},   /* Tadpoles: a pond, and whose young eat them */
 {FISH,6,FLEA,2},      /* Lamprey: the fish it holds on to */
 {GERM,6,WHITE,1},     /* Vocal Folds: a sore throat */
 {SNAIL,1,LOUSE,3},    /* Fern: the forest floor; no flowers, so no bees */
 {WHITE,2,GERM,3},     /* Neuron: inside somebody, being looked after */
 {STAG,1,LOUSE,3},     /* Tree Rings: dead wood */
 {WORM,2,ANT,3,BEAR,1},    /* Roots: soil and moss */
 {GERM,5,WHITE,1},     /* Cochlea: an ear */
 {LICE,4,GNAT,5},      /* Feather: a bird's own lice */
 {GNAT,10,SPIDER,1},   /* Moth: night */
 {SLIP,4,GERM,4},      /* Amoeba: its dinner */
 {GERM,8,SLIP,0},      /* Mitosis: a dish that was not quite clean */
 {GNAT,6,LOUSE,2,WORM,1},   /* Mycelium: fungus gnats, and who eats dead leaves */
 {RED,8,WHITE,1},      /* Heart: blood */
 {SHRIMP,3,COPE,4},    /* Fishbone: who tidies up on the sea floor */
 {SNAIL,1,FLUTTER,2},  /* Tortoise: its food, and butterflies, who drink its tears */
 {ANT,6,GNAT,6},       /* Flytrap: mostly ants, sometimes something with wings */
 {LADY,2,HOP,1},       /* Dandelion: a meadow; gone to seed, so no bees */
 {SNAIL,2,GNAT,8},     /* Toadstool: slugs' cousins and fungus gnats */
 {HUM,3,FLUTTER,1},    /* Sunflower: who comes for the nectar */
 {FISH,4,COPE,6},      /* Manta: plankton, and fish who travel along */
 {DUNG,1,ANT,5},       /* Beetle: a colleague at work */
 {LADY,2,SPIDER,1}};   /* Tendril: greenfly hunters */
/* The organs next to it. */
static const struct {uint8_t model,who,x,y,turned;} next_to[]={
    {20,LUNG,2,6,0},{20,LUNG,110,6,1},{20,KIDNEY,6,46,0},{20,KIDNEY,113,46,1}, /* Heart: between the lungs */
    {9,LUNG,0,41,0},{9,LUNG,112,41,1},                                       /* Vocal Folds: where the air comes from */
    {11,THINK,100,48,0},                                                      /* Neuron: one of many */
    {14,BONES,104,4,0}};                                                      /* Cochlea: the bones that knock on it */
/* Who comes to have a look at you, in three dimensions: x along the body with the
 * head at -x, y down, z away from you. */
typedef struct {int32_t x,y,z;} solid_;
typedef struct {int32_t x,y,far,c,s;} eye_;       /* where it is, and which way it looks */
static solid_ seen(const eye_ *e,int32_t x,int32_t y,int32_t z){
    const int32_t across=(x*e->c-z*e->s)/16384,deep=(x*e->s+z*e->c)/16384,d=lim(e->far+deep,40,2000);
    return (solid_){e->x+across*100/d,e->y+y*100/d,deep};
}
static void stick(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t z,int32_t x1,int32_t y1,int32_t z1){
    const solid_ a=seen(e,x,y,z),b=seen(e,x1,y1,z1);line(f,a.x,a.y,b.x,b.y);
}
/* A chain of points, on one side or the other. */
static void chain(uint8_t *f,const eye_ *e,const int8_t (*p)[3],int32_t n,int32_t side){
    for(int32_t i=0;i+1<n;++i)stick(f,e,p[i][0],p[i][1],p[i][2]*side,p[i+1][0],p[i+1][1],p[i+1][2]*side);
}
/* A body out of rings {x, y, height, width}: its outline, dark inside. */
static void hull(uint8_t *f,const eye_ *e,const int8_t (*ring)[4],int32_t n){
    const int32_t thin=mag(e->s);
    for(int32_t skin=1;skin>=0;--skin)for(int32_t i=0;i+1<n;++i)for(int32_t k=0;k<=16;++k){
        #define AT(q) ((ring[i][q]*16+(ring[i+1][q]-ring[i][q])*k)*16)
        const solid_ c=seen(e,AT(0)/256,AT(1)/256,0);const int32_t d=lim(e->far+c.z,40,2000);
        const int32_t h=AT(2)*100/256/d-!skin;int32_t w=AT(3)/16*(thin/16)/1024*100/16/d-!skin;
        #undef AT
        if(w<1)w=skin?1:0;
        if(h>=0)for(int32_t b=-h;b<=h;++b)for(int32_t a=-w;a<=w;++a)if(a*a*(h*h+h+1)+b*b*(w*w+w+1)<=(w*w+w+1)*(h*h+h+1))dot(f,c.x+a,c.y+b,skin);
    }
}
/* A ring drawn on it, only where it faces you. */
static void band(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t high,int32_t wide){
    for(int32_t k=0;k<16;++k){
        solid_ q[2];int32_t faces=-(x*e->s)/16384*2;
        for(int32_t h=0;h<2;++h){q[h]=seen(e,x,y+rs(high,(k+h)*4096),rc(wide,(k+h)*4096));faces+=q[h].z;}
        if(faces<=0)line(f,q[0].x,q[0].y,q[1].x,q[1].y);
    }
}
static int32_t root(int32_t n){int32_t r=0;while((r+1)*(r+1)<=n)++r;return r;}
enum {NOBODY,HOPPER,ROLLER,BORER,SWIMMER,VOLVOX,VIRUS,POLLEN,DISC};
/* Round ones, with something all over them, turning. */
static void globe(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t R,int32_t roll,unsigned kind){
    const int32_t n=kind==VOLVOX?84:kind==VIRUS?30:kind==POLLEN?44:26,tall=kind==VIRUS?138:kind==POLLEN?120:100;
    const solid_ m=seen(e,x,y,0);const int32_t d=lim(e->far+m.z,40,2000),r=R*100/d;
    for(int32_t pass=0;pass<2;++pass){
        if(pass){for(int32_t b=-r;b<=r;++b)for(int32_t a=-r;a<=r;++a)if(a*a+b*b<=r*r+r/2)dot(f,m.x+a,m.y+b,a*a+b*b>(r-1)*(r-1)+(r-1)/2);}
        for(int32_t i=0;i<n;++i){ /* evenly over a sphere, like the seeds of a sunflower */
            const int32_t v=(2*i+1-n)*64/n,q=root(4096-v*v),u=rc(q,i*40503),w=rs(q,i*40503);
            const int32_t a=(u*rc(256,roll)-v*rs(256,roll))/256,b=(u*rs(256,roll)+v*rc(256,roll))/256;
            const solid_ in=seen(e,x+a*R/64,y+b*R/64,w*R/64);const int front=in.z<m.z;
            if(front!=pass)continue;
            if(tall>100){
                const solid_ out=seen(e,x+a*R*tall/6400,y+b*R*tall/6400,w*R*tall/6400);line(f,in.x,in.y,out.x,out.y);
                if(kind==VIRUS&&r>8)for(int32_t k=0;k<4;++k)dot(f,out.x+(k&1),out.y+(k>>1),1);
            }else if(pass){
                dot(f,in.x,in.y,1);
                if(kind==ROLLER&&i%3==0){dot(f,in.x+1,in.y,1);dot(f,in.x+1,in.y+1,1);}
                if(kind==VOLVOX&&in.z<m.z-R*3/4&&r>12)dot(f,in.x+1,in.y,1);
            }
        }
        if(pass&&kind==VOLVOX)for(int32_t k=0;k<4;++k){ /* its daughters, inside */
            const solid_ c=seen(e,rc(R*48/100,k*16384+roll),y+(k&1?R/3:-R/4),rs(R*48/100,k*16384+roll));const int32_t s=R*(15+k*2)/d;
            if(s>1){disc(f,c.x,c.y,s,1);if(s>2)disc(f,c.x,c.y,s-2,0);}
        }
    }
}
static void grasshopper(uint8_t *f,const eye_ *e,int32_t air,int32_t t){
    static const int8_t ring[6][4]={{-33,-1,4,3},{-27,-2,8,6},{-19,-2,9,7},{-8,-1,9,7},{12,0,6,5},{34,2,1,1}};
    static const int8_t rings[7][4]={{-26,-2,7,5},{-14,-2,8,6},{-6,-1,7,6},{3,0,6,5},{11,0,5,4},{18,1,4,3},{25,1,3,2}};
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1;                  /* what is behind the body first */
        if(pass){hull(f,e,ring,6);if(e->far<220)for(int32_t i=0;i<7;++i)band(f,e,rings[i][0],rings[i][1],rings[i][2],rings[i][3]);}
        const int8_t kx=(int8_t)(15+air*8/256),ky=(int8_t)(-21+air*22/256),fx=(int8_t)(19+air*32/256),fy=(int8_t)(15-air*4/256);
        const int8_t hind[4][3]={{0,2,6},{kx,ky,12},{fx,fy,14},{(int8_t)(fx+5),(int8_t)(fy+1),14}};chain(f,e,hind,4,s);stick(f,e,2,7,6*s,kx,ky,12*s);
        const int8_t front[3][3]={{-18,5,5},{-24,-1,13},{(int8_t)(-27-air*6/256),(int8_t)(15-air*6/256),16}};chain(f,e,front,3,s);
        const int8_t middle[3][3]={{-9,6,5},{-6,-1,14},{(int8_t)(-3+air*6/256),(int8_t)(15-air*4/256),17}};chain(f,e,middle,3,s);
        const int8_t feeler[3][3]={{-32,-6,3},{-42,(int8_t)(-20+rs(3,t*37)),7},{-55,(int8_t)(-26+rs(5,t*37)),14}};chain(f,e,feeler,3,s);
        if(air>40){ /* the wings, out only in the air, and beating */
            const int32_t up=rs(14,t*700);const int8_t wing[6][3]={{-13,-8,4},{-6,(int8_t)(-16-up),30},{12,(int8_t)(-15-up),36},{26,(int8_t)(-9-up/2),20},{16,-6,5},{-13,-8,4}};
            chain(f,e,wing,6,s);stick(f,e,-13,-8,4*s,12,-15-up,36*s);stick(f,e,-13,-8,4*s,26,-9-up/2,20*s);
        }else{static const int8_t cover[3][3]={{-14,-9,3},{33,-6,3},{30,1,5}};chain(f,e,cover,3,s);} /* folded away */
        if(pass||mag(e->c)<9000){const solid_ o=seen(e,-29,-4,6*s);disc(f,o.x,o.y,e->far<200?2:1,1);}
    }
}
/* A beetle on the ground (y 0). With a ball it goes backwards, head down, pushing
 * with its hind legs. */
static void beetle(uint8_t *f,const eye_ *e,int32_t t,int ball){
    static const int8_t low[6][4]={{-25,-4,3,5},{-18,-7,6,9},{-10,-10,8,12},{2,-14,10,14},{13,-18,9,12},{21,-20,2,4}};
    static const int8_t level[6][4]={{-25,-9,3,5},{-18,-10,6,9},{-10,-11,8,12},{2,-12,10,14},{14,-11,8,12},{24,-9,2,4}};
    const int8_t (*const b)[4]=ball?low:level;const int32_t roll=t*22;
    if(ball&&e->s>0)globe(f,e,43,-16,16,roll,ROLLER);
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1,g=rs(4,t*150+(s>0?0:32768)),up=lim(rc(4,t*150+(s>0?0:32768)),0,4);
        if(pass){
            hull(f,e,b,6);band(f,e,-9,b[2][1],8,12);band(f,e,-18,b[1][1],6,9);
            for(int32_t i=2;i<5;++i)stick(f,e,b[i][0],b[i][1]-b[i][2],0,b[i+1][0],b[i+1][1]-b[i+1][2],0); /* where the wing cases meet */
            if(ball)stick(f,e,-23,-6,0,-29,-14,0);
        }
        const int8_t front[3][3]={{-14,(int8_t)(b[1][1]+3),8},{-20,-9,17},{(int8_t)(-24+g),(int8_t)-up,20}};chain(f,e,front,3,s);
        const int8_t middle[3][3]={{-3,-6,11},{-5,-13,21},{(int8_t)(-6-g),(int8_t)(up-4),25}};chain(f,e,middle,3,s);
        if(ball){const int8_t hind[3][3]={{12,-13,9},{21,-27,16},{(int8_t)(31+g/2),(int8_t)(-27+g),8}};chain(f,e,hind,3,s);}
        else{const int8_t hind[3][3]={{11,-6,9},{19,-12,19},{(int8_t)(24+g),(int8_t)-up,23},},feeler[3][3]={{-26,-10,2},{-33,-15,7},{-39,-13,12}};chain(f,e,hind,3,s);chain(f,e,feeler,3,s);}
        if(pass&&e->far<200){const solid_ o=seen(e,-23,b[0][1]-2,5*s);disc(f,o.x,o.y,1,1);}
    }
    if(ball&&e->s<=0)globe(f,e,43,-16,16,roll,ROLLER);
}
static void swimmer(uint8_t *f,const eye_ *e,int32_t t){
    static const int8_t ring[7][4]={{-34,1,2,2},{-26,0,9,6},{-14,-1,15,9},{0,0,15,8},{14,0,10,5},{25,0,4,2},{29,0,3,1}};
    const int8_t lash=(int8_t)rs(11,t*110),half=(int8_t)(lash/2);
    const int8_t tail[5][3]={{28,0,0},{43,-14,lash},{38,0,half},{43,14,lash},{28,0,0}},back[4][3]={{-12,-15,0},{-3,-26,half},{13,-18,half},{13,-10,0}},belly[3][3]={{4,14,0},{12,22,half},{14,10,0}};
    if(e->s<0){chain(f,e,back,4,1);chain(f,e,belly,3,1);}else chain(f,e,tail,5,1);
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1,wave=rs(5,t*60);
        if(pass){hull(f,e,ring,7);if(e->far<230){band(f,e,-19,0,12,8);band(f,e,-2,0,14,8);band(f,e,3,0,14,7);band(f,e,18,0,7,4);}}
        const int8_t fin[4][3]={{-12,4,8},{-3,(int8_t)(10+wave),20},{2,(int8_t)(5+wave),18},{-8,2,8}};chain(f,e,fin,4,s);
        if(pass||mag(e->c)<8000){const solid_ o=seen(e,-26,-3,6*s);disc(f,o.x,o.y,e->far<170?2:1,1);if(e->far<170)dot(f,o.x,o.y,0);}
    }
    if(e->s<0)chain(f,e,tail,5,1);else{chain(f,e,back,4,1);chain(f,e,belly,3,1);}
    stick(f,e,-34,2,0,-29,4,0);
}
static void leaps(uint8_t *f,int32_t t){
    static const int16_t stop[4][3]={{-330,720,19600},{-60,270,19600},{4,108,21500},{230,96,31000}}; /* across, how far, which way */
    static const int16_t when[3][2]={{0,1300},{1900,3000},{6200,7600}};
    if(t>=7600)return;
    const int32_t leg=t<1900?0:t<6200?1:2,k=ease(t,when[leg][0],when[leg][1]),flat=lim((t-when[leg][0])*256/(when[leg][1]-when[leg][0]),0,256);
    const int32_t far=stop[leg][1]+(stop[leg+1][1]-stop[leg][1])*flat/256,x=stop[leg][0]+(stop[leg+1][0]-stop[leg][0])*flat/256,arc=flat*(256-flat)/64;
    const int32_t turn=leg==0?19600:leg==1?19600+(21500-19600)*k/256+ease(t,3300,5900)*(65536+9500)/256:31000;
    const eye_ e={64+x*100/far,28+20*100/far-arc*(leg==2?6:9)/100*100/far*(far>200?2:1),far,rc(16384,turn),rs(16384,turn)};
    grasshopper(f,&e,lim(arc,0,256),t);
}
/* In from one side in the distance, once round right in front of you, and on. */
static void round_you(uint8_t *f,int32_t t,unsigned who){
    const int32_t all=who==SWIMMER?9000:who==ROLLER?15000:11000;if(t>=all)return;
    const int32_t part=t*1000/all,on=part<240?part:part<760?240:part-520,a=lim(part-240,0,520)*65536/520;
    const int32_t x=(on-240)*(who==SWIMMER?260:250)/240+rs(78,a),far=who==SWIMMER?176+rc(80,a):180+rc(78,a);
    const int back=who==ROLLER;                                /* who rolls a ball goes tail first */
    const int32_t c=rc(back?16384:-16384,a),s=rs(back?-16384:16384,a);
    const eye_ e={64+x*100/far,(who==SWIMMER?31+rs(5,t*9):28+31*100/far),far,c,s};
    if(who==SWIMMER)swimmer(f,&e,t);else beetle(f,&e,t,back);
}
/* Out of the depth, slowly turning, and past you. */
static void adrift(uint8_t *f,int32_t t,unsigned who){
    if(t>=12000)return;
    const int32_t near_=ease(t,0,6500),off=ease(t,7500,12000),far=700-near_*590/256+off*20/256,x=-260+near_*250/256+off*150/256,turn=t*9;
    const eye_ e={64+x*100/far,32+rs(4,t*11)+(256-near_)*rs(8,t*7)/256,far,rc(16384,turn),rs(16384,turn)};
    if(who!=DISC){globe(f,&e,0,0,who==VOLVOX?27:who==POLLEN?22:19,t*4,who);return;}
    static const int8_t ring[6][4]={{-8,0,13,13},{-7,0,20,20},{-3,0,25,25},{3,0,25,25},{7,0,20,20},{8,0,13,13}};
    hull(f,&e,ring,6);
    const int32_t face=e.s>0?-8:8;                             /* the dimple on the side that you see */
    if(mag(e.s)>3000){for(int32_t k=0;k<9;++k){const int32_t q=k*4096-4096;stick(f,&e,face,rs(14,q),rc(14,q),face,rs(14,q+4096),rc(14,q+4096));if(k>1&&k<7)stick(f,&e,face,rs(11,q),rc(11,q),face,rs(11,q+4096),rc(11,q+4096));}}
}
/* Who it is depends on where. */
static const uint8_t caller[30]={VOLVOX,ROLLER,SWIMMER,SWIMMER,VOLVOX,BORER,POLLEN,VOLVOX,SWIMMER,VIRUS,
    HOPPER,VIRUS,BORER,ROLLER,VIRUS,HOPPER,POLLEN,VOLVOX,VIRUS,ROLLER,
    DISC,SWIMMER,HOPPER,HOPPER,HOPPER,HOPPER,HOPPER,SWIMMER,ROLLER,HOPPER};
static void calls(uint8_t *f,unsigned who,int32_t t){
    if(who==HOPPER)leaps(f,t);else if(who==ROLLER||who==BORER||who==SWIMMER)round_you(f,t,who);else if(who)adrift(f,t,who);
}
static void put(uint8_t *f,unsigned who,int32_t x,int32_t y,int flap,int turned){
    if(x>-24&&x<128)art(f,x,y,flap?cast[who].b:cast[who].a,cast[who].h,turned);
}
void bg_guests_draw(uint8_t f[1024],unsigned model,uint32_t ms,uint32_t loud){
    if(model>=30u)return;
    const int32_t t=(int32_t)(ms%14400000u),scare=(int32_t)(loud>>11);          /* pixels, up to 31 */
    const int32_t floor=model==3u||model==10u||(model>=23u&&model<=25u)?60:64;
    for(unsigned i=0;i<sizeof next_to/sizeof next_to[0];++i)if(next_to[i].model==model){
        const unsigned who=next_to[i].who;const int32_t y=next_to[i].y;
        put(f,who,next_to[i].x,y,who==BONES?scare>4||(t/500)%4==0:(t/(who==LUNG?1700:900))&1,next_to[i].turned);
    }
    for(unsigned k=0;k<3u;++k){
        const unsigned who=visit[model][k*2u];const int32_t n=visit[model][k*2u+1u],side=(int32_t)((model+k)&1u),h=cast[who].h;
        for(int32_t i=0;i<n;++i){
            const uint32_t d=dice(model*64u+k*32u+(uint32_t)i);const int32_t own=t+(int32_t)(d&16383u);
            if(who==ANT||who==LADY||who==DUNG||who==STAG||who==SNAIL||who==LOUSE||who==BEAR||who==LICE||who==WORM){
                /* On foot, one behind the other; a bang makes them jump. */
                const int32_t slow=who==SNAIL?420:who==BEAR||who==WORM?230:who==DUNG?150:who==LOUSE||who==LICE?110:70,gap=who==ANT?14:who==LOUSE?19:47;
                const int32_t at=((t/slow-i*gap+(int32_t)k*70)%176+176)%176-24,x=side?at:128-at-24;
                put(f,who,x,floor-h-(scare>9?(scare-9)*(int32_t)(1u+(d>>20)%3u)/4:0),(own/(who==SNAIL||who==WORM?700:slow+40))&1,side);
                if(who==DUNG)disc(f,side?x-5:x+13,floor-6,5,((own/600)&1)==0);
            }else if(who==HOP){ /* sits, and is somewhere else */
                const int32_t leg=own/1700,in=own%1700,e=ease(in,1000,1600),span=(leg*37+e*37/256)%176-24;
                put(f,who,side?span:104-span,floor-h-e*(256-e)*26/16384,in<=1000||in>=1600,side);
            }else if(who==SPIDER){ /* down its thread, and up again when it is frightened */
                const int32_t x=side?8:108,y=lim(20+rs(16,own*5)+rs(3,own*31)-scare,0,46);
                for(int32_t j=0;j<y;j+=2)dot(f,x+5,j,1);
                put(f,who,x,y,(own/260)&1,0);
            }else if(who==FISH||who==SHRIMP||who==RED){ /* a school keeps together, and shoots off as one */
                const int32_t row=who==RED?20:who==FISH?14+rs(7,t*3):40+rs(5,t*2),at=(t/(who==SHRIMP?75:42)+scare+(int32_t)k*80+(i*(who==RED?25:13)+(int32_t)(d>>8)%7))%200-24;
                put(f,who,side?at:104-at,row+(int32_t)(d>>16)%27-9+rs(2,own*20)+(who==SHRIMP?6:0),(own/(who==RED?420:130))&1,side);
            }else if(who==FLEA){ /* a stroke of the arms, up it goes, and slowly it sinks */
                const int32_t in=own%1300,up=in<260?ease(in,0,260)*9/256:9-(in-260)*9/1040;
                const int32_t x=((own/160+i*46)%160)-16;
                put(f,who,side?x:112-x,8+(i*23+(int32_t)(d>>9)%9)%42-up-scare/3,in<260,side);
            }else{ /* round and round on its own way, by air or by water */
                const int32_t pace=who==WHITE?1:who==SLIP||who==COPE||who==GERM?2:who==FLUTTER?3:who==HUM?5:6,a=own*pace+(int32_t)(d&65535u),b=own*(pace+1)+(int32_t)(d>>16);
                const int32_t wide=who==GNAT?20:46,x0=who==GNAT?(side?96:30):58,y0=who==GNAT?16:26,high=who==GNAT?11:20;
                const int32_t x=x0+rs(wide+scare,a)+rs(6,b*2),y=y0+rs(high+scare/3,b)+rs(3,a*3);
                put(f,who,x,y,(own/(who==WHITE?700:who==SLIP?300:who==GERM?110:who==COPE?380:who==FLUTTER?190:60))&1,rc(16,a)>0);
            }
        }
    }
    /* Every half minute somebody comes to have a look at you. */
    calls(f,caller[model],(t+22000-(int32_t)(model%5u)*900)%31000);
}
