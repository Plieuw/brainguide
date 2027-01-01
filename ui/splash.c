/* SPDX-License-Identifier: GPL-3.0-only */
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops","no-tree-loop-im","no-move-loop-invariants","no-schedule-insns2") /* room for the sound */
#include "splash.h"
#include "canvas.h"
#include "guests.h"
/* The programme, in milliseconds. */
enum {WHOLE=1300,NAME=900,MAKER=1900,DUSK=4300,DARK=4950,OVER=5000};
typedef const char *const picture;
static uint32_t dice(uint32_t n){n=(n^61u)*2654435761u;n^=n>>15;n*=0x85ebca6bu;return n^(n>>13);}
/* Three pixels thick, so that there is room for a light and a dark side. */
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
/* One microbe for every pixel of the brain. They come in spirals and settle, and there it
 * is, in the round: lit from the left above, turning a little, and swimming with its
 * nerves the way a jellyfish does. */
static void swarm(uint8_t *f,int32_t t){
    const int32_t alive=ease(t,WHOLE-500,WHOLE),ox=40,oy=2+rs(2,t*48)*alive/256,turn_=rs(3600,t*27)*alive/256,c=C(turn_),sn=S(turn_);
    if(alive)for(int32_t i=0;i<7;++i){ /* nerves first, they hang behind it */
        int32_t x=ox+12+i*5,y=oy+21+(i>4?3:0);
        for(int32_t k=1;k<6;++k){
            const int32_t x1=x+rs(3,t*70-k*9000+i*7000)*alive/256,y1=y+(5+(i&1))*alive/256;
            if(y1>52)break;                                     /* not through the name of the maker */
            bg_line(f,x,y,x1,y1);x=x1;y=y1;
        }
    }
    if(alive)for(int32_t y=0;y<31;++y){ /* the grey between the folds */
        int32_t from=48,to=-1;for(int32_t x=0;x<48;++x)if((brain[y][x>>3]>>(x&7))&1u){if(x<from)from=x;to=x;}
        for(int32_t x=from;x<=to;++x){
            const int32_t u=(x-24)*256/25,w=(y-13)*256/17,near_=256-(u*u+w*w)/512;
            bg_ink(f,ox+x,oy+y,lim((near_*46-u*30-w*34)/256*alive/256,0,44));
        }
    }
    uint32_t k=0;
    for(int32_t y=0;y<31;++y)for(int32_t x=0;x<48;++x){
        if(!((brain[y][x>>3]>>(x&7))&1u))continue;
        const uint32_t d=dice(++k);const int32_t late=(int32_t)(d&255u);
        const int32_t r=(256-ease(t,late-200,WHOLE-255+late))*(40+(int32_t)(d>>25))/256,turn=(int32_t)(d>>9&65535u)+t*30;
        const int32_t u=x-24,w=(y-13)*3/2,round=576-u*u-w*w,deep=round>0?round/26:0; /* the folds in front move, the edge stays */
        const int32_t px=ox+(round>0?(u*c+deep*sn)/16384+24:x);
        bg_dot(f,px+rc(r,turn),oy+y+rs(r*2/3,turn+(int32_t)(d>>20&4095u)),1);
        if(alive&&!r)bg_dot(f,px+1,oy+y+1,0);                  /* folds are deep */
    }
}
/* The name comes up through the water, one letter after the other, as round as
 * everything else here and lit from the same side; a gleam goes over it once. */
static void name(uint8_t *f,int32_t t){
    for(int32_t i=0;i<10;++i){
        const int32_t up=ease(t,NAME+i*60,NAME+700+i*60);if(!up)continue;
        picture *const rows=letters[word[i]];
        const int32_t x=4+i*12,y=66-28*up/256+rs(1,t*30-i*7000),at=(t-NAME-900)/9;
        for(int32_t pass=0;pass<2;++pass)for(int32_t j=0;j<14;++j)for(int32_t k=0;k<10;++k)if(rows[j][k]=='#'){
            if(!pass){for(int32_t q=0;q<9;++q)bg_dot(f,x+k+q%3-1,y+j+q/3-1,0);continue;}
            const int32_t far=mag(x+k+j/2-at);
            bg_ink(f,x+k,y+j,j&&k&&rows[j-1][k]=='#'&&rows[j][k-1]=='#'?lim(68-j*2-k*2+(far<20?(20-far)*2:0),32,64):64); /* its lit edge is white */
        }
    }
}
/* And the maker, where the name of a model stands later on. */
static void maker(uint8_t *f,int32_t t){
    static const char says[]="by PLIEUWSKI";
    for(int32_t i=0;i<12;++i){
        if(t<MAKER+i*45)return;
        for(int32_t g=0;g<10;++g)if(alphabet[g]==says[i])for(int32_t k=0;k<5;++k)for(int32_t j=0;j<7;++j)
            if((glyph[g][k]>>j)&1)bg_dot(f,28+i*6+k,55+j,1);
    }
}
/* It gets dark, from the outside in, through every shade there is. */
static void dusk(uint8_t *f,int32_t t){
    if(t<DUSK)return;
    const int32_t left=256-ease(t,DUSK,DARK);
    for(int32_t y=0;y<64;++y)for(int32_t x=0;x<128;++x){
        const int32_t dx=mag(x-64),dy=mag(y-32),far=dx>dy?dx+dy*3/8:dy+dx*3/8;
        if(t>=DARK||bg_raster(x,y)>=(t>DARK-120?(DARK-t)/2:64)+lim(24-far,-200,0)*(256-left)/90)bg_dot(f,x,y,0);
    }
}
int bg_splash_draw(uint8_t frame[1024],uint32_t ms){
    for(unsigned i=0;i<1024u;++i)frame[i]=0;
    if(ms>=OVER)return 0;
    const int32_t t=(int32_t)ms;
    bg_guests_pass(frame,0,130,t*2,0);                         /* a volvox rolls by, and a copepod after it */
    bg_guests_pass(frame,2,130,(t-1500)*2,0);
    swarm(frame,t);name(frame,t);maker(frame,t);dusk(frame,t);
    return 1;
}
