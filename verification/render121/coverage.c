/* Summarize NyLeve GPU candidate lists from probe.py. */
#include "map_file.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    MapFile m={0};
    assert(map_file_load_resident(&m,"build/nitrofs/maps/nyleve.uds"));
    char name[64];
    int32_t p[3];
    int yaw,pitch;
    unsigned n;
    puts("view,world,near,prominent_distant");
    while(scanf("%63s%d%d%d%d%d%u",name,p,p+1,p+2,&yaw,&pitch,&n)==7){
        unsigned near=0,distant=0;
        for(unsigned j=0;j<n;j++){
            unsigned id;
            assert(scanf("%u",&id)==1 && id<m.scene.triangle_count);
            const SceneBounds *b=m.scene.bounds+id;
            unsigned d=scene_box_distance(b,p);
            near+=d<SCENE_NEAR_BAND;
            distant+=d>=2*SCENE_NEAR_BAND && scene_prominent(b,d);
        }
        printf("%s,%u,%u,%u\n",name,n,near,distant);
    }
    map_file_unload(&m);
}
