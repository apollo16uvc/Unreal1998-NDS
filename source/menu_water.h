#ifndef MENU_WATER_H
#define MENU_WATER_H
#include "../prebuilt/menu79.h"

/* MenuGr.Menu2 uses a WetTexture over rmetal. Bound the ARM9 work to
 * small fields around the active drips. Two staggered half-resolution
 * planes drive horizontal refraction, as in UnFractal.cpp. */
enum { TAP_COUNT=sizeof(menu_taps)/sizeof(menu_taps[0]), POND=24, LIFE=21, PONDS=6, PATCHES=2048 };
typedef struct {
    u8 height[2][POND][POND];
    int x,y,age;
} MenuDrop;
typedef struct {
    MenuDrop wave[PONDS];
    unsigned random,parity,changed;
    u16 undo[PATCHES];
    u8 phase[TAP_COUNT];
} MenuWater;

static void menu_water_init(MenuWater *w){
    w->random=1998;
    for(unsigned i=0;i<TAP_COUNT;i++)w->phase[i]=menu_taps[i].phase;
}
static void menu_water_tick(MenuWater *w){
    w->parity^=1;
    for(unsigned i=0;i<TAP_COUNT;i++){
        unsigned rate=menu_taps[i].speed;
        w->phase[i]+=rate;
        if(w->phase[i]>rate)continue;
        w->random=w->random*1664525u+1013904223u;
        w->phase[i]=w->random>>24;
        int x=menu_taps[i].x,y=menu_taps[i].y;
        MenuDrop *slot=NULL;
        for(unsigned j=0;j<PONDS;j++){
            MenuDrop *p=w->wave+j;
            if(!slot && !p->age)slot=p;
            if(p->age && p->x==x && p->y==y){slot=p;break;}
        }
        if(!slot)continue;
        if(!slot->age)memset(slot->height,128,sizeof(slot->height));
        slot->x=x;slot->y=y;slot->age=1;
        slot->height[0][POND/2][POND/2]=menu_taps[i].depth;
        slot->height[1][POND/2][POND/2]=255-menu_taps[i].depth;
    }
}
// A page is already composed in tiles. Remember only the locations
// displaced by the last update, so the font is never redrawn per tick.
static inline unsigned texel(unsigned x,unsigned y){
    return (y>>3)*2048+(x>>3)*64+(y&7)*8+(x&7);
}
static inline unsigned ink(const u8 *data,unsigned i){
    return (data[i>>1]>>((i&1)*4))&15;
}
static inline void set_ink(u8 *data,unsigned i,unsigned c){
    unsigned shift=(i&1)*4;
    data[i>>1]=(data[i>>1]&~(15u<<shift))|(c<<shift);
}
static inline void refract_pixel(Screen *v,MenuWater *w,int x,int y,int slope){
    int displacement=((slope+1)*MENU_WAVE_AMP)/512;
    if(!displacement || (unsigned)y>=H || w->changed>=PATCHES)return;
    unsigned src=texel((x+displacement)&255,y),dst=texel(x&255,y);
    unsigned base=ink(v->art.panel,dst),new_ink=ink(v->art.panel,src);
    if(base==new_ink || ink(v->tiles,dst)!=base)return;
    w->undo[w->changed++]=dst;
    set_ink(v->tiles,dst,new_ink);
}
static void menu_water_draw(Screen *v,MenuWater *w){
    while(w->changed){
        unsigned index=w->undo[--w->changed];
        set_ink(v->tiles,index,ink(v->art.panel,index));
    }
    int odd=w->parity;
    for(unsigned k=0;k<PONDS;k++){
        MenuDrop *p=w->wave+k;
        if(!p->age)continue;
        int radius=p->age/2+2;
        if(radius>POND/2-2)radius=POND/2-2;
        int lo=POND/2-radius,hi=POND/2+radius;
        for(int j=lo;j<=hi;j++){
            const u8 *a=p->height[1-odd][j+odd-1],*b=p->height[1-odd][j+odd];
            u8 *dst=p->height[odd][j];
            int y=p->y+2*j-POND+odd;
            for(int i=lo;i<=hi;i++){
                int r=i+odd;
                int value=a[r-1]+a[r]+b[r-1]+b[r]-2*dst[i];
                int h=value/2+(value<256);
                dst[i]=h<0?0:h>255?255:h;
                int d=b[r]-a[r],c=b[r-1]-a[r-1],f=b[r-2]-a[r-2];
                // The four source samples are consecutive within a wrapped row.
                int e=r<3?0:b[r-3]-a[r-3];
                if(!(d|c|f|e))continue;
                int x=p->x+2*i-POND+odd;
                refract_pixel(v,w,x-1,y-1,(e+f+c+d)/2);
                refract_pixel(v,w,x,y-1,c+d);
                refract_pixel(v,w,x-1,y,f+d);
                refract_pixel(v,w,x,y,2*d);
            }
        }
        if(++p->age>LIFE)p->age=0;
    }
}
#endif
