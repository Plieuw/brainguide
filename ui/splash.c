/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef __arm__
#pragma GCC optimize("Os")
#endif
#include "splash.h"
#include "raster.h"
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
/* Print a dot in a shade, 0 dark to 64 white. */
static void ink(uint8_t *f,int32_t x,int32_t y,int32_t shade){dot(f,x,y,shade>bg_raster(x,y));}
/* One gnat for every pixel of the brain. They come in spirals and settle, and there it
 * is, in the round: lit from the left above, turning a little, and swimming with its
 * nerves the way a jellyfish does. Then they leave in all directions. */
static void swarm(uint8_t *f,int32_t t,int32_t run,int32_t ox){
    if(t>=BURST+1100||ox<-70||ox>150)return;
    const int32_t alive=ease(t,BUG,BUG+500)*(256-ease(t,BURST-250,BURST))/256;
    const int32_t stroke=rs(3,t*(run?95:55)),oy=11+stroke*alive/256,turn_=(rs(3600,t*27)*alive)/256,c=rc(16384,turn_),sn=rs(16384,turn_);
    if(alive>0){ /* nerves first, they hang behind it, and trail when it goes somewhere */
        const int32_t trail=run&&t<BACK-300?9:0;
        for(int32_t i=0;i<7;++i){
            int32_t x=ox+12+i*5,y=oy+21+(i>4?3:0);
            for(int32_t k=1;k<6;++k){
                const int32_t x1=x+(trail*k/4+rs(3,t*80-k*9000+i*7000))*alive/256,y1=y+(5-trail/4+(i&1))*alive/256;
                line(f,x,y,x1,y1);x=x1;y=y1;
            }
        }
        for(int32_t y=0;y<31;++y){ /* the grey between the folds */
            int32_t from=48,to=-1;for(int32_t x=0;x<48;++x)if((brain[y][x>>3]>>(x&7))&1u){if(x<from)from=x;to=x;}
            for(int32_t x=from;x<=to;++x){
                const int32_t u=(x-24)*256/25,w=(y-13)*256/17,near_=256-(u*u+w*w)/512;
                ink(f,ox+x,oy+y,lim((near_*46-u*30-w*34)/256*alive/256,0,44));
            }
        }
    }
    uint32_t k=0;
    for(int32_t y=0;y<31;++y)for(int32_t x=0;x<48;++x){
        if(!((brain[y][x>>3]>>(x&7))&1u))continue;
        const uint32_t d=dice(++k);const int32_t late=(int32_t)(d&511u);
        int32_t away=256-ease(t,late,1000+late*4/5),turn=(int32_t)(d>>9&65535u)+t*22;
        if(t>BURST){const int32_t b=t-BURST-late/3;away=b>0?b*b/1100+b/8:0;turn=(int32_t)(d>>9&65535u)+b*9;}
        const int32_t r=away*(40+(int32_t)(d>>25))/256;
        const int32_t u=x-24,w=(y-13)*3/2,round=576-u*u-w*w,deep=round>0?round/26:0; /* the folds in front move, the edge stays */
        const int32_t px=round>0?(u*c+deep*sn)/16384+24:x;
        dot(f,ox+px+rc(r,turn),oy+y+rs(r*2/3,turn+(int32_t)(d>>20&4095u)),1);
        if(alive>0&&!r)dot(f,ox+px+1,oy+y+1,0);             /* folds are deep */
    }
    for(int32_t i=0;i<3&&alive>200;++i){ /* a thought or two */
        const uint32_t n=(uint32_t)(t/90+i*37),q=dice(n);const int32_t x=8+(int32_t)(q%32u),y=5+(int32_t)(q>>8)%12;
        if(q>>28<9u){dot(f,ox+x,oy+y,1);dot(f,ox+x+1,oy+y,1);dot(f,ox+x-1,oy+y,1);dot(f,ox+x,oy+y+1,1);dot(f,ox+x,oy+y-1,1);}
    }
}
/* It goes for a swim: in on the right while still going out on the left. */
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
        /* The light passes over them, and leaves their feet in the shade. */
        const int32_t at=(t/9)%260-40;
        for(int32_t j=5;j<14;++j)for(int32_t k=0;k<10;++k)if(letters[who][j][k]=='#'){
            const int32_t far=mag(x+k+j/2-at);
            if(bg_raster(x+k,y+j)>=lim(78-(j-4)*4+(far<22?(22-far)*2:0),0,64))dot(f,x+k,y+j,0);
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
/* It gets dark, from the outside in, through every shade there is; the one with the
 * exclamation mark goes last. */
static void dusk(uint8_t *f,int32_t t){
    if(t<IRIS)return;
    const int32_t left=256-ease(t,IRIS,DARK);
    for(int32_t y=0;y<64;++y)for(int32_t x=0;x<128;++x){
        const int32_t dx=mag(x-64),dy=mag(y-54),far=dx>dy?dx+dy*3/8:dy+dx*3/8;
        if(t>=DARK||bg_raster(x,y)>=(t>DARK-120?(DARK-t)/2:64)+lim(24-far,-200,0)*(256-left)/90)dot(f,x,y,0);
    }
}
int bg_splash_draw(uint8_t frame[1024],uint32_t ms){
    for(unsigned i=0;i<1024u;++i)frame[i]=0;
    if(ms>=OVER)return 0;
    const int32_t t=(int32_t)ms;
    grass(frame,t);thinker(frame,t);garden(frame,t);name(frame,t);banner(frame,t);latecomer(frame,t);dusk(frame,t);
    return 1;
}
/* ------------------------------------------------------ in the models --- */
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
/* The ball, turning. */
static void globe(uint8_t *f,const eye_ *e,int32_t x,int32_t y,int32_t R,int32_t roll){
    const int32_t n=26;const solid_ m=seen(e,x,y,0);const int32_t d=lim(e->far+m.z,40,2000),r=R*100/d;
    for(int32_t b=-r;b<=r;++b)for(int32_t a=-r;a<=r;++a)if(a*a+b*b<=r*r+r/2)dot(f,m.x+a,m.y+b,a*a+b*b>(r-1)*(r-1)+(r-1)/2);
    for(int32_t i=0;i<n;++i){ /* evenly over a sphere, like the seeds of a sunflower */
        const int32_t v=(2*i+1-n)*64/n,q=root(4096-v*v),u=rc(q,i*40503),w=rs(q,i*40503);
        const int32_t a=(u*rc(256,roll)-v*rs(256,roll))/256,b=(u*rs(256,roll)+v*rc(256,roll))/256;
        const solid_ in=seen(e,x+a*R/64,y+b*R/64,w*R/64);if(in.z>=m.z)continue;
        dot(f,in.x,in.y,1);if(i%3==0){dot(f,in.x+1,in.y,1);dot(f,in.x+1,in.y+1,1);}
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
/* A beetle on the ground (y 0), backwards and head down, pushing its ball with its
 * hind legs. */
static void beetle(uint8_t *f,const eye_ *e,int32_t t){
    static const int8_t b[6][4]={{-25,-4,3,5},{-18,-7,6,9},{-10,-10,8,12},{2,-14,10,14},{13,-18,9,12},{21,-20,2,4}};
    const int32_t roll=t*22;
    if(e->s>0)globe(f,e,43,-16,16,roll);
    for(int32_t pass=0;pass<2;++pass){
        const int32_t s=(e->c<0)==pass?1:-1,g=rs(4,t*150+(s>0?0:32768)),up=lim(rc(4,t*150+(s>0?0:32768)),0,4);
        if(pass){
            hull(f,e,b,6);band(f,e,-9,b[2][1],8,12);band(f,e,-18,b[1][1],6,9);
            for(int32_t i=2;i<5;++i)stick(f,e,b[i][0],b[i][1]-b[i][2],0,b[i+1][0],b[i+1][1]-b[i+1][2],0); /* where the wing cases meet */
            stick(f,e,-23,-6,0,-29,-14,0);
        }
        const int8_t front[3][3]={{-14,(int8_t)(b[1][1]+3),8},{-20,-9,17},{(int8_t)(-24+g),(int8_t)-up,20}};chain(f,e,front,3,s);
        const int8_t middle[3][3]={{-3,-6,11},{-5,-13,21},{(int8_t)(-6-g),(int8_t)(up-4),25}};chain(f,e,middle,3,s);
        const int8_t hind[3][3]={{12,-13,9},{21,-27,16},{(int8_t)(31+g/2),(int8_t)(-27+g),8}};chain(f,e,hind,3,s);
        if(pass&&e->far<200){const solid_ o=seen(e,-23,b[0][1]-2,5*s);disc(f,o.x,o.y,1,1);}
    }
    if(e->s<=0)globe(f,e,43,-16,16,roll);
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
static void round_you(uint8_t *f,int32_t t){
    if(t>=15000)return;
    const int32_t part=t*1000/15000,on=part<240?part:part<760?240:part-520,a=lim(part-240,0,520)*65536/520;
    const int32_t x=(on-240)*250/240+rs(78,a),far=180+rc(78,a);
    const eye_ e={64+x*100/far,28+31*100/far,far,rc(16384,a),rs(-16384,a)}; /* who rolls a ball goes tail first */
    beetle(f,&e,t);
}
void bg_guests_draw(uint8_t f[1024],unsigned model,uint32_t ms){
    const int32_t t=(int32_t)((ms+80000u)%120000u);
    if(model==28u)round_you(f,t);else if(model==24u)leaps(f,t);
}
