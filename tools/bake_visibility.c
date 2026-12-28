/* Host-only campaign visibility bake. Rasterize the static, opaque shell into
 * six depth faces. Union samples from overlapping cells, then promote each
 * visible triangle to its whole spatial leaf. Movers never occlude the bake. */
#include "map_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef NYLEVE
#include "vortex_props.h"
_Static_assert(PROP_INSTANCE_COUNT<=64,"increase actor mask size");

enum { SIDE=80, STEP=1024, SUB=3, RANGE=9600, MAX_NODES=4096, BYTES=MAX_NODES/8+8+2048 };
#else
#include "../prebuilt/nyleve_models.h"
enum { NY_MASK=256 };
_Static_assert(NY_COUNT<=(512-NY_MASK)*8,"increase NyLeve actor mask size");
enum { SIDE=96, STEP=2048, SUB=3, RANGE=27000, MAX_NODES=4096, BYTES=MAX_NODES/8+8+2048 };
#endif
typedef struct {float x,y,z;} Point;
static Scene *scene;
static unsigned char masks[32][32][32][BYTES], present[32][32][32];
static float depth[6][SIDE*SIDE];
static unsigned short owner[6][SIDE*SIDE];
static int eye[3];

static void raster(unsigned face,unsigned node,Point a,Point b,Point c){
    float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if(fabsf(det)<1e-6f)return;
    float inv=1/det;
    int x0=fmaxf(0,ceilf(fminf(a.x,fminf(b.x,c.x)))),x1=fminf(SIDE-1,fmaxf(a.x,fmaxf(b.x,c.x)));
    int y0=fmaxf(0,ceilf(fminf(a.y,fminf(b.y,c.y)))),y1=fminf(SIDE-1,fmaxf(a.y,fmaxf(b.y,c.y)));
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
        float u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))*inv;
        float v=((y-a.y)*(b.x-a.x)-(x-a.x)*(b.y-a.y))*inv;
        float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
        int k=y*SIDE+x;
        if(u>=0 && v>=0 && u+v<=1 && z>depth[face][k]){
            depth[face][k]=z;owner[face][k]=node+1;
        }
    }
}
static void project(unsigned face,unsigned node,const int16_t *p,int n){
    Point v[4],w[6];int axis=face/2,k=0,mask=31;
    for(int i=0;i<n;i++,p+=3){
        float x=p[(axis+1)%3]-eye[(axis+1)%3],y=p[(axis+2)%3]-eye[(axis+2)%3];
        float z=(p[axis]-eye[axis])*(face%2?-1:1);
        mask&=(x>z)|((x< -z)<<1)|((y>z)<<2)|((y< -z)<<3)|((z<4)<<4);
        v[i]=(Point){x,y,z};
    }
    if(mask)return;
    for(int i=0,j=n-1;i<n;j=i++){
        Point a=v[j],b=v[i];
        if((a.z<4)!=(b.z<4)){
            float t=(4-a.z)/(b.z-a.z);
            w[k++]=(Point){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,4};
        }
        if(b.z>=4)w[k++]=b;
    }
    for(int i=0;i<k;i++){
        w[i].z=1/w[i].z;
        w[i].x=(SIDE-1)*.5f+w[i].x*w[i].z*SIDE*.5f;
        w[i].y=(SIDE-1)*.5f+w[i].y*w[i].z*SIDE*.5f;
    }
    for(int i=2;i<k;i++)raster(face,node,w[0],w[i-1],w[i]);
}
static void visit(unsigned id,unsigned char *bits){
    const SceneTree *t=scene->tree+id;
    int distance=0;
    for(int j=0;j<3;j++){
        int d=eye[j]<t->low[j]?t->low[j]-eye[j]:eye[j]>t->high[j]?eye[j]-t->high[j]:0;
        if(d>RANGE)return;
        distance+=d*d;
    }
    if(distance>RANGE*RANGE)return;
    if(!t->count){visit(t->first,bits);visit(t->right,bits);return;}
    if(distance<(STEP==1024?1300*1300:STEP*STEP*2))bits[id>>3]|=1<<(id&7);
    for(unsigned i=t->first;i<t->first+t->count;i++){
        unsigned flags=scene->flags[i];
        if(flags&2)continue;
#ifdef NYLEVE
        unsigned mat=scene->materials[i];
        if(mat==3 || scene->triangle_zones[i][1]==16 || scene->triangle_zones[i][1]==17)continue;
        if(mat==50 || (flags&12)){
#else
        if(flags&4){
#endif
            bits[id>>3]|=1<<(id&7);
            bits[520+(i>>3)]|=1<<(i&7);
            continue;
        }
        if(!(flags&1)){
            const SceneFace *f=scene_face(scene,i);
            if(f->normal[0]*eye[0]+f->normal[1]*eye[1]+f->normal[2]*eye[2]<(f->distance-1)*16384)continue;
        }
        int16_t p[14];memcpy(p,scene->triangles[i],18);
        if(flags&16)scene_fourth(scene,i,p+9);
        for(unsigned j=0;j<6;j++)project(j,i,p,flags&16?4:3);
    }
}
/* A projected bounding cube must be behind opaque static geometry on
 * every covered depth face at every cell sample before we skip a prop. */
static int potentially_visible(const ActorDef *a,int radius){
    if(a->type==ACTOR_SKAARJ)return 1;
    int d[3];
    for(int j=0;j<3;j++)d[j]=a->position[j]-eye[j];
    if(abs(d[0])<1300 && abs(d[1])<1300 && abs(d[2])<1300)return 1;
    for(int axis=0;axis<3;axis++){
        int z=abs(d[axis]),x=d[(axis+1)%3],y=d[(axis+2)%3];
        if(abs(x)>z+2*radius || abs(y)>z+2*radius)continue;
        if(z<=radius)return 1;
        float near=(float)(SIDE/2)/(z-radius),far=(float)(SIDE/2)/(z+radius);
        int x0=SIDE/2+(int)((x-radius)*(x<radius?near:far))-2;
        int x1=SIDE/2+(int)((x+radius)*(x> -radius?near:far))+2;
        int y0=SIDE/2+(int)((y-radius)*(y<radius?near:far))-2;
        int y1=SIDE/2+(int)((y+radius)*(y> -radius?near:far))+2;
        float inv=1.0f/(z-radius);
        const float *face=depth[axis*2+(d[axis]<0)];
        for(int v=y0<0?0:y0;v<=y1 && v<SIDE;v++)
            for(int u=x0<0?0:x0;u<=x1 && u<SIDE;u++)
                if(face[v*SIDE+u]<=inv)return 1;
    }
    return 0;
}
static int parents(unsigned id,unsigned char *bits){
    const SceneTree *t=scene->tree+id;
    if(t->count){
        for(unsigned i=t->first;i<t->first+t->count;i++)
            if(bits[520+(i>>3)]&(1<<(i&7))){bits[id>>3]|=1<<(id&7);break;}
    }
    if(!t->count && (parents(t->first,bits)|parents(t->right,bits)))bits[id>>3]|=1<<(id&7);
    return (bits[id>>3]>>(id&7))&1;
}
int main(int argc,char **argv){
    static MapFile m={0};
    if(argc!=3 || !map_file_load(&m,argv[1]))return 1;
    scene=&m.scene;
#ifdef NYLEVE
    /* NyLeve has 2047 nodes. The unused half of the 4096-node
     * bitset holds its model bits without increasing cartridge reads. */
    unsigned short models[NY_COUNT][12];
    FILE *models_file=fopen("build/nitrofs/maps/nyleve.models","rb");
    if(!models_file || scene->tree_count>NY_MASK*8 ||
       fseek(models_file,NY_SKINS*1536,SEEK_SET) ||
       fread(models,sizeof(models[0]),NY_COUNT,models_file)!=NY_COUNT)return 5;
    fclose(models_file);
    for(unsigned i=0;i<NY_COUNT;i++)if(models[i][4]>=m.actor_count ||
        m.actors[models[i][4]].export_index!=models[i][5])return 5;
#endif
    if(scene->tree_count>MAX_NODES || scene->triangle_count>16384)return 2;
    int limit[3],base[3],samples=0;
    for(int i=0;i<3;i++){
        base[i]=scene->tree[0].low[i]-STEP/2;
        limit[i]=(scene->tree[0].high[i]-base[i])/STEP+1;
        if(limit[i]>32)return 3;
    }
    for(int x=0;x<=limit[0]*SUB;x++)for(int y=0;y<=limit[1]*SUB;y++)for(int z=0;z<=limit[2]*SUB;z++){
        eye[0]=base[0]+x*STEP/SUB;eye[1]=base[1]+y*STEP/SUB;eye[2]=base[2]+z*STEP/SUB;
        if(!scene_open(scene,eye,9))continue;
        unsigned char bits[BYTES]={0};
        memset(depth,0,sizeof(depth));memset(owner,0,sizeof(owner));
        visit(0,bits);
        for(int i=0;i<6;i++)for(int j=0;j<SIDE*SIDE;j++)if(owner[i][j]){
            int k=owner[i][j]-1;bits[520+(k>>3)]|=1<<(k&7);
        }
#ifndef NYLEVE
        for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++){
            const PropInstance *p=&prop_instances[i];
            if(p->actor>=m.actor_count)return 5;
            if(potentially_visible(m.actors+p->actor,prop_meshes[p->mesh].radius+40))
                bits[512+(i>>3)]|=1<<(i&7);
        }
#else
        for(unsigned i=0;i<NY_COUNT;i++)
            if(potentially_visible(m.actors+models[i][4],models[i][11]+12))
                bits[NY_MASK+(i>>3)]|=1<<(i&7);
#endif
        samples++;
        for(int i=x/SUB-(x%SUB==0);i<=x/SUB;i++)for(int j=y/SUB-(y%SUB==0);j<=y/SUB;j++)
        for(int k=z/SUB-(z%SUB==0);k<=z/SUB;k++){
            if(i<0||j<0||k<0||i>=limit[0]||j>=limit[1]||k>=limit[2])continue;
            present[i][j][k]=1;
            for(int w=0;w<BYTES;w++)masks[i][j][k][w]|=bits[w];
        }
    }
    FILE *f=fopen(argv[2],"wb");if(!f)return 4;
    int header[]={0x33535650,scene->triangle_count,scene->tree_count,base[0],base[1],base[2],limit[0],limit[1],limit[2]};
#ifdef NYLEVE
    header[0]=0x34535650;
#endif
    fwrite(header,sizeof(header),1,f);
    unsigned short directory[32768];int n=0,count=0;
    for(int x=0;x<limit[0];x++)for(int y=0;y<limit[1];y++)for(int z=0;z<limit[2];z++)
        directory[n++]=present[x][y][z]?++count:0;
    fwrite(directory,2,n,f);
    for(int x=0;x<limit[0];x++)for(int y=0;y<limit[1];y++)for(int z=0;z<limit[2];z++)
        if(present[x][y][z]){
            unsigned char *bits=masks[x][y][z];parents(0,bits);fwrite(bits,1,BYTES,f);
        }
    printf("%d samples, %d populated cells, %ld bytes\n",samples,count,ftell(f));
    int failed=ferror(f);map_file_unload(&m);return fclose(f)||failed;
}
