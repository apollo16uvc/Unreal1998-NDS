#ifndef SURFACE_DETAIL_H
#define SURFACE_DETAIL_H
#include <stdint.h>
typedef struct {uint16_t primitive,patch;int16_t uv[8];} SurfaceDetail;
static inline const SurfaceDetail *surface_detail_find(const SurfaceDetail *rows,unsigned count,unsigned primitive) {
    unsigned lo=0,hi=count;
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(rows[mid].primitive<primitive)lo=mid+1;else hi=mid;}
    return lo<count && rows[lo].primitive==primitive ? rows+lo : 0;
}
#endif
