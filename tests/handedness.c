#include "campaign.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
int main(void){
    Scene scene={.root_outside=1,.step=32};
    MapFile map={.unit_scale_q16=65536};
    Campaign c={.map=&map};
    for(int a=0;a<32768;a+=512)for(int pitch=-8192;pitch<=8192;pitch+=2048){
        /* PC yaw zero looks down X. Its local right is positive Y. */
        double theta=a*(6.28318530718/32768);
        SceneCamera v={.yaw=(8192-a)&32767,.pitch=pitch};
        int32_t f[3],r[3],u[3],m[3];
        scene_axes(&v,f,r,u);
        assert(labs(r[0]+lround(4096*sin(theta)))<=1 && !r[1]);
        assert(labs(r[2]+lround(4096*cos(theta)))<=1);
        campaign_muzzle(&c,&v,m);
        assert(m[0]*r[0]+m[2]*r[2]>8*4096);
        scene_tick(&scene,&v,0,1,0,0,0);
        assert(v.position[0]*r[0]+v.position[2]*r[2]>0);
        v.pitch=0;
        scene_tick(&scene,&v,0,0,0,8192,0);
        scene_axes(&v,f,m,u);
        assert(abs(f[0]-r[0])<=1 && abs(f[2]-r[2])<=1);
    }
    puts("PASS 576 PC axis, strafe, turn and muzzle checks");
}
