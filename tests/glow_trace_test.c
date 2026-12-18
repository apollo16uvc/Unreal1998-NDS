/* Compile with scene.c, map_file.c, movers.c and player.c. Uses the retail collision tree. */
#include "movers.h"
#include "vortex_glow_trace.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    MapFile m={0};
    assert(map_file_load(&m,"build/nitrofs/maps/vortex.uds"));
    const int32_t eye[3]={-3315,-5599,2715},arc[3]={-2902,-5356,3627};
    SceneHit hit;
    assert(scene_trace(&m.scene,eye,arc,&hit) && hit.position[2]==2803);
    assert(glow_world_clear(&m.scene,eye,arc));
    assert(!glow_world_clear(&m.scene,eye,(int32_t[]){-3315,-5599,2810}));
    assert(!glow_world_clear(&m.scene,eye,(int32_t[]){-3315,-5599,9000}));
    assert(!glow_world_clear(&m.scene,(int32_t[]){3089,-2964,-100},(int32_t[]){4189,-3214,1000}));
    assert(glow_world_clear(&m.scene,(int32_t[]){3089,-3464,-100},(int32_t[]){4189,-3214,1000}));
    /* Both angled panes, the upper collision panel, and a solid post. */
    for(int x=-4000;x<=-2600;x+=700){
        int from[]={x,-5100,2400},to[]={x,-5100,3400};
        assert(scene_trace(&m.scene,from,to,&hit));
        assert(glow_world_clear(&m.scene,from,to));
    }
    assert(!glow_world_clear(&m.scene,(int[]){-3800,-5600,2400},(int[]){-3800,-5600,3400}));
    Movers movers;
    assert(movers_init(&movers,&m));
    unsigned actor;
    const int display[]={-5539,-1950,6723},lamp[]={-4256,-1736,4413};
    assert(movers_trace(&movers,display,lamp,&hit,&actor) && actor==438);
    assert(!movers_trace_opaque(&movers,display,lamp,&hit,&actor));
    movers_release(&movers);
    map_file_unload(&m);
    puts("PASS observation pane, solid wall behind pane and fan room occlusion");
}
