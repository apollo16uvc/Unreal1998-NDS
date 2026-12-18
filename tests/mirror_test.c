#include "mirror.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned colored(const Mirror *m,unsigned color) {
    unsigned n=0;for(unsigned i=0;i<MIRROR_PIXELS;i++)n+=(m->pixels[i]&32767)==color;return n;
}
int main(void) {
    static const short floor[][9]={{-400,0,-400,-400,0,400,400,0,400}};
    static const short uv[][6]={{0,0,0,256,256,256}};
    static const uint16_t colors[]={32767};static const uint8_t flags[]={SCENE_MIRROR|16},materials[]={0};
    static const SceneFace faces[]={{{0,16384,0},0}};
    static uint8_t black[256],red[256],transparent[256];static uint16_t palettes[256];
    memset(red,1,sizeof(red));palettes[1]=31;
    Scene scene={.triangles=floor,.uv=uv,.colors=colors,.flags=flags,.materials=materials,.faces=faces,.triangle_count=1,.near_clip=4,.far_clip=2000};
    SceneCamera camera={.position={0,120,240},.pitch=-3000};uint16_t visible[]={0};
    Mirror *m=calloc(1,sizeof(*m));assert(m);
    assert(mirror_begin(m,&scene,&camera,visible,1,black,palettes,16));
    assert(m->reflected.position[1]==-120 && m->reflected.position[2]==240);
    MirrorScreenVertex projected[MIRROR_CLIP_VERTICES];int count=mirror_project(m,&scene,0,projected);assert(count>=3);
    for(int i=0;i<count;i++){assert(abs(projected[i].x)<=4100 && abs(projected[i].y)<=4100);assert(projected[i].z>=-4096 && projected[i].z<=4096);}
    MirrorVertex object[4]={{{-60,120,0},{0,0}},{{60,120,0},{256,0}},{{60,220,0},{256,256}},{{-60,220,0},{0,256}}};
    MirrorMaterial material={red,palettes,16,0,31};mirror_polygon(m,object,4,&material,32767);
    mirror_finish(m);unsigned original=colored(m,31);assert(original>20);
    for(unsigned i=0;i<MIRROR_PIXELS;i++)if(!m->mask[i])assert(m->pixels[i]==(0x8000|2|(3<<5)|(6<<10)));
    /* A farther object at identical projected coordinates must be depth-hidden. */
    MirrorVertex far[4];memcpy(far,object,sizeof(far));
    for(int i=0;i<4;i++)for(int j=0;j<3;j++)far[i].p[j]=m->reflected.position[j]+2*(object[i].p[j]-m->reflected.position[j]);
    uint16_t green[256]={0};green[1]=31<<5;MirrorMaterial other={red,green,16,0,31};mirror_polygon(m,far,4,&other,32767);mirror_finish(m);assert(colored(m,31)==original && !colored(m,31<<5));
    /* Real lower-map geometry is clipped out of the reflected child frame. */
    for(int i=0;i<4;i++)object[i].p[1]=-40;
    mirror_polygon(m,object,4,&other,32767);mirror_finish(m);assert(!colored(m,31<<5));
    /* Black A5 texels remain transparent in reflected effects. */
    for(int i=0;i<4;i++)object[i].p[1]=180;
    other.pixels=transparent;other.flags=8;mirror_polygon(m,object,4,&other,32767);mirror_finish(m);assert(!colored(m,31<<5));
    mirror_finish(m);assert(colored(m,31)==original);
    SceneCamera below=camera;below.position[1]=-10;assert(!mirror_begin(m,&scene,&below,visible,1,black,palettes,16));
    assert(!mirror_begin(m,&scene,&camera,visible,0,black,palettes,16));free(m);
    puts("PASS planar mirror: reflected camera, source footprint, near/frustum clipping, upper half-space, depth occlusion and transparent black");
    return 0;
}
