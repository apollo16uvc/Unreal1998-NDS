#ifndef VORTEX_FOG_H
#define VORTEX_FOG_H
#include "scene.h"
#include <stddef.h>

/* Vortex2 has four shaft openings, and two ways into the brown corridor.
 * Positions and portal bounds use the same fixed point units as the BSP. */
enum { VORTEX_SHAFT=13, VORTEX_CORRIDOR=4, VORTEX_FANS=3, VORTEX_DECK=6 };
enum { FOG_CLEAR, FOG_SHAFT, FOG_BROWN };
enum { SHAFT_DENSITY=86, CORRIDOR_DENSITY=46, FADE_RADIUS=1024 };
typedef struct {
    SceneBounds bounds;
    unsigned present;
} FogOpening;
typedef struct {
    FogOpening fans,deck;
    uint64_t shaft_neighbours;
} VortexFog;

static inline VortexFog vortex_fog_index(const Scene *s) {
    VortexFog fog={0};
    for(unsigned i=0;i<s->portal_count;i++){
        const ScenePortal *p=&s->portals[i];
        for(unsigned j=0;j<2;j++){
            unsigned from=p->zones[j],to=p->zones[1-j];
            if(from==VORTEX_SHAFT)fog.shaft_neighbours|=UINT64_C(1)<<to;
            if(from!=VORTEX_CORRIDOR)continue;
            FogOpening *o=to==VORTEX_FANS?&fog.fans:to==VORTEX_DECK?&fog.deck:NULL;
            if(!o)continue;
            for(int v=0;v<9;v+=3){
                for(int k=0;k<3;k++){
                    int x=p->points[v+k];
                    if(!o->present || x<o->bounds.low[k])o->bounds.low[k]=x;
                    if(!o->present || x>o->bounds.high[k])o->bounds.high[k]=x;
                }
                o->present=1;
            }
        }
    }
    return fog;
}
/* Vortex2 Light96, 101, 116, 142, 130, 144, 146 and 154.
 * Each PC VolumeRadius of 12 spans 325 Unreal units, or 1195 DS units.
 * The DS has one fog colour. Integrate along the view axis once per
 * frame, and use depth fog on the shaft batches only. */
typedef struct {
    int16_t p[3];
    uint8_t phase,period,brightness,volume,red,blue;
} DuctLight;
static const DuctLight duct_lights[]={
    {{-2872,-3590,227},40,32,128,8,31,44},
    {{-2887,-3590,1501},56,32,128,8,0,15},
    {{-2902,-3590,2810},72,32,128,8,0,15},
    {{-2917,-3384,4075},0,32,128,8,0,15},
    {{-2997,-3384,4726},0,32,128,8,0,15},
    {{-4285,-2884,4119},88,64,128,22,120,0},
    {{-5696,-2486,3525},128,32,160,22,111,32},
    {{-5696,-2104,2303},192,32,128,8,86,64}
};
/* global_Pulse in UnLight.cpp. 35/period Hz at 60 simulation ticks/s.
 * Brightness multiplies both volumetric colour and optical strength. */
static inline unsigned duct_pulse(unsigned tick,const DuctLight *l){
    static const unsigned char wave[64]={154,163,173,183,192,201,209,217,224,231,237,242,246,249,252,253,253,253,252,249,246,242,237,231,224,217,209,201,192,183,173,163,154,144,134,125,115,107,98,90,83,76,71,66,61,58,56,54,54,54,56,58,61,66,71,76,83,90,98,107,115,125,134,144};
    unsigned cycle=12*l->period;
    unsigned phase=(tick%cycle)*7*256/cycle+l->phase;
    return wave[((phase+2)>>2)&63];
}
typedef struct {unsigned r,g,b;} DuctColor;
static inline DuctColor duct_volume(unsigned tick,const int32_t eye[3],const int32_t f[3]){
    unsigned r=0,g=0,b=0;
    for(unsigned i=0;i<sizeof(duct_lights)/sizeof(*duct_lights);i++){
        const DuctLight *l=duct_lights+i;
        int dot=0,d2=0;
        for(int k=0;k<3;k++){
            int d=l->p[k]-eye[k];
            dot+=d*f[k];d2+=d*d;
        }
        dot/=4096;
        if(dot<=-1195 || dot>=9600+1195)continue;
        int side=d2-dot*dot;
        if(side>=1195*1195)continue;
        if(side<0)side=0;
        /* Approximate the PC full chord integral (1-d^2/R^2)^1.5
         * with a quadratic. Shorten it when the eye is inside. */
        unsigned h=256-(unsigned)side*256/(1195*1195);
        unsigned chord=h*(h+256)>>9;
        if(dot<1195)chord=chord*(dot+1195)/2390;
        unsigned level=duct_pulse(tick,l)*l->brightness/128;
        unsigned power=(level*level*l->volume>>8)*chord>>8;
        r+=power*l->red;g+=power*255;b+=power*l->blue;
    }
    /* Q8 exposure, with 8 volume units at half brightness contributing
     * about six RGB5 levels at the centre of a full chord. */
    r=(r+53248)/106496;g=(g+53248)/106496;b=(b+53248)/106496;
    return (DuctColor){r>19?19:r,g>23?23:g,b>12?12:b};
}
/* Keep the local glow when a light falls behind the camera. The last
 * elbow otherwise receives almost no light at the pulse minimum. */
static inline DuctColor duct_near(DuctColor color,unsigned tick,const int32_t eye[3],unsigned mix){
    if(!mix)return color;
    unsigned local=0;
    for(unsigned i=0;i<sizeof(duct_lights)/sizeof(*duct_lights);i++){
        const DuctLight *l=&duct_lights[i];
        int x=eye[0]-l->p[0],y=eye[1]-l->p[1],z=eye[2]-l->p[2];
        unsigned d=x*x+y*y+z*z;
        if(d>=1400*1400)continue;
        unsigned level=duct_pulse(tick,l)*((1400*1400-d)>>10);
        if(level>local)local=level;
    }
    unsigned green=(mix*(5+local/48000)+8)/16;
    if(color.g<green)color.g=green;
    if(color.r<green/5)color.r=green/5;
    if(color.b<green/4)color.b=green/4;
    return color;
}
static inline int shaft_face(const uint8_t zones[2]) {
    /* Zone zero is solid BSP. Shared portal faces belong to neither room. */
    return (zones[1]==VORTEX_SHAFT && (!zones[0] || zones[0]==VORTEX_SHAFT))
        || (zones[0]==VORTEX_SHAFT && !zones[1]);
}
static inline int shaft_in_view(const VortexFog *f,unsigned zone,uint64_t visible){
    return zone==VORTEX_SHAFT || ((f->shaft_neighbours&(UINT64_C(1)<<zone))
                                 && (visible&(UINT64_C(1)<<VORTEX_SHAFT)));
}
/* Chebyshev distance to the finite doorway, not its infinite plane. */
static inline int opening_distance(const FogOpening *o,const int32_t p[3]){
    if(!o->present)return FADE_RADIUS;
    int d=0;
    for(int k=0;k<3;k++){
        int a=o->bounds.low[k]-p[k],b=p[k]-o->bounds.high[k];
        if(a>d)d=a;
        if(b>d)d=b;
    }
    return d<FADE_RADIUS?d:FADE_RADIUS;
}
static inline unsigned corridor_density(const VortexFog *f,unsigned zone,const int32_t p[3]){
    int distance;
    if(zone==VORTEX_CORRIDOR){
        int a=opening_distance(&f->fans,p),b=opening_distance(&f->deck,p);
        distance=a<b?a:b;
    }else if(zone==VORTEX_FANS || zone==VORTEX_DECK){
        distance=-opening_distance(zone==VORTEX_FANS?&f->fans:&f->deck,p);
    }else return 0;
    /* Smoothstep in Q8. At either portal the density is exactly half.
     * Using distance makes a reversal retrace the same curve. */
    unsigned t=(unsigned)(distance+FADE_RADIUS)*128/FADE_RADIUS;
    return (CORRIDOR_DENSITY*t*t*(768-2*t)+(1u<<23))>>24;
}
#endif
