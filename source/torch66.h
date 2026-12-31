#ifndef TORCH66_H
#define TORCH66_H
#include "render_policy.h"
typedef struct {
    u8 fire[2][16][4096],lens[4096],gain[TORCH_GAIN_BYTES],visible[1560];
} TorchArt;
_Static_assert(sizeof(TorchArt)==136728+TORCH_GAIN_BYTES,"torch pack size");
typedef struct {
    TorchArt art;
    u8 fade[7],phase[2];
} TorchState;
typedef struct {u16 offset,base;u8 gain;} TorchPatch;
static const s16 lamps66[][4]={
#include "../prebuilt/torch66.h"
};

static void torch_upload(TorchState *s,u16 *tex,unsigned elapsed,u8 bank){
    unsigned next[2]={(elapsed/4)&15,(elapsed/6)&15};
    if(s->phase[0]==next[0] && s->phase[1]==next[1])return;
    vramSetBankD(VRAM_D_LCD);
    for(int i=0;i<2;i++)if(next[i]!=s->phase[i]){
        s->phase[i]=next[i];
        upload(s->art.fire[i][next[i]],tex+(i?15:10)*2048,4096);
    }
    VRAM_D_CR=bank;
}
static int torch_wave(const TorchState *s,int i){
    static const s8 wave[16]={2,4,1,-1,0,3,2,-2,-4,-1,2,1,-2,0,-1,1};
    return wave[s->phase[i]&15];
}
static void torch_halos(TorchState *s,const s16 *m,unsigned frame,int advance,int depth_step){
    // Occlusion follows the offline camera ray. Fade over several updates
    // instead of cutting the billboard against the edge of a wall.
    GFX_TEX_FORMAT=(SKY_TEX+SKY_TEXTURE_BYTES/8)|(3u<<20)|(3u<<23)|(6u<<26);
    GFX_PAL_FORMAT=SKY_PAL+1;
    for(unsigned i=0;i<7;i++){
        s->fade[i]=lens_step(s->fade[i],s->art.visible[frame]&(1u<<i),advance,10);
        if(!s->fade[i])continue;
        const s16 *p=lamps66[i];
        int q[3];
        for(int j=0;j<3;j++)
            q[j]=m[j+9]+((m[j]*p[0]+m[j+3]*p[1]+m[j+6]*p[2])>>12);
        int z=-q[2];
        if(z<64 || z*depth_step>=128*4096 || abs(q[0])>2*z || abs(q[1])>2*z)continue;
        int x=4096*q[0]/z,y=5461*q[1]/z;
        int r=p[3]*32+((int)p[3]*32768)/(z+1024);
        int amp=torch_wave(s,i>=2);
        r+=r*amp/40;
        if(abs(x)>4096+r || abs(y)>4096+2*r)continue;
        int alpha=(lens_gain(s->fade[i],10)*(24+amp)+128)/256;
        if(!alpha)continue;
        glPolyFmt(POLY_CULL_NONE|POLY_ALPHA(alpha)|POLY_ID(40+i));
        glColor(RGB15(31,20,9));
        glBegin(GL_QUADS);
        glTexCoord2t16(0,0);glVertex3v16(x-r,y+r*4/3,-4000);
        glTexCoord2t16(1024,0);glVertex3v16(x+r,y+r*4/3,-4000);
        glTexCoord2t16(1024,1024);glVertex3v16(x+r,y-r*4/3,-4000);
        glTexCoord2t16(0,1024);glVertex3v16(x-r,y-r*4/3,-4000);
        glEnd();
    }
}
#endif
