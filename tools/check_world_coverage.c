/* Independent depth rasterizer: verify culling against every opaque world
 * surface, then measure holes caused by the bounded selection. Host only. */
#include "map_file.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define W 128
#define H 96
typedef struct {double x,y,z;} V;
static double reference[W*H],image[W*H];
static uint16_t selected[SCENE_DRAW_LIMIT];
static int clip(V *out,const V *in,int count,double plane,int far) {
 int n=0;for(int i=0;i<count;i++){
  V a=in[i],b=in[(i+1)%count];int ai=far ? a.z<=plane : a.z>=plane,bi=far ? b.z<=plane : b.z>=plane;
  if(ai)out[n++]=a;
  if(ai!=bi){double t=(plane-a.z)/(b.z-a.z);out[n++]=(V){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,plane};}
 }return n;
}
static double edge(double ax,double ay,double bx,double by,double x,double y){return (x-ax)*(by-ay)-(y-ay)*(bx-ax);}
static void triangle(double *depth,V a,V b,V c) {
 double focal=H/(2*tan(35*3.141592653589793/180));
 double x[3]={W*.5+a.x*focal/a.z,W*.5+b.x*focal/b.z,W*.5+c.x*focal/c.z};
 double y[3]={H*.5-a.y*focal/a.z,H*.5-b.y*focal/b.z,H*.5-c.y*focal/c.z};
 double area=edge(x[0],y[0],x[1],y[1],x[2],y[2]);if(fabs(area)<1e-10)return;
 int x0=(int)fmax(0,floor(fmin(x[0],fmin(x[1],x[2])))),x1=(int)fmin(W-1,ceil(fmax(x[0],fmax(x[1],x[2]))));
 int y0=(int)fmax(0,floor(fmin(y[0],fmin(y[1],y[2])))),y1=(int)fmin(H-1,ceil(fmax(y[0],fmax(y[1],y[2]))));
 for(int py=y0;py<=y1;py++)for(int px=x0;px<=x1;px++){
  double u=edge(x[1],y[1],x[2],y[2],px+.5,py+.5)/area,v=edge(x[2],y[2],x[0],y[0],px+.5,py+.5)/area,w=1-u-v;
  if(u< -1e-9||v< -1e-9||w< -1e-9)continue;
  double z=1/(u/a.z+v/b.z+w/c.z);if(z<depth[py*W+px])depth[py*W+px]=z;
 }
}
static void draw(const Scene *s,const SceneCamera *camera,double *depth,const uint16_t *indices,unsigned count) {
 int32_t f[3],r[3],u[3];scene_axes(camera,f,r,u);for(int p=0;p<W*H;p++)depth[p]=1e30;
 for(unsigned at=0;at<count;at++){
  unsigned i=indices ? indices[at] : at;unsigned flags=s->flags[i];if(flags&14)continue;
  if(s->faces && !(flags&1)) {int64_t d=-(int64_t)scene_face(s,i)->distance*16384;for(int j=0;j<3;j++)d+=(int64_t)scene_face(s,i)->normal[j]*camera->position[j];if(d< -16384)continue;}
  V input[8],tmp[8],output[8];int n=flags&16 ? 4 : 3;int16_t fourth[5];if(n==4)scene_fourth(s,i,fourth);
  for(int v=0;v<n;v++) {
   input[v]=(V){0};for(int j=0;j<3;j++) {const short *p=s->triangles[i];int value=v==3 ? fourth[j] : p[v*3+j];double delta=value-camera->position[j];input[v].x+=r[j]*delta/4096.;input[v].y+=u[j]*delta/4096.;input[v].z+=f[j]*delta/4096.;}
  }
  n=clip(tmp,input,n,s->near_clip,0);if(n<3)continue;n=clip(output,tmp,n,s->far_clip,1);if(n<3)continue;
  for(int v=1;v+1<n;v++)triangle(depth,output[0],output[v],output[v+1]);
 }
}
static unsigned difference(void){unsigned count=0;for(int i=0;i<W*H;i++)if(reference[i]<1e29 && image[i]>reference[i]+fmax(1,reference[i]*.001))count++;return count;}
int main(int argc,char **argv) {
 if(argc!=3)return 2;
 MapFile map;if(!map_file_load(&map,argv[1]))return 3;
 FILE *poses=fopen(argv[2],"r");if(!poses)return 4;
 SceneCamera c={0};unsigned pose=0,max_holes=0,total_holes=0,total_pixels=0;int weapon;
 while(fscanf(poses,"%d,%d,%d,%d,%d,%d",&c.position[0],&c.position[1],&c.position[2],&c.yaw,&c.pitch,&weapon)==6){
  draw(&map.scene,&c,reference,NULL,map.scene.triangle_count);
  map.scene.draw_limit=0;map.scene.draw_vertex_limit=0;SceneStats all=scene_visible(&map.scene,&c,selected);draw(&map.scene,&c,image,selected,all.drawn);
  unsigned culled=difference();if(culled){fprintf(stderr,"FALSE CULL pose %u: %u foreground pixels lost\n",pose,culled);return 5;}
#ifdef LEGACY_BUDGET
  map.scene.draw_limit=1500;map.scene.draw_vertex_limit=4500;
#else
  unsigned weapon_polys=weapon<0 ? 0 : weapon==0 ? 292 : 351;
  map.scene.draw_limit=1851-weapon_polys;map.scene.draw_vertex_limit=5553-weapon_polys*3;
#endif
  SceneStats bounded=scene_visible(&map.scene,&c,selected);draw(&map.scene,&c,image,selected,bounded.drawn);
  unsigned holes=difference();if(holes>max_holes)max_holes=holes;total_holes+=holes;for(int i=0;i<W*H;i++)total_pixels+=reference[i]<1e29;
  printf("%u,%u,%u,%u,%u\n",pose,bounded.drawn,bounded.omitted,bounded.vertices,holes);pose++;
 }
 fclose(poses);map_file_unload(&map);fprintf(stderr,"PASS %u poses: zero false-cull pixels; bounded depth gaps %u/%u (%.3f%%), max %u\n",pose,total_holes,total_pixels,total_pixels ? 100.*total_holes/total_pixels : 0,max_holes);return 0;
}
