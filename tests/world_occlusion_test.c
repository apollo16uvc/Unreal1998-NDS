#include "world_occlusion.h"
#include "render_options.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    static const short tris[][9]={{-80,-80,-100,80,-80,-100,80,80,-100},
        {-20,-10,-300,20,-10,-300,0,10,-300},{-20,-10,-320,20,-10,-320,0,10,-320}};
    static const SceneBounds bounds[]={{{-80,-80,-100},{80,80,-100}},
        {{-20,-10,-300},{20,10,-300}},{{-20,-10,-320},{20,10,-320}}};
    SceneTree tree[]={{{-80,-80,-320},{80,80,-100},1,0,2},
        {{-80,-80,-100},{80,80,-100},0,1,0},
        {{-20,-10,-320},{20,10,-300},3,0,4},
        {{-20,-10,-300},{20,10,-300},1,1,0},{{-20,-10,-320},{20,10,-320},2,1,0}};
    uint8_t flags[]={16,0,0},mat[]={0,0,0},alpha[]={0},protected[]={1};
    Scene s={.triangles=tris,.tree=tree,.flags=flags,.bounds=bounds,.materials=mat,
        .tree_count=5,.triangle_count=3,.near_clip=4,.far_clip=600};
    SceneCamera c={0};uint16_t out[SCENE_DRAW_LIMIT];
    /* Cross a facing boundary without leaving the 16-unit cache region,
     * then traverse it again from another cache origin. */
    SceneFace faces[3]={{{16384,0,0},0},{{16384,0,0},0},{{16384,0,0},0}};
    s.faces=faces;
    for(int x=-40;x<=40;x++){
        c.position[0]=x;
        assert(scene_visible(&s,&c,out).drawn==(!RENDER_CPU_CULL || x>=-1?3u:0u));
    }
    s.faces=NULL;c.position[0]=0;
    assert(scene_visible(&s,&c,out).drawn==3);
    SceneStats v=scene_occluded(&s,&c,out,protected,alpha);
    assert(v.drawn==(RENDER_CPU_CULL?1u:3u) && v.visited==(RENDER_CPU_CULL?3u:5u));
    assert(!v.omitted && out[0]==0);
    protected[0]=0;assert(scene_occluded(&s,&c,out,protected,alpha).drawn==3);
    alpha[0]=1;assert(scene_occluded(&s,&c,out,NULL,alpha).drawn==3);
    alpha[0]=0;flags[0]|=8;assert(scene_occluded(&s,&c,out,NULL,alpha).drawn==3);
    flags[0]=16;
    WorldCover w;assert(world_cover(&s,0,c.position,&w));
    int16_t lo[]={-20,-20,-300},hi[]={216,20,-300};
    assert(shadow_box(&w,c.position,lo,hi)==0);
    hi[0]=215;assert(shadow_box(&w,c.position,lo,hi)==1);
    hi[2]=-105;assert(shadow_box(&w,c.position,lo,hi)==0);
    /* Compare both shortcuts to an independent eight-corner projection. */
    srand(50);
    for(int n=0;n<100000;n++){
        WorldCover wall={rand()%3,rand()%2?1:-1,32+rand()%4065,{0},{0}};
        SceneBounds b;
        for(int k=0;k<2;k++){
            wall.lo[k]=rand()%4001-3000;
            wall.hi[k]=wall.lo[k]+128+rand()%3500;
        }
        for(int a=0;a<3;a++){
            b.low[a]=rand()%20001-10000;
            b.high[a]=b.low[a]+rand()%1600;
        }
        int inside=1;
        for(int mask=0;mask<8;mask++){
            int v[3];
            for(int j=0;j<3;j++)v[j]=(mask&(1<<j))?b.high[j]:b.low[j];
            int z=wall.sign*v[wall.axis];
            if(z<=wall.distance+8){inside=0;break;}
            for(int j=0;j<2;j++){
                double x=(double)v[(wall.axis+1+j)%3]*wall.distance/z;
                if(x<=wall.lo[j] || x>=wall.hi[j])inside=0;
            }
        }
        assert(shadow_inside(&wall,c.position,&b)==inside);
        assert((shadow_box(&wall,c.position,b.low,b.high)>0)==inside);
    }
    puts("PASS subtree, protected budget, alpha, boundary, near clearance");
}
