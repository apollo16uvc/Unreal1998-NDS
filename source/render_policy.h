#ifndef RENDER_POLICY_H
#define RENDER_POLICY_H
#include <stdint.h>

/* Q8 smoothstep with exact endpoints, for both temporal and spatial fades. */
static inline unsigned lens_gain(unsigned value,unsigned limit){
    if(value>=limit)return 256;
    unsigned t=value*256/limit;
    return (t*t*(768-2*t)+32768)>>16;
}
static inline unsigned lens_step(unsigned old,int clear,unsigned ticks,unsigned peak){
    if(ticks>5)ticks=5;
    if(!clear)return old>ticks?old-ticks:0;
    return old+ticks>peak?peak:old+ticks;
}
/* Skins with a reserved cutout index in the NyLeve bank. Mixed-material
 * strips and their reduced meshes must agree at the silhouettes. */
static inline int ny_cutout(unsigned key){
    switch(key>>4){
        case 13:case 16:case 20:case 21:case 26:case 29:case 34:case 37:return 1;
        default:return (key&4)!=0;
    }
}
enum { FX_LIMIT=56, FX_BASE=4, BLEND_CAP=384 };
typedef struct {int depth;uint16_t index,key;} BlendEntry;
/* Stable far-to-near order. Preserve stream order at equal depth. */
static inline void blend_insert(BlendEntry *queue,unsigned n,BlendEntry item){
    while(n && queue[n-1].depth<item.depth){
        queue[n]=queue[n-1];
        n--;
    }
    queue[n]=item;
}
#endif
