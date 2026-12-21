#ifndef STORM64_H
#define STORM64_H
typedef struct {s16 x,y,z,radius,sky;} StormLight;
static const StormLight lightning[]={
#include "../prebuilt/storm64.h"
};
enum { STORM_N=sizeof(lightning)/sizeof(lightning[0]), FLASH_COLORS=808 };
typedef struct {
    unsigned seed,next[STORM_N],duration[STORM_N],due,quiet;
    int pan,volume,level;
    u16 ramp[7][FLASH_COLORS];
#ifdef HAVE_AUDIO
    mm_sfxhand handle;
    int loaded;
#endif
} Storm;
typedef struct {int x,y,size,power;} Glow;
static Glow storm_glow;
static unsigned storm_rand(Storm *s,unsigned n){
    s->seed=1664525*s->seed+1013904223;
    return ((s->seed>>16)*n)>>16;
}
static void storm_init(Storm *s,const u16 *pal){
    s->seed=1998;
    for(unsigned i=0;i<STORM_N;i++)s->next[i]=300+storm_rand(s,600);
    // Castle palettes followed by both star ramps and the A5I3 cloud palette.
    // Leave the indexed title and the moon skins untouched.
    for(int k=0;k<=6;k++)for(int i=0;i<FLASH_COLORS;i++){
        int c=pal[i],r=c&31,g=(c>>5)&31,b=(c>>10)&31;
        if(i>32 && i%256){
            int sky=i>=768;
            int lift=sky?2*k:k;
            r+=lift*(31-r)/36;
            g+=lift*(31-g)/27;
            b+=lift*(31-b)/20;
        }
        s->ramp[k][i]=RGB15(r,g,b);
    }
#ifdef HAVE_AUDIO
    s->loaded=!mmLoadEffect(SFX_THUNDER);
#endif
}
static void storm_tick(Storm *s,unsigned t,const s16 *m,u16 *pal,u8 bank,int sound){
    static const u8 pulse[]={2,5,6,4,3,4,5,4,3,2,2,1,1,0};
    int peak=0;
    storm_glow.power=0;
    for(unsigned i=0;i<STORM_N;i++){
        if((int)(t-s->next[i])<0)continue;
        const StormLight *l=&lightning[i];
        unsigned age=t-s->next[i];
        int x=(m[0]*l->x+m[3]*l->y+m[6]*l->z)>>12;
        int y=(m[1]*l->x+m[4]*l->y+m[7]*l->z)>>12;
        int z=-((m[2]*l->x+m[5]*l->y+m[8]*l->z)>>12);
        if(!l->sky){x+=m[9];y+=m[10];z-=m[11];}
        int dist=abs(x)+abs(y)+abs(z);
        if(!s->duration[i]){
            s->duration[i]=24+storm_rand(s,4);
            if(!s->due && t>=s->quiet){
                s->due=t+19+dist/750;
                s->quiet=t+240;
                s->pan=128+x*94/(dist+1);
                s->volume=195-dist/360;
            }
        }
        if(age>=s->duration[i]){
            s->next[i]=t+539+storm_rand(s,1197);
            s->duration[i]=0;continue;
        }
        int power=pulse[age/2];
        if(!l->sky && dist>l->radius)power=power*l->radius/dist;
        if(power>peak)peak=power;
        if(l->sky && z>1024 && abs(x)<2*z && abs(y)<2*z && power>storm_glow.power){
            int size=4096*l->radius/z;
            storm_glow=(Glow){4096*x/z,5461*y/z,size>6000?6000:size,power};
        }
    }
    if(s->level!=peak){
        vramSetBankE(VRAM_E_LCD);
        upload(s->ramp[peak],pal,sizeof(s->ramp[0]));
        VRAM_E_CR=bank;
        s->level=peak;
    }
    if(s->due && t>=s->due){
#ifdef HAVE_AUDIO
        if(sound && s->loaded){
            mm_sound_effect fx={.id=SFX_THUNDER,.rate=940+storm_rand(s,152),.volume=s->volume,.panning=s->pan};
            s->handle=mmEffectEx(&fx);
        }
#endif
        s->due=0;
    }
}
static void storm_draw(void){
    Glow g=storm_glow;
    if(!g.power)return;
    // Soft sheet lightning, behind the castle and beneath scrolling clouds.
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    GFX_TEX_FORMAT=(SKY_TEX+(SKY_TEXTURE_BYTES+CORONA_TEXTURE_BYTES)/8)|(3u<<20)|(3u<<23)|(6u<<26);
    GFX_PAL_FORMAT=SKY_PAL+1;
    glPolyFmt(POLY_CULL_NONE|POLY_ALPHA(4*g.power)|POLY_ID(56));
    glColor(RGB15(22,26,31));
    int a=g.size,b=a*4/3;
    glBegin(GL_QUADS);
    glTexCoord2t16(0,0);glVertex3v16(g.x-a,g.y+b,4093);
    glTexCoord2t16(1024,0);glVertex3v16(g.x+a,g.y+b,4093);
    glTexCoord2t16(1024,1024);glVertex3v16(g.x+a,g.y-b,4093);
    glTexCoord2t16(0,1024);glVertex3v16(g.x-a,g.y-b,4093);
    glEnd();
}
#endif
