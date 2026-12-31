#include "scene.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Visit the expendable branch first. The protected quad and the nearby
 * wall need to displace earlier candidates under either hardware limit. */
int main(void){
    SceneTree node={.low={-50,-50,-8000},.high={50,50,-40},.count=6};
    SceneBounds bounds[6];
    uint8_t flags[]={0,16,0,0,16,0},bits[]={1u<<4};
    int depth[]={7000,6000,3000,4000,7800,50};
    for(int i=0;i<6;i++)bounds[i]=(SceneBounds){{-20,-20,-depth[i]},{20,20,-depth[i]}};
    Scene s={.tree=&node,.tree_count=1,.triangle_count=6,.bounds=bounds,.flags=flags,.near_clip=2,.far_clip=9000};
    SceneCamera c={0};
    uint16_t ids[SCENE_DRAW_LIMIT];
    for(unsigned p=1;p<=6;p++)for(unsigned v=3;v<=20;v++){
        s.draw_limit=p;s.draw_vertex_limit=v;
        SceneStats a=scene_occluded(&s,&c,ids,bits,NULL);
        unsigned seen=0,total=0;
        for(unsigned j=0;j<a.drawn;j++){
            unsigned id=ids[j];
            assert(id<6 && !(seen&(1u<<id)));
            seen|=1u<<id;
            total+=3+!!(flags[id]&16);
        }
        assert(total==a.vertices && total<=v && a.drawn<=p);
        assert(a.drawn+a.omitted==6 && a.source_triangles+a.omitted_source_triangles==8);
        if(p>=2 && v>=7)assert((seen&48)==48);
        if(a.omitted && p>=2 && v>=7)assert(a.protected_count==2);
    }
    s.draw_limit=1;s.draw_vertex_limit=4;
    assert(scene_visible(&s,&c,ids).drawn==1 && ids[0]==5);
    /* A distant roof outranks tiny details without displacing either
     * the foreground or the PVS sample. Exercise both independent caps. */
    node.low[0]=bounds[0].low[0]=-1024;
    node.high[0]=bounds[0].high[0]=1024;
    for(int pass=0;pass<2;pass++){
        s.draw_limit=pass?3:6;s.draw_vertex_limit=pass?20:10;
        SceneStats a=scene_occluded(&s,&c,ids,bits,NULL);
        assert(a.drawn==3 && a.protected_count==2 && ids[2]==0);
    }
    puts("PASS late surfaces, both limits, no grid, unique IDs and accounting");
}
