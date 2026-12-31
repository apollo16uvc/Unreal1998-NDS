#ifndef MIP_LEVEL_H
#define MIP_LEVEL_H
#include "scene.h"

/* A 90 degree view projects one world unit to 128/depth pixels. UVs
 * have four fractional bits. Use the longer of the two authored spans
 * for each domain so thin triangles don't select a mip on a tiny edge. */
static inline unsigned mip_distance(const int16_t p[9],const int16_t uv[6]){
    unsigned span=0,texels=0;
    for(unsigned a=0;a<2;a++)for(unsigned b=a+1;b<3;b++){
        for(unsigned j=0;j<3;j++){
            int delta=p[3*a+j]-p[3*b+j];
            unsigned d=delta<0?-delta:delta;
            if(d>span)span=d;
        }
        for(unsigned j=0;j<2;j++){
            int delta=uv[2*a+j]-uv[2*b+j];
            unsigned d=delta<0?-delta:delta;
            if(d>texels)texels=d;
        }
    }
    if(!span || !texels)return 0;
    unsigned match=span*(128*16)/texels;
    return match<96?96:match>16383?16383:match;
}

/* Approximate Euclidean range to the closest point of the face bounds.
 * Centre distance can blur a floor underfoot. View rotation alone must
 * never change the level. */
static inline unsigned mip_range(const SceneBounds *b,const int32_t *eye){
    unsigned sum=0,largest=0;
    for(int k=0;k<3;k++){
        int lo=b->low[k]-eye[k],hi=eye[k]-b->high[k];
        unsigned d=lo>0?lo:hi>0?hi:0;
        sum+=d;
        if(d>largest)largest=d;
    }
    return largest+((sum-largest)>>2);
}

/* Enter at 1.5 and 3 texels per pixel, leave at 1.25 and 2.5.
 * Allow both levels to change at once on teleports. */
static inline unsigned mip_choose(unsigned range,unsigned match,unsigned previous){
    if(!match)return 0;
    if(range*2>=match*(previous==2?5:6))return 2;
    return range*4>=match*(previous?5:6);
}
#endif
