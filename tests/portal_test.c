#include "map_file.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const char *paths[]={"build/campaign/vortex/Vortex2.uds","build/campaign/nyleve/NyLeve.uds"};
    for(int map=0;map<2;map++) {
        MapFile file;if(!map_file_load(&file,paths[map])){puts("SKIP absent portal fixture");continue;}
        Scene original=file.scene;original.triangle_zones=NULL;original.plane_zones=NULL;original.tree_zones=NULL;original.portals=NULL;
        unsigned rejected=0,checked=0,poses=0,mask_reductions=0;
        uint64_t fingerprint=UINT64_C(1469598103934665603);
        for(unsigned place=0;place<file.actor_count;place++) {
            const ActorDef *actor=&file.actors[place];
            if(place && actor->type!=ACTOR_TRIGGER && actor->type!=ACTOR_HEALTH && actor->type!=ACTOR_DISPERSION && actor->type!=ACTOR_AUTOMAG)continue;
            if(poses>=480)break;
            SceneCamera camera;scene_reset(&file.scene,&camera);
            if(place)for(int j=0;j<3;j++)camera.position[j]=actor->position[j]+(j==1 ? (int)((int64_t)file.unit_scale_q16*23/65536) : 0);
            if(!scene_open(&original,camera.position,0))continue;
            for(int yaw=0;yaw<32768;yaw+=2731) {
                camera.yaw=yaw;camera.pitch=0;poses++;
                uint64_t zones=scene_visible_zones(&file.scene,&camera);mask_reductions+=zones!=UINT64_MAX;
                fingerprint=(fingerprint^zones)*UINT64_C(1099511628211);
                uint16_t triangles[SCENE_DRAW_LIMIT];SceneStats before=scene_visible(&original,&camera,triangles);
                for(unsigned k=0;k<before.drawn;k++) {
                    unsigned index=triangles[k];const uint8_t *z=file.scene.triangle_zones[index];
                    if(zones&((UINT64_C(1)<<z[0])|(UINT64_C(1)<<z[1])))continue;
                    rejected++;
                    const int16_t *t=file.scene.triangles[index];int32_t target[3];
                    for(int j=0;j<3;j++)target[j]=(t[j]+t[3+j]+t[6+j])/3;
                    SceneHit hit;int blocked=scene_trace(&original,camera.position,target,&hit);
                    checked++;
                    if(!blocked || hit.fraction>65000) {
                        fprintf(stderr,"Portal false rejection %s pose=%u yaw=%d tri=%u zones=%u,%u mask=%llx trace=%d fraction=%u camera=%d,%d,%d\n",paths[map],place,yaw,index,z[0],z[1],(unsigned long long)zones,blocked,blocked ? hit.fraction : 0,camera.position[0],camera.position[1],camera.position[2]);
                        return 1;
                    }
                }
            }
        }
        printf("PASS conservative portals %s: %u poses, %u zone reductions, %u rejected candidates independently BSP-occluded\n",paths[map],poses,mask_reductions,checked);
        printf("Zone fingerprint: %016llx\n",(unsigned long long)fingerprint);
        assert(poses && rejected && mask_reductions);map_file_unload(&file);
    }
}
