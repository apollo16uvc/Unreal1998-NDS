#include "scene.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    enum { count=2049 };
    static uint8_t flags[count];
    static SceneBounds bounds[count];
    static uint16_t ids[count];
    SceneTree node={.low={-1,-1,-101},.high={1,1,-99},.count=count};
    Scene scene={.tree=&node,.tree_count=1,.triangle_count=count,.flags=flags,
        .bounds=bounds,.near_clip=1,.far_clip=1000};
    for(int i=0;i<count;i++)bounds[i]=(SceneBounds){{-1,-1,-101},{1,1,-99}};
    SceneCamera cam={0};
    ids[2048]=0xffff;
    SceneStats a=scene_visible(&scene,&cam,ids);
    assert(a.drawn==2048 && a.vertices==6144 && a.omitted==1 && ids[2048]==0xffff);
    memset(flags,16,sizeof(flags));
    a=scene_visible(&scene,&cam,ids);
    assert(a.drawn==1536 && a.vertices==6144 && a.omitted==513);
    scene.draw_limit=1900;scene.draw_vertex_limit=5800;
    a=scene_visible(&scene,&cam,ids);
    assert(a.drawn==1450 && a.vertices==5800);
    puts("PASS full triangle and quad buffers, extra primitive rejected, per-pass reservations");
}
