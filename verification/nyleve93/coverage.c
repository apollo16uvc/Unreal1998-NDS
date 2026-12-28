/* Host-only depth sampling for dropped foreground geometry. Ignore movers
 * and dynamic models. Same CPU candidates rendered with and without caps. */
#include "map_file.h"
#include "visibility_grid.h"
#include <math.h>
#include <assert.h>
#include <string.h>
enum { W=128,H=80 };
typedef struct {float x,y,z;} V;
static float zbuf[H][W];
static int owner[H][W];
static void draw(int id,V a,V b,V c){
    float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if(fabsf(det)<1e-6f)return;
    int x0=fmax(0,fmin(a.x,fmin(b.x,c.x))),x1=fmin(W-1,fmax(a.x,fmax(b.x,c.x)));
    int y0=fmax(0,fmin(a.y,fmin(b.y,c.y))),y1=fmin(H-1,fmax(a.y,fmax(b.y,c.y)));
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
        float dx=x+.5f-a.x,dy=y+.5f-a.y;
        float u=(dx*(c.y-a.y)-dy*(c.x-a.x))/det,v=(dy*(b.x-a.x)-dx*(b.y-a.y))/det;
        if(u<0 || v<0 || u+v>1)continue;
        float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
        if(z>zbuf[y][x]){zbuf[y][x]=z;owner[y][x]=id;}
    }
}
static void project(Scene *s,SceneCamera *c,int id,int32_t axes[3][3]){
    V p[4]={0},q[6];
    int n=3+!!(s->flags[id]&16),k=0;
    int16_t fourth[5];if(n==4)scene_fourth(s,id,fourth);
    for(int i=0;i<n;i++)for(int a=0;a<3;a++){
        int d=(i==3?fourth[a]:s->triangles[id][3*i+a])-c->position[a];
        p[i].x+=d*axes[1][a]/4096.f;p[i].y+=d*axes[2][a]/4096.f;p[i].z+=d*axes[0][a]/4096.f;
    }
    for(int i=0;i<n;i++){
        V a=p[i],b=p[(i+1)%n];
        if(a.z>=3)q[k++]=a;
        if((a.z>=3)!=(b.z>=3)){
            float t=(3-a.z)/(b.z-a.z);q[k++]=(V){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),3};
        }
    }
    for(int i=0;i<k;i++){V a=q[i];q[i]=(V){64+68.54f*a.x/a.z,40-68.54f*a.y/a.z,1.f/a.z};}
    for(int i=2;i<k;i++)draw(id,q[0],q[i-1],q[i]);
}
int main(void){
    MapFile m;assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    Scene s=m.scene;
    s.far_clip=27000;scene_set_view_height(160);
    VisibilityGrid g={0};assert(grid_load(&g,"build/nitrofs/maps/nyleve.pvs",&s));
    uint8_t alpha[256]={0};
    for(unsigned i=0;i<s.triangle_count;i++){
        int z=s.triangle_zones[i][1];
        if(z==16 || z==17 || s.materials[i]==3)((uint8_t*)s.flags)[i]|=2;
        if(s.flags[i]&8)alpha[s.materials[i]]=1;
    }
    SceneCamera c={0};int view=0,miss=0,affected=0,over=0;
    static uint16_t all[SCENE_DRAW_LIMIT],actual[SCENE_DRAW_LIMIT];
    while(scanf("%d,%d,%d,%d,%d",c.position,c.position+1,c.position+2,&c.yaw,&c.pitch)==5){
        int32_t axes[3][3];scene_axes(&c,*axes,axes[1],axes[2]);
        s.node_mask=grid_mask(&g,c.position);const uint8_t *bits=s.node_mask?s.node_mask+520:NULL;
        s.draw_limit=s.draw_vertex_limit=0;
        SceneStats full=scene_occluded(&s,&c,all,bits,alpha);
        assert(!full.omitted);
        s.draw_limit=1450;s.draw_vertex_limit=4350;
        SceneStats limited=scene_occluded(&s,&c,actual,bits,alpha);
        int omitted=0;
        if(limited.omitted){
            over++;
            memset(zbuf,0,sizeof zbuf);
            uint8_t kept[16384]={0};
            for(unsigned j=0;j<limited.drawn;j++)kept[actual[j]]=1;
            for(unsigned j=0;j<full.drawn;j++)project(&s,&c,all[j],axes);
            for(int y=0;y<H;y++)for(int x=0;x<W;x++)
                if(zbuf[y][x] && !kept[owner[y][x]])omitted++;
        }
        miss+=omitted;affected+=!!omitted;
        if(view<3 || omitted)printf("view %d candidates %u dropped %u missing samples %d\n",view,full.drawn,limited.omitted,omitted);
        view++;
    }
    printf("%d views, %d over budget, %d affected, %d missing foreground samples\n",view,over,affected,miss);
    grid_close(&g);map_file_unload(&m);
}
