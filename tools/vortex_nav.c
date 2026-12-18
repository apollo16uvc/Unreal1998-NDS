/* Offline walkable BSP sampling, for campaign route verification. */
#include "map_file.h"
#include "movers.h"
#include "../source/movers.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define MAX_NODES 500000
#define HASH_SIZE 1048576
struct Node {int x,z,y,next,parent,jump;};
static int16_t extra[20000][9];
static unsigned pose_valid[128],pose_first[128][8];static SceneBounds pose_bounds[128][8];
static struct Node nodes[MAX_NODES];static int heads[HASH_SIZE],count;
static unsigned hash(int x,int z){return ((unsigned)x*73856093u^(unsigned)z*19349663u)&(HASH_SIZE-1);}
int main(int argc,char **argv){
 MapFile m;if(!map_file_load(&m,"build/campaign/vortex/Vortex2.uds"))return 1;
 Movers movers;if(!movers_init(&movers,&m))return 3;
 double unit=m.unit_scale_q16/65536.;int step=(int)round(12*unit);int32_t extent[3]={(int)round(17*unit),(int)round(39*unit),(int)round(17*unit)};
 for(int i=0;i<HASH_SIZE;i++)heads[i]=-1;
 unsigned extra_count=0;
 for(unsigned l=0;l<m.mover_count;l++){
  const MoverDef*d=&m.movers[l];MoverState*state=&movers.states[l];
  const SceneBounds*initial=&state->bounds;
  if(d->mode!=5 && ((d->flags&8) || ((d->flags>>1)&3)==3 || initial->high[0]-initial->low[0]<64*unit || initial->high[2]-initial->low[2]<64*unit))continue;
  pose_valid[l]=1;
  for(unsigned key=0;key<d->key_count;key++){
   for(int j=0;j<3;j++){state->position[j]=d->keys[key].position[j];state->rotation[j]=d->keys[key].rotation[j];}transform(&movers,l);
   pose_first[l][key]=extra_count;pose_bounds[l][key]=state->bounds;
   for(unsigned k=d->first;k<(unsigned)d->first+d->count;k++)if(extra_count<20000)memcpy(extra[extra_count++],movers.triangles[k],18);
  }
  for(int j=0;j<3;j++){state->position[j]=d->keys[0].position[j];state->rotation[j]=d->keys[0].rotation[j];}transform(&movers,l);
 }
 for(unsigned k=0;k<m.scene.triangle_count*2+extra_count;k++){
  int16_t second[9];unsigned primitive=k/2;
  const int16_t *t=k<m.scene.triangle_count*2?m.scene.triangles[primitive]:extra[k-m.scene.triangle_count*2];
  if(k<m.scene.triangle_count*2){
   if(k%2){if(!(m.scene.flags[primitive]&16))continue;int16_t fourth[5];scene_fourth(&m.scene,primitive,fourth);for(int j=0;j<3;j++){second[j]=t[j];second[3+j]=t[6+j];second[6+j]=fourth[j];}t=second;}
   if(abs(scene_face(&m.scene,primitive)->normal[1])<8192 || m.scene.flags[primitive]&2)continue;
  }
  else {double ax=t[3]-t[0],ay=t[4]-t[1],az=t[5]-t[2],bx=t[6]-t[0],by=t[7]-t[1],bz=t[8]-t[2];double nx=ay*bz-az*by,ny=az*bx-ax*bz,nz=ax*by-ay*bx;if(fabs(ny)<.5*sqrt(nx*nx+ny*ny+nz*nz))continue;}
  int x0=t[0],x1=t[0],z0=t[2],z1=t[2];for(int i=3;i<9;i+=3){if(t[i]<x0)x0=t[i];if(t[i]>x1)x1=t[i];if(t[i+2]<z0)z0=t[i+2];if(t[i+2]>z1)z1=t[i+2];}
  double den=(double)(t[5]-t[8])*(t[0]-t[6])+(double)(t[6]-t[3])*(t[2]-t[8]);if(fabs(den)<1)continue;
  for(int gx=(int)ceil((double)x0/step);gx<=x1/step;gx++)for(int gz=(int)ceil((double)z0/step);gz<=z1/step;gz++){
   int x=gx*step,z=gz*step;double a=((double)(t[5]-t[8])*(x-t[6])+(double)(t[6]-t[3])*(z-t[8]))/den;
   double b=((double)(t[8]-t[2])*(x-t[6])+(double)(t[0]-t[6])*(z-t[8]))/den;if(a<-.001 || b<-.001 || a+b>1.001)continue;
   double ax=t[3]-t[0],ay=t[4]-t[1],az=t[5]-t[2],bx=t[6]-t[0],by=t[7]-t[1],bz=t[8]-t[2];
   double nx=ay*bz-az*by,ny=az*bx-ax*bz,nz=ax*by-ay*bx;
   double slope=(fabs(nx)*extent[0]+fabs(nz)*extent[2])/fabs(ny);
   int y=(int)ceil(a*t[1]+b*t[4]+(1-a-b)*t[7]+extent[1]+slope+1);int32_t p[3]={x,y,z};if(!scene_box_open(&m.scene,p,extent))continue;
   unsigned h=hash(gx,gz);int duplicate=0;for(int n=heads[h];n>=0;n=nodes[n].next)if(nodes[n].x==gx && nodes[n].z==gz && abs(nodes[n].y-y)<(int)(4*unit))duplicate=1;
   if(duplicate)continue;if(count==MAX_NODES)return 2;nodes[count]=(struct Node){gx,gz,y,heads[h],-1};heads[h]=count++;
  }
 }
 for(unsigned l=0;l<m.mover_count;l++)if(m.movers[l].mode==5){
  const MoverDef *d=&m.movers[l];const SceneBounds*b=&movers.states[l].bounds;
  for(int key=0;key<2;key++)for(int gx=(int)ceil((double)(b->low[0]+extent[0])/step);gx*step<=b->high[0]-extent[0];gx++)for(int gz=(int)ceil((double)(b->low[2]+extent[2])/step);gz*step<=b->high[2]-extent[2];gz++){
   int y=b->high[1]+d->keys[key].position[1]-d->keys[0].position[1]+extent[1]+1;int32_t p[3]={gx*step,y,gz*step};if(!scene_box_open(&m.scene,p,extent))continue;
   unsigned h=hash(gx,gz);int duplicate=0;for(int n=heads[h];n>=0;n=nodes[n].next)if(nodes[n].x==gx&&nodes[n].z==gz&&abs(nodes[n].y-y)<4*unit)duplicate=1;
   if(!duplicate){nodes[count]=(struct Node){gx,gz,y,heads[h],-1};heads[h]=count++;}
  }
 }
 int32_t start[3];for(int j=0;j<3;j++)start[j]=m.scene.spawn[j];start[1]-=(int)(24*unit);
 if(argc==5)for(int j=0;j<3;j++)start[j]=atoi(argv[j+2]);
 int target[3]={0};unsigned target_actor=0;int point_target=argc>1 && sscanf(argv[1],"%d,%d,%d",&target[0],&target[1],&target[2])==3;
 if(!point_target)for(unsigned i=0;i<m.actor_count;i++)if(argc>1 && atoi(argv[1])<0 ? m.actors[i].export_index==(unsigned)-atoi(argv[1]) : m.actors[i].type==(argc>1?(unsigned)atoi(argv[1]):1u)){for(int j=0;j<3;j++)target[j]=m.actors[i].position[j];target_actor=i;}
 int from=0,to=0;double best=1e30,goal=1e30;for(int i=0;i<count;i++){double d=pow(nodes[i].x*step-start[0],2)+pow(nodes[i].z*step-start[2],2)+pow(nodes[i].y-start[1],2);if(d<best){best=d;from=i;}d=pow(nodes[i].x*step-target[0],2)+pow(nodes[i].z*step-target[2],2)+pow(nodes[i].y-target[1],2);if(argc>1 && atoi(argv[1])<0 && m.actors[target_actor].type==4 && nodes[i].y>target[1])d=1e30;if(d<goal){goal=d;to=i;}}
 for(unsigned l=0;l<m.mover_count;l++)if(m.movers[l].mode==5){const SceneBounds*b=&movers.states[l].bounds;fprintf(stderr,"lift %u bounds %d %d %d / %d %d %d delta %d extent %d\n",l,b->low[0],b->low[1],b->low[2],b->high[0],b->high[1],b->high[2],m.movers[l].keys[1].position[1]-m.movers[l].keys[0].position[1],extent[1]);}
 unsigned tp[128]={0},tr[128]={0};
 int queue[MAX_NODES],read=0,write=1;queue[0]=from;nodes[from].parent=from;
 while(read<write){int at=queue[read++];struct Node *p=&nodes[at];if(at==to)break;
  int32_t standing[3]={p->x*step,p->y,p->z*step},probe[3]={p->x*step,p->y-3,p->z*step};
  for(unsigned l=0;l<m.mover_count;l++){
   const MoverDef*d=&m.movers[l];
   int vertical=d->key_count==2 && abs(d->keys[1].position[1]-d->keys[0].position[1])>=64*unit;
   for(int j=0;j<3;j++)if(d->keys[0].rotation[j]!=d->keys[1].rotation[j] || (j!=1 && d->keys[0].position[j]!=d->keys[1].position[j]))vertical=0;
   /* TriggerOpenTimed lifts also carry players. Route their controls explicitly;
    * geometric transport alone does not activate the authored event. */
   if(!pose_valid[l] || (d->mode!=MOVER_STAND && d->key_count<=2 && !vertical))continue;
   for(unsigned from=0;from<d->key_count;from++){
    const SceneBounds*b=&pose_bounds[l][from];
    if(!overlaps(b,probe,extent))continue;
    if(standing[0]<b->low[0]+extent[0]+8*unit || standing[0]>b->high[0]-extent[0]-8*unit || standing[2]<b->low[2]+extent[2]+8*unit || standing[2]>b->high[2]-extent[2]-8*unit)continue;
    int supports=0,inside=0;
    for(unsigned t=pose_first[l][from];t<pose_first[l][from]+d->count;t++){
     if(mover_triangle_box(extra[t],standing,extent))inside=1;
     if(mover_triangle_box(extra[t],probe,extent))supports=1;
    }
    if(inside || !supports)continue;
    tp[l]++;
    for(unsigned key=0;key<d->key_count;key++)if(key!=from){
     int tx=standing[0]+d->keys[key].position[0]-d->keys[from].position[0],ty=standing[1]+d->keys[key].position[1]-d->keys[from].position[1],tz=standing[2]+d->keys[key].position[2]-d->keys[from].position[2];
     int cx=(int)round((double)tx/step),cz=(int)round((double)tz/step);
     for(int xx=cx;xx<=cx;xx++)for(int zz=cz;zz<=cz;zz++)for(int q=heads[hash(xx,zz)];q>=0;q=nodes[q].next){struct Node*dest=&nodes[q];if(dest->parent>=0 || dest->x!=xx || dest->z!=zz || abs(dest->y-ty)>20*unit)continue;
       dest->parent=at;dest->jump=2;queue[write++]=q;tr[l]++;
     }
    }
   }
  }
  for(int dx=-22;dx<=22;dx++)for(int dz=-22;dz<=22;dz++){if(!dx&&!dz)continue;if(abs(dx)+abs(dz)>5 && !((dx==0 || dz==0 || abs(dx)==abs(dz)) && (abs(dx)+abs(dz)==8 || abs(dx)+abs(dz)==12 || abs(dx)+abs(dz)==16 || abs(dx)+abs(dz)==20 || abs(dx)+abs(dz)==22)))continue;int gx=p->x+dx,gz=p->z+dz;for(int n=heads[hash(gx,gz)];n>=0;n=nodes[n].next){struct Node *q=&nodes[n];if(q->x!=gx||q->z!=gz||q->parent>=0)continue;int dy=q->y-p->y,lift=0;
    if(!dx&&!dz && dy>25*unit)for(unsigned l=0;l<m.mover_count;l++){
      const MoverDef *d=&m.movers[l];const SceneBounds *b=&movers.states[l].bounds;
      if(d->mode==5 && p->x*step>=b->low[0] && p->x*step<=b->high[0] && p->z*step>=b->low[2] && p->z*step<=b->high[2] && abs(p->y-b->high[1]-extent[1])<30*unit && abs(dy-(d->keys[1].position[1]-d->keys[0].position[1]))<30*unit)lift=1;
    }
    if(!lift && (dy>55*unit || dy< -800*unit || (!dx&&!dz)))continue;
    int samples=(int)ceil(hypot(dx*step,dz*step)/(12*unit));if(samples<4)samples=4;
    int clear=1;for(int k=lift?samples+1:1;k<=samples;k++){int32_t point[3]={(p->x*step*(samples-k)+q->x*step*k)/samples,dy>0?q->y:p->y,(p->z*step*(samples-k)+q->z*step*k)/samples};if(!scene_box_open(&m.scene,point,extent)){clear=0;break;}}
    if(clear && !lift && dy<0){int samples=(int)(-dy/(8*unit))+1;for(int k=1;k<=samples;k++){int32_t point[3]={q->x*step,p->y+(int)((int64_t)dy*k/samples),q->z*step};if(!scene_box_open(&m.scene,point,extent)){clear=0;break;}}}
    int needs_jump=0;
    if(clear && !lift && abs(dy)<25*unit)for(int k=1;k<=samples;k++){int32_t foot[3]={(p->x*step*(samples-k)+q->x*step*k)/samples,(p->y*(samples-k)+q->y*k)/samples-(int)(30*unit),(p->z*step*(samples-k)+q->z*step*k)/samples};if(scene_box_open(&m.scene,foot,extent)){clear=0;break;}}
    if(!clear && !lift){needs_jump=1;clear=1;for(int k=1;k<=8;k++){int32_t point[3]={(p->x*step*(8-k)+q->x*step*k)/8,(p->y*(8-k)+q->y*k)/8+(int)(sin(k*3.141592653589793/8)*52*unit),(p->z*step*(8-k)+q->z*step*k)/8};if(!scene_box_open(&m.scene,point,extent)){clear=0;break;}}}
    if(needs_jump && hypot(dx*step,dz*step)>100*unit)clear=0;
    if(clear){q->parent=at;q->jump=lift?2:needs_jump;queue[write++]=n;}
  }}
 }
 for(unsigned l=0;l<m.mover_count;l++)if(tp[l])fprintf(stderr,"transport%u supports%u links%u\n",l,tp[l],tr[l]);
 fprintf(stderr,"nodes=%d reached=%d start=%d goal=%d connected=%d\n",count,write,from,to,nodes[to].parent>=0);
 FILE *f=fopen("build/vortex-nav.csv","w");fprintf(f,"x,y,z,reached\n");for(int i=0;i<count;i++)fprintf(f,"%d,%d,%d,%d\n",nodes[i].x*step,nodes[i].y,nodes[i].z*step,nodes[i].parent>=0);fclose(f);
 if(nodes[to].parent>=0){int path[MAX_NODES],len=0,at=to;do{path[len++]=at;if(at==from)break;at=nodes[at].parent;}while(len<MAX_NODES);f=fopen("build/vortex-route.csv","w");for(int i=len-1;i>=0;i--)fprintf(f,"%d,%d,%d,%d,%d\n",nodes[path[i]].x*step,nodes[path[i]].y,nodes[path[i]].z*step,
 (!i && m.actors[target_actor].type>=20 && m.actors[target_actor].type<=29) ? (int)(30000+target_actor) :
 (!i && argc>1 && atoi(argv[1])<0 && m.actors[target_actor].type==4) ? (int)((m.actors[target_actor].data[4] ? 20000 : 10000)+target_actor) : nodes[path[i]].jump,nodes[path[i]].jump);fclose(f);}
 map_file_unload(&m);return 0;
}
