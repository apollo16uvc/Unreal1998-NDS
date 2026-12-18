#include "scene.h"
#include "bsp_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    SceneCamera c;
    scene_reset(&bsp_scene,&c);
    printf("Scene: %u planes, %u spatial nodes, spawn %d %d %d, yaw %d\n",
           bsp_scene.plane_count,bsp_scene.tree_count,c.position[0],c.position[1],c.position[2],c.yaw);
    assert(scene_open(&bsp_scene,c.position,bsp_scene.radius));
    uint16_t selected[SCENE_DRAW_LIMIT];
    SceneStats initial=scene_visible(&bsp_scene,&c,selected);
    printf("Spawn visibility: %u drawn, %u omitted, %u tree nodes visited\n",initial.drawn,initial.omitted,initial.visited);
    assert(initial.drawn>0 && initial.drawn<=SCENE_DRAW_LIMIT);
    for (unsigned i=0;i<initial.drawn;i++) assert(selected[i]<bsp_scene.triangle_count);
    int moved=0,stopped=0;
    for (int i=0;i<5000;i++) {
        int32_t old[3]; memcpy(old,c.position,sizeof(old));
        scene_tick(&bsp_scene,&c,1,0,0,0,0);
        assert(scene_open(&bsp_scene,c.position,bsp_scene.radius));
        if (memcmp(old,c.position,sizeof(old))) moved++; else stopped++;
    }
    printf("Real-map forward movement: %d moving ticks, %d blocked ticks\n",moved,stopped);
    fflush(stdout);
    assert(moved>0 && stopped>0);
    for (int i=0;i<32768;i+=1024) {
        c.yaw=i;
        SceneStats stats=scene_visible(&bsp_scene,&c,selected);
        assert(stats.drawn<=SCENE_DRAW_LIMIT && stats.visited<=bsp_scene.tree_count);
    }
    puts("PASS: retail player spawn, BSP wall collision, 360 degree visibility and draw budget");
}
