#ifndef ATMOSPHERE74_H
#define ATMOSPHERE74_H
typedef struct {s16 x,y,z,radius,brightness;} FogBall;
typedef struct {s16 x,y,z,radius;} SkySprite;
typedef struct {s16 x,y,z,radius;u8 volume,sample;} Emitter;
#include "../prebuilt/atmosphere74.h"
enum { FLARE_TEXTURE=WORLD_TEX+27*512, MIST_TEXTURE=FLARE_TEXTURE+4*512,
       FLARE_PAL=(65536-FLARE_PALETTE_BYTES)/16 };
_Static_assert(WORLD_BYTES==128*1024,"flyby bank D capacity");
// Individual effect switches for deterministic same-camera emulator comparisons.
enum { FOG_ON=1, FLARES_ON=2, AMBIENT_ON=4 };
static volatile unsigned flight_effects=FOG_ON|FLARES_ON|AMBIENT_ON;
static void flight_quad(int x,int y,int z,int w,int h){
    glBegin(GL_QUADS);
    glTexCoord2t16(0,0);glVertex3v16(x-w,y+h,z);
    glTexCoord2t16(1024,0);glVertex3v16(x+w,y+h,z);
    glTexCoord2t16(1024,1024);glVertex3v16(x+w,y-h,z);
    glTexCoord2t16(0,1024);glVertex3v16(x-w,y-h,z);
    glEnd();
}
// Render only the high-detail zone's visible translucent light sprites.
// Original bLensFlare is separate from bCorona. UE's ghost chain was disabled.
static void flight_flares(const m4x3 *view){
    if(!(flight_effects&FLARES_ON))return;
    const int *m=view->m;
    for(unsigned i=0;i<sizeof(sky_flares)/sizeof(*sky_flares);i++){
        const SkySprite *p=sky_flares+i;
        int x=(m[0]*p->x+m[3]*p->y+m[6]*p->z)>>12;
        int y=(m[1]*p->x+m[4]*p->y+m[7]*p->z)>>12;
        int z=-((m[2]*p->x+m[5]*p->y+m[8]*p->z)>>12);
        if(z<=0 || abs(x)>z+p->radius || 4*abs(y)>3*z+4*p->radius)continue;
        // Beyond the cloud layer, still depth-tested against the castle.
        glMatrixMode(GL_PROJECTION);glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        GFX_TEX_FORMAT=(FLARE_TEXTURE+512*i)|(3u<<20)|(3u<<23)|(6u<<26);
        GFX_PAL_FORMAT=FLARE_PAL+i;
        glPolyFmt(POLY_CULL_NONE|POLY_ALPHA(31)|POLY_ID(48+i));
        glColor(RGB15(31,31,31));
        int r=4096*p->radius/z;
        flight_quad(4096*x/z,5461*y/z,4093,r,4*r/3);
    }
}
// Sample the PC spherical density 1 - distance^2/radius^2 on ten depth
// slices. The DS clips each against opaque depth, including inside the ball.
static void flight_fog(const m4x3 *view){
    if(!(flight_effects&FOG_ON))return;
    const int *m=view->m;
    for(unsigned i=0;i<sizeof(fog_balls)/sizeof(*fog_balls);i++){
        const FogBall *p=fog_balls+i;
        int x=m[9]+((m[0]*p->x+m[3]*p->y+m[6]*p->z)>>12);
        int y=m[10]+((m[1]*p->x+m[4]*p->y+m[7]*p->z)>>12);
        int z=-m[11]-((m[2]*p->x+m[5]*p->y+m[8]*p->z)>>12);
        int r=p->radius;
        if(z+r<=64 || abs(x)>z+2*r || 4*abs(y)>3*z+5*r)continue;
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        GFX_TEX_FORMAT=MIST_TEXTURE|(3u<<20)|(3u<<23)|(6u<<26);
        GFX_PAL_FORMAT=SKY_PAL+1;
        glColor(RGB15(14,14,14));
        for(int j=0;j<10;j++){
            int t=9-2*j,d=z+r*t/10;
            if(d<=64)break;
            int k=100-t*t;
            int a=(p->brightness*k*5+3200)/6400;
            if(d<64+r/5)a=a*(d-64)*5/r;
            if(!a)continue;
            int w=sqrt32(r*r/100*k);
            glPolyFmt(POLY_CULL_NONE|POLY_ALPHA(a)|POLY_ID(10+i*10+j));
            flight_quad(x,y,-d,w,w);
        }
    }
}

#ifdef HAVE_AUDIO
typedef struct {mm_sfxhand handle;int loaded,volume,pan;} FlightVoice;
#include "flight_calls.h"
static FlightVoice ambience[3];
static void ambience_start(void){
    calls_start();
    for(int i=0;i<3;i++)
        ambience[i]=(FlightVoice){.loaded=!mmLoadEffect(flight_sounds[i]),.pan=128};
}
static void ambience_tick(const s16 *m){
    int sum[3]={0},balance[3]={0};
    // Equal samples share one continuous looping voice. Weight the stereo
    // image by each source's contribution using the camera's rolled right axis.
    for(unsigned i=0;i<sizeof(emitters)/sizeof(*emitters);i++){
        const Emitter *p=emitters+i;
        int x=m[9]+((m[0]*p->x+m[3]*p->y+m[6]*p->z)>>12);
        int y=m[10]+((m[1]*p->x+m[4]*p->y+m[7]*p->z)>>12);
        int z=m[11]+((m[2]*p->x+m[5]*p->y+m[8]*p->z)>>12);
        int r=p->radius;
        if(abs(x)>=r || abs(y)>=r || abs(z)>=r)continue;
        int dist=sqrt32(x*x+y*y+z*z);
        if(dist>=r)continue;
        int gain=p->volume*(r-dist)/r;
        sum[p->sample]+=gain;
        balance[p->sample]+=gain*104*x/(dist+64);
    }
    for(int i=0;i<3;i++){
        FlightVoice *v=ambience+i;
        if(!v->loaded)continue;
        int pan=sum[i]?128+balance[i]/sum[i]:128;
        int level=sum[i]>255?255:sum[i];
        // Leave headroom for the title music, menu actions and thunder.
        int target=(flight_effects&AMBIENT_ON)?level*(i==2?3:5)/8:0;
        int step=target-v->volume;
        v->volume+=step>10?10:step< -10?-10:step;
        v->pan=pan;
        if(!v->volume){
            if(v->handle){mmEffectCancel(v->handle);v->handle=0;}
        }else if(!v->handle){
            mm_sound_effect fx={.id=flight_sounds[i],.rate=1024,.volume=v->volume,.panning=pan};
            v->handle=mmEffectEx(&fx);
        }else{
            mmEffectVolume(v->handle,v->volume);
            mmEffectPanning(v->handle,pan);
        }
    }
}
static void ambience_stop(void){
    calls_stop();
    for(int i=0;i<3;i++)if(ambience[i].handle)mmEffectCancel(ambience[i].handle);
    swiWaitForVBlank();
    for(int i=0;i<3;i++)if(ambience[i].loaded)mmUnloadEffect(flight_sounds[i]);
    memset(ambience,0,sizeof(ambience));
}
#endif
#endif
