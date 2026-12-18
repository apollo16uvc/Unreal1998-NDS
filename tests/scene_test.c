#include "scene.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(void) {
    /* A half-space: X>0 is open, X<0 is solid. */
    const ScenePlane plane={.normal={16384,0,0},.back=-1,.front=-1,.csg=1};
    Scene s={.planes=&plane,.plane_count=1,.radius=20,.step=5};
    int32_t p[3]={100,0,0};
    assert(scene_open(&s,p,20));
    p[0]=10; assert(!scene_open(&s,p,20));
    p[0]=-100; assert(!scene_open(&s,p,0));
    p[0]=0; assert(!scene_open(&s,p,0));
    int32_t start[3]={100,0,0},end[3]={-100,0,0};
    SceneHit hit;
    assert(scene_trace(&s,start,end,&hit));
    assert(hit.position[0]==0 && hit.fraction==32768 && hit.normal[0]==16384);
    end[0]=200; assert(!scene_trace(&s,start,end,&hit));
    SceneCamera c={.position={100,0,0},.yaw=24576};
    for (int i=0;i<100;i++) scene_tick(&s,&c,1,0,0,0,0);
    assert(c.position[0]>=20 && c.position[0]<30);
    int32_t old=c.position[0];
    c.paused=1;
    scene_tick(&s,&c,-1,0,0,100,100);
    assert(c.position[0]==old && c.yaw==24576);
    /* The BSP split is broader than a finite solid leaf hull. A box can
     * overlap the split yet pass the hull's edge; contact is nonpenetrating. */
    const SceneHull hull={.first=0,.count=2,.bounds={{-100,-100,-100},{0,100,100}}};
    const SceneHullPlane hull_planes[]={
        {.normal={16384,0,0},.distance=0},
        {.normal={0,16384,0},.distance=10}
    };
    const uint16_t mapping[]={0};
    s.hulls=&hull;s.hull_planes=hull_planes;s.plane_hulls=mapping;
    s.hull_count=1;s.hull_plane_count=2;
    int32_t extent[3]={20,20,20};
    p[0]=10;p[1]=0;p[2]=0;assert(!scene_box_open(&s,p,extent));
    p[1]=30;assert(scene_box_open(&s,p,extent));
    p[1]=29;assert(!scene_box_open(&s,p,extent));
    p[1]=0;p[0]=20;assert(scene_box_open(&s,p,extent));
    /* Camera at origin looking down -Z; only triangle zero is in view. */
    const short triangles[][9]={
        {-100,-100,-1000,100,-100,-1000,0,100,-1000},
        {-100,-100,1000,100,-100,1000,0,100,1000},
        {2900,-100,-1000,3100,-100,-1000,3000,100,-1000}
    };
    const SceneTree tree={.low={-100,-100,-1000},.high={3100,100,1000},.first=0,.count=3};
    s=(Scene){.triangles=triangles,.triangle_count=3,.tree=&tree,.tree_count=1,.near_clip=20,.far_clip=2000};
    c=(SceneCamera){0};
    uint16_t selected[SCENE_DRAW_LIMIT];
    SceneStats stats=scene_visible(&s,&c,selected);
    assert(stats.drawn==1 && selected[0]==0 && !stats.omitted);
    c.yaw=16384;
    stats=scene_visible(&s,&c,selected);
    assert(stats.drawn==1 && selected[0]==1);
    c.yaw=0; s.far_clip=500;
    assert(scene_visible(&s,&c,selected).drawn==0);
    enum { crowded_count=SCENE_DRAW_LIMIT+49 };
    short (*crowded)[9]=calloc(crowded_count,sizeof(*crowded));
    assert(crowded);
    for (int i=0;i<crowded_count;i++) memcpy(crowded[i],triangles[0],sizeof(crowded[i]));
    SceneTree crowded_tree=tree;
    crowded_tree.count=crowded_count;
    s.triangles=(const short (*)[9])crowded;
    s.triangle_count=crowded_count; s.tree=&crowded_tree; s.far_clip=2000;
    stats=scene_visible(&s,&c,selected);
    assert(stats.drawn==SCENE_DRAW_LIMIT && stats.omitted==crowded_count-SCENE_DRAW_LIMIT);
    for (unsigned i=0;i<stats.drawn;i++) assert(selected[i]==i);
    free(crowded);
    puts("PASS: original BSP half-space rules, sphere radius, wall stop, pause, frustum and far plane");
}
