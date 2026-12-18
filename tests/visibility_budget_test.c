#include "visibility_budget.h"
#include <assert.h>
#include <stdio.h>
#include "map_file.h"

/* Independent double precision reference. Every corner ray must cross
 * the inner rectangle strictly before reaching the object. */
static void check(const WorldCover *w,const int32_t eye[3],const int32_t p[3],const int32_t e[3]){
    for(int mask=0;mask<8;mask++){
        double v[3];
        for(int j=0;j<3;j++)v[j]=p[j]-eye[j]+((mask>>j&1)?e[j]:-e[j]);
        double t=w->distance/(w->sign*v[w->axis]);
        assert(t>0 && t<1);
        for(int k=0;k<2;k++){
            double x=t*v[(w->axis+k+1)%3];
            assert(x>w->lo[k] && x<w->hi[k]);
        }
    }
}
int main(void){
    short quad[1][9]={{-200,-200,300,200,-200,300,200,200,300}};
    uint8_t flags=16;
    Scene s={.flags=&flags,.triangles=quad,.near_clip=10};
    WorldCover w;
    int32_t eye[3]={0},p[3]={0,0,600},e[3]={50,50,50};
    assert(world_cover(&s,0,eye,&w) && cover_hides(&w,eye,p,e));
    check(&w,eye,p,e);
    p[0]=303;assert(!cover_hides(&w,eye,p,e));
    p[0]=0;p[2]=345;assert(!cover_hides(&w,eye,p,e));
    p[2]=-600;assert(!cover_hides(&w,eye,p,e));
    for(unsigned bit=1;bit<128;bit*=2)if(bit!=16){
        flags=16|bit;assert(!world_cover(&s,0,eye,&w));
    }
    flags=16;quad[0][3]=180;assert(!world_cover(&s,0,eye,&w));
    unsigned checked=0;
    for(int a=0;a<3;a++)for(int sign=-1;sign<=1;sign+=2){
        w=(WorldCover){.axis=a,.sign=sign,.distance=200,.lo={-90,25},.hi={130,240}};
        for(int d=200;d<1200;d+=43)for(int x=-800;x<800;x+=17)for(int y=0;y<800;y+=29){
            p[a]=d*sign;p[(a+1)%3]=x;p[(a+2)%3]=y;
            if(cover_hides(&w,eye,p,e)){check(&w,eye,p,e);checked++;}
        }
    }
    assert(checked);
    printf("PASS %u occluded boxes verified against all eight corner rays\n",checked);
}
