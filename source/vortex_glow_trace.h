#ifndef VORTEX_GLOW_TRACE_H
#define VORTEX_GLOW_TRACE_H
#include "scene.h"
/* The Vortex observation cell has three front panes (material 19)
 * with invisible collision brushes continuing above the glass (16).
 * Coordinates below are in the collision planes' x,z basis. Allow
 * rounding at the near face but never widen the opening into a post. */
static int glow_world_clear(const Scene *scene,const int32_t start[3],const int32_t end[3]){
    SceneHit hit;
    if(!scene_trace(scene,start,end,&hit))return 1;
    const int32_t *p=hit.position;
    if(p[1]<=-5826 || p[1]>=-4884)return 0;
    int slope,low,high,front,back;
    if(p[0]>-3726 && p[0]<-2902){
        slope=0;low=-3726;high=-2902;front=2803;back=2825;
    }else if(p[0]>-4138 && p[0]<-3843){
        slope=1;low=-4138;high=-3843;front=-1029;back=-1005;
    }else if(p[0]>-2784 && p[0]<-2490){
        slope=-1;low=-2784;high=-2490;front=5600;back=5624;
    }else return 0;
    int plane=p[2]+slope*p[0];
    int from=start[2]+slope*start[0],to=end[2]+slope*end[0];
    if(plane<front-2 || plane>front+2 || from>=front || to<=back)return 0;
    int32_t out[3];
    for(int k=0;k<2;k++)
        out[k]=start[k]+(end[k]-start[k])*(back-from)/(to-from);
    out[2]=back-slope*out[0];
    return out[0]>low && out[0]<high && out[1]>-5826 && out[1]<-4884 &&
           !scene_trace(scene,out,end,&hit);
}
#endif
