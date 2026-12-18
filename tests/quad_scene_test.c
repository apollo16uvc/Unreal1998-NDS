#include "scene.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const int16_t tri[][9]={{-10,-10,-100,10,-10,-100,10,10,-100}};
    const uint8_t flags[]={16};
    const SceneBounds bounds[]={{{-10,-10,-100},{10,10,-100}}};
    const SceneTree tree[]={{{-10,-10,-100},{10,10,-100},0,1,0}};
    Scene scene={.triangles=tri,.flags=flags,.bounds=bounds,.tree=tree,.tree_count=1,.triangle_count=1,.near_clip=1,.far_clip=1000};
    SceneCamera camera={0};uint16_t out[SCENE_DRAW_LIMIT];
    scene.draw_vertex_limit=3;SceneStats stats=scene_visible(&scene,&camera,out);
    assert(!stats.drawn && stats.omitted==1 && !stats.vertices);
    scene.draw_vertex_limit=4;stats=scene_visible(&scene,&camera,out);
    assert(stats.drawn==1 && stats.vertices==4);
    uint8_t sparse_flags[]={48};const SceneQuad extra[]={{0,{-12,10,-100},{17,19}}};
    scene.flags=sparse_flags;scene.quads=extra;scene.quad_count=1;int16_t fourth[5];scene_fourth(&scene,0,fourth);
    assert(fourth[0]==-12 && fourth[1]==10 && fourth[2]==-100 && fourth[3]==17 && fourth[4]==19);
    const ScenePlane plane[]={{{16384,0,0},0,-1,-1,0}};
    const uint8_t zones[][2]={{1,2}};
    scene.planes=plane;scene.plane_count=1;scene.plane_zones=zones;
    int32_t center[]={-10,0,0},extent[]={2,2,2};
    assert(scene_box_zones(&scene,center,extent)==2);
    center[0]=10;assert(scene_box_zones(&scene,center,extent)==4);
    center[0]=0;assert(scene_box_zones(&scene,center,extent)==6);
    puts("PASS: quad vertex accounting; models crossing zone boundaries retain both zones");
}
