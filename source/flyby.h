#ifndef CASTLE_FLYBY_H
#define CASTLE_FLYBY_H
#include "../prebuilt/intro75_sizes.h"
#include "sky_memory.h"
#include "horizon.h"
// Reserve a contiguous window at the end of C (slot 2) and E (palette 0).
// Only these windows need to be restored before the campaign resumes.
enum { CASTLE_WORD_LIMIT=INTRO_WORDS+1024, INTRO_BYTES=HORIZON_BYTES+STORM_TEXTURE_BYTES+LOGO_BYTES+SKY_TEXTURE_BYTES+CORONA_TEXTURE_BYTES+ACTOR_TEXTURE_BYTES,
       INTRO_C=128*1024-INTRO_BYTES, INTRO_E=64*1024-INTRO_PALETTE_BYTES-SKY_PALETTE_BYTES-WATER_PALETTE_BYTES-ACTOR_PALETTE_BYTES-FIRE_PALETTE_BYTES-FLARE_PALETTE_BYTES,
       WORLD_TEX=384*1024/8, INTRO_TEX=(256*1024+INTRO_C)/8, INTRO_PAL=INTRO_E/16 };
_Static_assert(INTRO_C>=CASTLE_MIP_BYTES,"castle mip staging");
_Static_assert(INTRO_BATCH_WORDS*4>=ACTOR_TEXTURE_BYTES+ACTOR_PALETTE_BYTES+INTRO_PALETTE_BYTES,"intro staging");
_Static_assert(INTRO_BATCH_WORDS*4>=SKY_TEXTURE_BYTES+SKY_PALETTE_BYTES,"sky staging");
#include "sky63.h"
#include "torch66.h"
#include "water67.h"
enum { FIRE_PAL=WATER_PAL+1+ACTOR_PALETTE_BYTES/16 };
static const u16 fire_palette[8] __attribute__((aligned(4)))={
    RGB15(24,9,2),RGB15(29,13,2),RGB15(31,17,3),RGB15(31,20,4),
    RGB15(31,23,5),RGB15(31,26,8),RGB15(31,29,14),RGB15(31,31,24)
};
#include "actors71.h"
_Static_assert(INTRO_BYTES<=131072 && ACTOR_TEXTURE_BYTES<=INTRO_BATCH_WORDS*4,"actor staging");
typedef struct {s16 matrix[12];} IntroView;
typedef struct {u32 xyz,cuv;} IntroVertex;
typedef struct {u32 offset,demand[6];} IntroCell;
typedef struct {
    u32 frames,templates,span,vertices,groups,max_words;
    IntroView view[];
} Intro;

// The camera always gets its complete four-frame set. Use remaining capacity
// to extend the display list's lifetime, up to 12 frames on a stable view.
// Count the title and mist separately. Long lists must fit both GX RAM banks.
static inline int fits_window(u32 cost,u32 base){
    unsigned p=base&65535,v=base>>16;
    unsigned polys=cost&65535,verts=cost>>16;
    return polys+2<=2048 && verts+8<=6144 &&
           polys<=p+4+p/32 && verts<=v+12+v/32;
}
static inline unsigned intro_window(const IntroCell *cell,unsigned phase){
    u32 base=cell->demand[phase];
    if(phase==0 && fits_window(cell->demand[5],base))return 7;
    if(phase<2 && fits_window(cell->demand[3+phase],base))return 3u<<phase;
    return 1u<<phase;
}

// Two independent GX lists. The pending cursor never writes the active list.
typedef struct {
    // At most 64 entrance fire runs, each adds at most 4 words, plus reset.
    // At most 16 additional mip runs (texture, palette, begin and end).
    u32 list[INTRO_BATCH_WORDS+260+16*6];
    unsigned group,mask,patches;
    TorchPatch patch[512];
    int wave[2];
} CastleList;
typedef struct {
    CastleList lists[2];
    TorchState torch;
    FlightActors actors;
    int flash;
    unsigned halo_tick;
    unsigned active;
    const u16 *run;
    u32 *dst;
    unsigned format,left,mode,window;
} CastleQueue;

static inline int covers(const CastleList *list,unsigned frame){
    return list->group==frame/12 && (list->mask & (1u<<(frame%12/4)));
}
static void begin_list(CastleQueue *q,const Intro *intro,unsigned frame){
    CastleList *list=&q->lists[q->active^1];
    const IntroVertex *vertices=(const IntroVertex *)(intro->view+intro->frames);
    const u16 *lut=(const u16 *)(vertices+intro->vertices);
    const IntroCell *cells=(const IntroCell *)(lut+INTRO_LUT);
    const u16 *refs=(const u16 *)(cells+intro->groups);
    const IntroCell *cell=cells+frame/12;
    list->patches=0;
    list->wave[0]=list->wave[1]=0;
    list->group=frame/12;
    list->mask=0;
    q->window=intro_window(cell,frame%12/4);
    q->run=refs+intro->templates+INTRO_POOL+cell->offset;
    q->dst=list->list+1;
    q->left=0;
    q->mode=4;
}

static ITCM_CODE __attribute__((target("arm"),noinline))
void prepare_list(CastleQueue *q,const Intro *intro,unsigned quota){
    const IntroVertex *vertices=(const IntroVertex *)(intro->view+intro->frames);
    const u16 *lut=(const u16 *)(vertices+intro->vertices);
    const IntroCell *cells=(const IntroCell *)(lut+INTRO_LUT);
    const u16 *refs=(const u16 *)(cells+intro->groups);
    const u16 *pool=refs+intro->templates;
    const u16 *run=q->run;
    u32 *dst=q->dst;
    unsigned mode=q->mode,window=q->window;
    while(q->left || *run){
        if(!q->left){
            q->format=*run++;
            q->left=*run++;
            mode=4;
        }
        unsigned format=q->format,quad=(format>>8)&1;
        while(q->left){
            // Stop only between complete strips, retaining the GX mode.
            if((unsigned)(dst-q->dst)>=quota){
                q->mode=mode;q->run=run;q->dst=dst;
                return;
            }
            q->left--;
            unsigned token=*run++;
            if(!(token&(window<<13)))continue;
            const u16 *indices=pool+refs[token&8191];
            unsigned info=*indices++,strip=info>=512;
            if(mode==4){
                *dst++=0x2b2a;
                unsigned slot=format&63;
                if(slot>=32){
                    unsigned address=INTRO_TEX-CASTLE_MIP_BYTES/8+(slot-32)*128;
                    *dst++=address|(3u<<16)|(2u<<20)|(2u<<23)|(4u<<26)|BIT(29);
                    *dst++=INTRO_PAL+(((format>>9)&15)<<5);
                }else if(slot==WATER_SLOT || slot==10 || slot==15){
                    // A5I3 is sorted as translucent by GX even at polygon alpha 31.
                    *dst++=(WORLD_TEX+slot*512)|(3u<<16)|(3u<<20)|(3u<<23)|(6u<<26);
                    *dst++=slot==WATER_SLOT?WATER_PAL:FIRE_PAL;
                }else{
                    *dst++=(WORLD_TEX+((format&63)<<9))|(3u<<16)|(3u<<20)|(3u<<23)|(4u<<26)|BIT(29);
                    *dst++=INTRO_PAL+(((format>>9)&15)<<5);
                }
            }
            // GX discards overlapping translucent pixels with the same polygon ID.
            // Separate the crossing fire sheets so a faint edge cannot mask the core.
            if((format&63)==10){
                if(mode!=4)*dst++=0x41;
                mode=quad+2*strip;
                *dst++=0x4029;
                *dst++=POLY_FOG|POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(1+q->left%32);
                *dst++=mode;
            }else if(strip || mode!=quad){
                if(mode!=4)*dst++=0x41;
                mode=quad+2*strip;
                *dst++=0x40;
                *dst++=mode;
            }
            for(unsigned k=info&255;k;k--){
                unsigned tag=*indices++,part=(tag>>13)&3;
                const IntroVertex *v=vertices+(tag&8191);
                unsigned a=v->xyz,b=v->cuv;
                // VTX_16 sends XYZ. The partial forms inherit one coordinate.
                unsigned cmd=part ? 0x24+part : 0x23;
                if(tag&0x8000){
                    *dst++=0x22|(cmd<<8);
                }else{
                    *dst++=0x2220|(cmd<<16);
                    unsigned color=lut[INTRO_LUT_C+(b&1023)];
                    unsigned gain=q->torch.art.gain[tag&8191];
                    CastleList *pending=&q->lists[q->active^1];
                    if(gain && pending->patches<512)
                        pending->patch[pending->patches++]=(TorchPatch){dst-pending->list,color,gain};
                    *dst++=color;
                }
                unsigned shift=(format&32)?0:1; /* LUT is in 32px coordinates. */
                unsigned u=lut[INTRO_LUT_U+((b>>10)&1023)],t=lut[INTRO_LUT_V+(b>>20)];
                *dst++=(u16)(u<<shift)|(t<<(16+shift));
                unsigned x=lut[INTRO_LUT_X+(a&1023)],y=lut[INTRO_LUT_Y+((a>>10)&1023)];
                if(part<2){
                    *dst++=x|(y<<16);
                    if(!part)*dst++=lut[INTRO_LUT_Z+(a>>20)];
                }else{
                    *dst++=(part==2?x:y)|((u32)lut[INTRO_LUT_Z+(a>>20)]<<16);
                }
            }
        }
        if(mode!=4){
            *dst++=0x41;
            if((format&63)==10){
                *dst++=0x29;
                *dst++=POLY_FOG|POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31);
            }
        }
    }
    CastleList *list=&q->lists[q->active^1];
    list->list[0]=dst-list->list-1;
    DC_FlushRange(list->list,(dst-list->list)*4);
    list->mask=window;
    q->run=NULL;
}
static int flight_range=-1;
static void flight_distance_fog(int range,int step,unsigned color){
    glFogColor(color&31,(color>>5)&31,color>>10,31);
    if(flight_range==range)return;
    flight_range=range;
    unsigned horizon=step?128*4096/step:46000;
    unsigned shift=range_shift(range),spacing=1024u>>shift;
    glFogShift(shift);
    glFogOffset(32768-32*spacing);
    for(unsigned i=0;i<32;i++)
        glFogDensity(i,range_density(range,64,horizon,step*4,spacing,i));
    glEnable(GL_FOG);
}
static void castle_draw(const Intro *intro,CastleQueue *q,const SkyZone *sky,unsigned elapsed,int sample){
    unsigned frame=(elapsed/2)%intro->frames;
    if(!covers(&q->lists[q->active],frame)){
        CastleList *next=&q->lists[q->active^1];
        // Startup, a skipped window or wrap can require a synchronous fill.
        if(!covers(next,frame)){
            if(!q->run || next->group!=frame/12 || !(q->window&(1u<<(frame%12/4))))
                begin_list(q,intro,frame);
            prepare_list(q,intro,sizeof(next->list)/4);
        }
        q->lists[q->active].mask=0;
        q->active^=1;
    }
    int step=castle_step(menu_settings.distance);
    int flash=q->flash;
    unsigned mist=RGB15(7+flash,9+flash,13+flash*2);
    flight_distance_fog(menu_settings.distance,step,mist);
    m4x4 projection={{4096,0,0,0, 0,5461,0,0, 0,0,-4096-step,-4096, 0,0,-128,0}};
    glMatrixMode(GL_PROJECTION);
    glLoadMatrix4x4(&projection);
    glMatrixMode(GL_MODELVIEW);
    m4x3 view;
    // The path is sampled every two VBlanks. Interpolate the intervening
    // view without advancing the path, animation clocks or visibility twice.
    const s16 *pose=intro->view[frame].matrix;
    s16 midpoint[12];
    if(!menu_settings.fps_cap && (elapsed&1)){
        const s16 *next=intro->view[frame+1==intro->frames?0:frame+1].matrix;
        for(unsigned i=0;i<12;i++)midpoint[i]=(pose[i]+next[i])/2;
        pose=midpoint;
    }
    for(unsigned i=0;i<12;i++)view.m[i]=pose[i];
    glLoadMatrix4x3(&view);
    glPolyFmt(POLY_FOG|POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31));
    CastleList *active=&q->lists[q->active];
    int large=torch_wave(&q->torch,0),small=torch_wave(&q->torch,1);
    if(active->patches && (active->wave[0]!=large || active->wave[1]!=small)){
        active->wave[0]=large;active->wave[1]=small;
        for(unsigned i=0;i<active->patches;i++){
            TorchPatch p=active->patch[i];
            int delta=active->wave[p.gain>>7]*(p.gain&31)/20;
            int r=(p.base&31)+delta,g=((p.base>>5)&31)+delta*2/3;
            r=r<0?0:r>31?31:r;g=g<0?0:g>31?31:g;
            active->list[p.offset]=(p.base&0x7c00)|(g<<5)|r;
        }
        DC_FlushRange(active->list,(active->list[0]+1)*4);
    }
    glCallList(active->list);
    draw_flight_actors(&q->actors,frame,q->flash,large,small);
    flight_fog(&view);
    sky_draw(sky,view,elapsed);
    glPushMatrix();
    /* Screen-aligned indexed title. Transparent texels reveal the sky. */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    static const u8 veil[]={31,29,26,17};
    GFX_PAL_FORMAT=SKY_PAL+1;
    GFX_TEX_FORMAT=(INTRO_TEX+(INTRO_BYTES-ACTOR_TEXTURE_BYTES-HORIZON_BYTES)/8)|(3u<<23)|(6u<<26);
    horizon_draw(view.m[3],view.m[4]*3/4,-view.m[5],4091,
                 mist,veil[menu_settings.distance]);
    unsigned tick=elapsed/2+1;
    torch_halos(&q->torch,pose,frame,tick-q->halo_tick,step);
    q->halo_tick=tick;
    GFX_PAL_FORMAT=INTRO_PAL;
    GFX_TEX_FORMAT=INTRO_TEX|(5u<<20)|(3u<<23)|(4u<<26)|BIT(29);
    glPolyFmt(POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(61));
    glColor(RGB15(31,31,31));
    glBegin(GL_QUADS);
    glTexCoord2t16(0,0);glVertex3v16(-4096,-1707,-4090);
    glTexCoord2t16(4096,0);glVertex3v16(4096,-1707,-4090);
    glTexCoord2t16(4096,896);glVertex3v16(4096,-4096,-4090);
    glTexCoord2t16(0,896);glVertex3v16(-4096,-4096,-4090);
    glEnd();
    glPopMatrix(1);
    GFX_TEX_FORMAT=0;GFX_PAL_FORMAT=0;
    if(sample)diagnostics_geometry();
    glFlush(0);

    // Work on the next window after submitting the current one. A full
    // four-frame window can prepare even the largest list in four slices.
    if(!q->run && !q->lists[q->active^1].mask){
        unsigned next=frame;
        do next+=4-next%4; while(next<intro->frames && covers(&q->lists[q->active],next));
        begin_list(q,intro,next<intro->frames?next:0);
    }
    if(q->run)prepare_list(q,intro,(sizeof(active->list)/4+3)/4);
}
#endif
