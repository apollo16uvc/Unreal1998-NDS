/* Uncapped conservative visibility reference; never submitted to DS hardware. */
#include "map_file.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    if(argc!=7)return 2;
    MapFile m;assert(map_file_load(&m,"build/campaign/vortex/Vortex2.uds"));
    SceneCamera c={.position={atoi(argv[1]),atoi(argv[2]),atoi(argv[3])},.yaw=atoi(argv[4]),.pitch=atoi(argv[5])};
    m.scene.far_clip=(int)((int64_t)atoi(argv[6])*m.unit_scale_q16/65536);m.scene.draw_limit=m.scene.draw_vertex_limit=0;
    uint16_t *ids=malloc(SCENE_DRAW_LIMIT*sizeof(*ids));assert(ids);SceneStats s=scene_visible(&m.scene,&c,ids);assert(!s.omitted);
    assert(fwrite(&s.drawn,4,1,stdout)==1);assert(fwrite(ids,2,s.drawn,stdout)==s.drawn);
    free(ids);map_file_unload(&m);return 0;
}
