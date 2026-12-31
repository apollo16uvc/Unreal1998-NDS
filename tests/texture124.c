#include <assert.h>
#include "mip_level.h"

int main(void){
    const int16_t p[9]={0,0,0, 256,0,0, 256,0,256};
    const int16_t uv[6]={-512,-512, 512,-512, 512,512};
    const int16_t repeats[6]={0,0, 2048,0, 2048,2048};
    const int16_t flat[6]={0};
    assert(mip_distance(p,uv)==512);
    assert(mip_distance(p,repeats)==256);
    assert(!mip_distance(p,flat));
    assert(!mip_distance((int16_t[9]){0},uv));
    SceneBounds bounds={{-1024,0,-1024},{1024,0,1024}};
    int32_t eye[3]={1000,90,1000};
    assert(mip_range(&bounds,eye)==90);
    eye[0]=1424;
    assert(mip_range(&bounds,eye)==422);
    eye[0]=-1424;
    assert(mip_range(&bounds,eye)==422);
    unsigned last=0;
    for(unsigned d=0;d<4096;d++){
        last=mip_choose(d,512,last);
        assert(last==(unsigned)((d>=768)+(d>=1536)));
    }
    for(int d=4095;d>=0;d--){
        last=mip_choose(d,512,last);
        assert(last==(unsigned)((d>=640)+(d>=1280)));
    }
    assert(mip_choose(4096,512,0)==2 && mip_choose(20,512,2)==0);
    assert(mip_choose(4096,0,2)==0);
    return 0;
}
