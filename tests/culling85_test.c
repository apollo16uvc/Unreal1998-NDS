#include "map_file.h"
#include "visibility_grid.h"
#include <assert.h>
#include <string.h>

static void compare(const Scene *s,const SceneCamera *camera,const uint32_t *packed){
    uint16_t old[SCENE_DRAW_LIMIT],fast[SCENE_DRAW_LIMIT];
    const uint8_t *protected=s->node_mask?s->node_mask+520:NULL;
    uint8_t alpha[256]={0};
    for(unsigned i=3;i<256;i+=9)alpha[i]=1;
    SceneStats a=scene_occluded(s,camera,old,protected,alpha);
    SceneStats b=scene_occluded_packed(s,camera,fast,protected,alpha,packed);
    assert(a.drawn==b.drawn && a.visited==b.visited && a.omitted==b.omitted);
    assert(a.vertices==b.vertices && a.zones==b.zones);
    assert(a.source_triangles==b.source_triangles && a.omitted_source_triangles==b.omitted_source_triangles);
    assert(!memcmp(old,fast,a.drawn*sizeof(*old)));
}
int main(void){
    const char *path[]={"build/nitrofs/maps/vortex.uds","build/nitrofs/maps/nyleve.uds"};
    for(unsigned level=0;level<2;level++){
        MapFile map;
        assert(map_file_load(&map,path[level]));
        Scene s=map.scene;
        scene_occlusion_reset();
        VisibilityGrid grid={0};
        if(!level)assert(grid_load(&grid,"build/nitrofs/maps/vortex.pvs",&s));
        uint32_t *packed=malloc(s.triangle_count*sizeof(*packed));
        assert(!scene_pack_culling(&s,NULL));
        assert(scene_pack_culling(&s,packed));
        SceneCamera camera;
        scene_reset(&s,&camera);
        scene_set_view_height(160);
        for(unsigned i=0;i<1200;i++){
            const int16_t *pos=map.actors[(i*71)%map.actor_count].position;
            for(int j=0;j<3;j++)camera.position[j]=pos[j]+(int)((i*(j+5))%17)-8;
            camera.yaw=(int)((i*4153)&32767);
            camera.pitch=(int)((i*73)%11000)-5500;
            s.node_mask=i%2?grid_mask(&grid,camera.position):NULL;
            s.draw_limit=i%3?1800:300;
            s.draw_vertex_limit=i%4?5700:1300;
            compare(&s,&camera,packed);
        }
        if(!level){
            for(int y=-3890;y<=-2660;y+=5){
                camera=(SceneCamera){{1805,y,1016},9542,6,0};
                s.node_mask=grid_mask(&grid,camera.position);
                compare(&s,&camera,packed);
            }
        }
        printf("PASS %s identical ordered face lists and budgets at %d poses\n",path[level],level?1200:1447);
        free(packed);
        grid_close(&grid);map_file_unload(&map);
    }
}
