/* Input-driven native gameplay rehearsal. No position/event injection. */
#include "campaign.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static int points[2000][5];
int main(void){
 MapFile map;if(!map_file_load(&map,"build/campaign/vortex/Vortex2.uds"))return 1;
 Player p;SceneCamera camera;Combat b;Campaign c;scene_reset(&map.scene,&camera);if(!player_reset(&p,&map.scene,map.unit_scale_q16)||!campaign_init(&c,&map,0))return 2;p.health=12;combat_campaign_reset(&b);p.dynamic_open=campaign_open;p.dynamic_context=&c;
 FILE *f=fopen("build/vortex-route.csv","r");if(!f)return 3;int count=0;while(count<2000&&fscanf(f,"%d,%d,%d,%d,%d",&points[count][0],&points[count][1],&points[count][2],&points[count][3],&points[count][4])==5)count++;fclose(f);
 double unit=map.unit_scale_q16/65536.;int at=0,stuck=0,last_at=0;
 f=fopen("build/vortex-inputs.csv","w");
 for(int tick=0;tick<60*600 && at<count;tick++){
  int end=at;while(end<count && points[end][3]<10000)end++;
  if(end<count && points[end][3]>=30000 && c.states[points[end][3]%10000].used){at=end+1;continue;}
  double x=p.position[0]/65536.,y=p.position[1]/65536.,z=p.position[2]/65536.;double dx=points[at][0]-x,dz=points[at][2]-z,dy=points[at][1]-y,distance=hypot(dx,dz);
  if(points[at][3]>=30000 && c.states[points[at][3]%10000].used){at++;continue;}
  if(points[at][3]>=10000 && points[at][3]<30000){unsigned actor=(unsigned)(points[at][3]%10000);int activated=0;for(unsigned m=0;m<map.mover_count;m++)if(map.movers[m].actor==actor && (c.movers.states[m].active || c.movers.states[m].key))activated=1;if(activated){at++;continue;}}
  if(points[at][3]<10000 && distance<10*unit && hypot(p.velocity[0],p.velocity[2])/65536.<unit && fabs(dy)<(points[at][3]==2 ? 3 : 27)*unit){at++;continue;}
  int yaw=(int)(atan2(dx,-dz)*5215.189175)&32767;int turn=(yaw-camera.yaw+16384)&32767;turn-=16384;int error=abs(turn);if(turn>182)turn=182;if(turn< -182)turn=-182;
  double speed=hypot(p.velocity[0],p.velocity[2])/65536.;
  int forward=error<1200 && distance>speed*10+4*unit && speed<160*unit/60;
  int jump=0;
  if(p.grounded && points[at][4]==1 && dy>15*unit && distance<60*unit && distance>15*unit)jump=1;
  if(c.shake_ticks && points[at][3]!=2){forward=0;jump=0;stuck=0;}
  if(stuck>90 && p.grounded && dy>15*unit && dy<65*unit)jump=1;
  if(points[at][3]==2){forward=0;jump=0;}
  int fire=0;
  if(points[at][3]>=10000 && points[at][3]<20000 && distance<40*unit){const ActorDef*button=&map.actors[points[at][3]%10000];if(button->position[1]-y>40*unit && p.grounded)jump=1;}
  if(points[at][3]>=20000 && points[at][3]<30000 && distance<250*unit && (b.owned&1)){
    const ActorDef*target=&map.actors[points[at][3]%10000];double fx=target->position[0]-camera.position[0],fz=target->position[2]-camera.position[2];
    yaw=(int)(atan2(fx,-fz)*5215.189175)&32767;turn=(yaw-camera.yaw+16384)&32767;turn-=16384;if(turn>182)turn=182;if(turn< -182)turn=-182;
    camera.pitch=(int)(atan2(target->position[1]-camera.position[1],hypot(fx,fz))*5215.189175);forward=0;fire=1;
  }
  player_tick(&p,&map.scene,&camera,forward,0,jump,-turn,0);campaign_tick(&c,&p,&b,&camera);int event=campaign_weapon_tick(&c,&b,&map.scene,&camera,fire,0,0);if(event==1)campaign_shot(&c,&b,15);
  c.sound_count=0;
  fprintf(f,"%d,%d,%d,%d,%d,%d,%d\n",tick,forward,0,jump,-turn,fire,camera.pitch);
  if(last_at==at)stuck++;else{printf("advance tick%d waypoint%d body %.0f %.0f %.0f velocity %.1f %.1f grounded%d\n",tick,at,x,y,z,p.velocity[0]/65536./unit*60,p.velocity[2]/65536./unit*60,p.grounded);stuck=0;last_at=at;}
  if(tick%600==0 || stuck==600)printf("tick=%d waypoint=%d/%d pos=%d,%d,%d target=%d,%d,%d hp=%d events=%u unresolved=%u\n",tick,at,count,camera.position[0],camera.position[1],camera.position[2],points[at][0],points[at][1],points[at][2],p.health,c.event_count,c.unhandled_events);
  if(*c.travel_url){printf("EXIT URL %s at tick %d\n",c.travel_url,tick);c.completed=1;break;}
  if(p.health<=0){puts("FAILED player died");break;}
  if(stuck>3600){int32_t q[3]={p.position[0]/65536+(int)(2*unit),p.position[1]/65536,p.position[2]/65536},e[3]={(int)(17*unit),(int)(39*unit),(int)(17*unit)};printf("blocked static=%d dynamic=%d at%d,%d,%d\n",scene_box_open(&map.scene,q,e),campaign_open(&c,q,e),q[0],q[1],q[2]);break;}
 }
 fclose(f);printf("Reached waypoint %d/%d translator=%d weapon=%d completed=%d\n",at,count,c.has_translator,b.weapon,c.completed);
 printf("Spawned gibs=%u glass=%u unhandled=%u\n",c.spawned_gibs,c.spawned_glass,c.unhandled_events);
 int completed=c.completed;campaign_release(&c);map_file_unload(&map);return completed ? 0 : 4;
}
