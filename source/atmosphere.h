#ifndef ATMOSPHERE_H
#define ATMOSPHERE_H
#include "view_range.h"

/* Blend the camera medium, not the player body. A reversal at the water
 * line must start where the previous frame left off. Time is in VBlanks. */
enum { AIR_TICKS=18, DIVE_TICKS=12 };
typedef struct {
    unsigned tick,day,wet,rgb;
    int valid;
} Atmosphere;

static inline unsigned air_step(unsigned value,unsigned target,unsigned dt){
    if(value<target)return dt>=target-value?target:value+dt;
    return dt>=value-target?target:value-dt;
}
static inline unsigned air_mix(unsigned a,unsigned b,unsigned t,unsigned scale){
    return (a*(scale-t)+b*t+scale/2)/scale;
}
static inline unsigned air_color(unsigned a,unsigned b,unsigned t,unsigned scale){
    unsigned rgb=0;
    for(int k=0;k<15;k+=5)
        rgb|=air_mix((a>>k)&31,(b>>k)&31,t,scale)<<k;
    return rgb;
}
static inline void air_update(Atmosphere *a,unsigned tick,int sun,int water){
    unsigned dt=a->valid?tick-a->tick:AIR_TICKS;
    a->tick=tick;
    if(!water || !a->valid)a->day=air_step(a->day,sun?AIR_TICKS:0,dt);
    a->wet=air_step(a->wet,water?DIVE_TICKS:0,dt);
    unsigned air=air_color(6+8*32+10*1024,15+20*32+22*1024,a->day,AIR_TICKS);
    a->rgb=air_color(air,3+12*32+15*1024,a->wet,DIVE_TICKS);
    a->valid=1;
}
static inline unsigned valley_shift(unsigned wet,int range){
    /* Widen the lookup window as the water starts to obscure nearby
     * geometry. In dry air reserve the fine depth codes for the ridges. */
    if(wet>=9)return 6;
    if(wet>=5)return 7;
    if(wet)return 8;
    return range<RANGE_FAR?9:10;
}
static inline unsigned water_density(unsigned near_z,unsigned bias,unsigned step,unsigned i){
    if(!i)return 0;
    unsigned denom=bias+(31-i)*step;
    if(!denom)return 126;
    unsigned depth=32768*near_z/denom;
    if(depth<=96)return 0;
    if(depth>=2000)return 126;
    /* Half extinction at about 500 NyLeve units. Saturate gradually
     * so nearby fish and the return path to the surface stay readable. */
    unsigned d=depth-96;
    return 131*d*d/(d*d+400*400);
}
#endif
