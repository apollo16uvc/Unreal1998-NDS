#ifndef SUBMIT_MATH_H
#define SUBMIT_MATH_H
#include <stdint.h>
/* Divide both signed UV lanes by two with C truncation toward zero.
 * Round negative odd values up before toggling the sign bit. The two
 * magnitudes never exceed 0x8000, so neither lane spills into the other. */
static inline uint32_t submit_half_uv(uint32_t uv){
    uint32_t bias=(uv>>15)&uv&0x00010001u;
    return (((uv>>1)&0x7fff7fffu)+bias)^(uv&0x80008000u);
}
static inline void submit_pose(short (*out)[3],const short (*a)[3],const short (*b)[3],
                               const short (*old)[3],unsigned n,int mix,int tween){
    if(tween==4096){
        if(!mix || a==b || mix==4096){
            __builtin_memcpy(out,mix==4096?b:a,n*sizeof(*out));
            return;
        }
        for(unsigned v=0;v<n;v++)for(int k=0;k<3;k++)
            out[v][k]=a[v][k]+(b[v][k]-a[v][k])*mix/4096;
        return;
    }
    for(unsigned v=0;v<n;v++)for(int k=0;k<3;k++){
        int p=a[v][k]+(b[v][k]-a[v][k])*mix/4096;
        out[v][k]=old[v][k]+(p-old[v][k])*tween/4096;
    }
}
#endif
