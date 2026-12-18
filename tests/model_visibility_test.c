#include "map_file.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
 ScenePlane wall[4]={
  {.normal={0,0,16384},.distance=-100,.back=1,.front=-1,.csg=1},
  {.normal={0,0,-16384},.distance=120,.back=-1,.front=-1,.csg=1},
  {.normal={16384,0,0},.distance=10,.back=3,.front=-1,.csg=1},
  {.normal={-16384,0,0},.distance=10,.back=-1,.front=-1,.csg=1}
 };
 SceneFace wall_faces[2]={{{0,0,16384},-100},{{0,0,-16384},120}};uint8_t wall_flags[2]={0};
 Scene slab={.planes=wall,.plane_count=2,.root_outside=1,.faces=wall_faces,.flags=wall_flags,.triangle_count=2};
 int32_t eye[3]={0},target[3]={0,0,-200},extent[3]={20,20,20};
 assert(scene_box_occluded(&slab,eye,target,extent));
 wall_flags[0]=8;scene_occlusion_reset();assert(!scene_box_occluded(&slab,eye,target,extent));
 wall_flags[0]=4;scene_occlusion_reset();assert(!scene_box_occluded(&slab,eye,target,extent));
 wall_flags[0]=0;scene_occlusion_reset();
 wall[1].back=2;slab.plane_count=4;extent[0]=100;
 assert(!scene_box_occluded(&slab,eye,target,extent)); /* Centre hit is insufficient. */
 eye[2]=-110;assert(!scene_box_occluded(&slab,eye,target,extent));
 puts("PASS convex-cell occlusion: opaque wall, visible box edges and eye inside solid");
 MapFile map;assert(map_file_load(&map,"build/campaign/vortex/Vortex2.uds"));
 unsigned rejected=0,poses=0;
 for(unsigned place=0;place<map.actor_count;place++) {
  if(map.actors[place].type!=ACTOR_TRIGGER && map.actors[place].type!=ACTOR_HEALTH)continue;
  SceneCamera c;scene_reset(&map.scene,&c);for(int j=0;j<3;j++)c.position[j]=map.actors[place].position[j];
  if(!scene_open(&map.scene,c.position,0))continue;
  for(int yaw=0;yaw<32768;yaw+=5462){
   c.yaw=yaw;c.pitch=0;uint16_t out[SCENE_DRAW_LIMIT];scene_visible(&map.scene,&c,out);poses++;
   int32_t f[3],r[3],u[3];scene_axes(&c,f,r,u);
   for(unsigned a=0;a<map.actor_count;a+=7){
    int32_t center[3],extent[3];for(int j=0;j<3;j++){center[j]=map.actors[a].position[j];extent[j]=50;}
    uint64_t zones=scene_box_zones(&map.scene,center,extent);
    if(scene_model_visible(&map.scene,&c,center,extent,zones))continue;
    rejected++;
    for(int sample=0;sample<9;sample++){
     int32_t p[3];int depth=0,side=0,height=0;
     for(int j=0;j<3;j++){p[j]=center[j]+(sample==8 ? 0 : (sample&(1<<j) ? 50 : -50));int d=p[j]-c.position[j];depth+=f[j]*d;side+=r[j]*d;height+=u[j]*d;}
     if(depth<=map.scene.near_clip*4096 || depth>=map.scene.far_clip*4096 || (int64_t)abs(side)*4096>(int64_t)depth*3825 || (int64_t)abs(height)*4096>(int64_t)depth*2868)continue;
     if(!scene_open(&map.scene,p,0))continue;
     SceneHit hit;assert(scene_trace(&map.scene,c.position,p,&hit) && hit.fraction<65500);
    }
   }
   int32_t p[3]={0},e[3]={10,10,10};assert(scene_model_visible(&map.scene,&c,p,e,UINT64_MAX));
   SceneCamera changed=c;changed.position[0]++;assert(scene_model_visible(&map.scene,&changed,p,e,2));
  }
  if(poses>=120)break;
 }
 assert(poses && rejected);printf("PASS model portal windows: %u poses, %u boxes rejected; no visible open sampled point removed; unknown/stale contexts retained\n",poses,rejected);
 map_file_unload(&map);
}
