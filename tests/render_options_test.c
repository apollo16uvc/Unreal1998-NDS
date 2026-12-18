#include "scene.h"
#include "render_options.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    static const short triangles[][9]={{-20,-10,-100,20,-10,-100,0,10,-100},{-20,-10,100,20,-10,100,0,10,100},{30,-10,-100,60,-10,-100,45,10,-100},{-20,-10,-110,20,-10,-110,0,10,-110}};
    static const SceneTree tree[]={{{-20,-10,-110},{60,10,100},0,4,0}};
    static const SceneFace faces[]={{{0,0,16384},-100},{{0,0,-16384},-100},{{0,0,-16384},100},{{0,0,16384},-110}};
    static const unsigned char flags[]={0,0,0,2};
    Scene scene={.triangles=triangles,.tree=tree,.faces=faces,.flags=flags,.triangle_count=4,.tree_count=1,.near_clip=4,.far_clip=500};
    SceneCamera camera={0};uint16_t out[SCENE_DRAW_LIMIT];SceneStats s=scene_visible(&scene,&camera,out);
    assert(s.drawn==(RENDER_CPU_CULL?1u:3u));
    scene.draw_limit=1;scene.draw_vertex_limit=3;s=scene_visible(&scene,&camera,out);assert(s.drawn==1 && s.vertices==3);
    printf("PASS renderer option culling=%d: visibility gates, intrinsic invisible materials and hardware submission caps\n",RENDER_CPU_CULL);
    return 0;
}
