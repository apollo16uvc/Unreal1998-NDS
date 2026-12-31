#ifndef VORTEX_LIGHTING_H
#define VORTEX_LIGHTING_H
#include "campaign.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* LIT3 uses bit 15 in the resident color array for a corner group.
 * Its 3 or 4 entries are RGB555 or bit 15 plus a light record offset.
 * Each record contains a base then (slot, RGB555 delta) pairs. The last
 * slot has bit 15 set. Unaffected faces keep a single direct color. */
/* Shared spatial channels. Rotor phases span 64..127. Each fast wave
 * has 32 distance bins gated by its own trigger's brightness. */
enum { ROTOR_FIRST=64, WAVE_FIRST=128, LIGHT_LEVELS=192 };
typedef struct {
    uint8_t kind,phase;
    uint16_t export_id,actor,step;
} BakedLight;
typedef struct {
    BakedLight lights[64];
    uint16_t *records;
    unsigned count,last_tick;
    uint8_t level[LIGHT_LEVELS];
    uint16_t *corners;
    uint16_t panel,probe_step;
} WorldLighting;

static void light_close(WorldLighting *l) {
    free(l->corners);
    memset(l,0,sizeof(*l));
}

static int light_load(WorldLighting *l,MapFile *m,const char *path) {
    struct {char magic[4];uint32_t faces;uint16_t count,words;uint32_t indices;} h;
    uint16_t *tags=NULL;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    if(fread(&h,sizeof(h),1,f)!=1 || memcmp(h.magic,"LIT3",4) ||
       h.faces!=m->scene.triangle_count || h.count>64 || !h.words || h.words>32768 || !h.indices || h.indices>32768)goto fail;
    tags=malloc(h.faces*2);
    l->corners=malloc((h.indices+h.words)*2);
    if(!tags || !l->corners || fread(l->lights,sizeof(BakedLight),h.count,f)!=h.count ||
       fread(tags,2,h.faces,f)!=h.faces || fread(l->corners,2,h.indices+h.words,f)!=h.indices+h.words)goto fail;
    if(h.indices<81 || fread(&l->panel,2,1,f)!=1 || (l->panel!=65535 && (l->panel>=h.faces ||
       (m->scene.flags[l->panel]&48)!=16)))goto fail;
    l->records=l->corners+h.indices;
    unsigned waves=0;
    for(unsigned i=0;i<h.count;i++){
        const BakedLight *b=l->lights+i;
        if(b->kind==3){
            if(b->phase){
                if(b->phase!=WAVE_FIRST && b->phase!=WAVE_FIRST+32)goto fail;
                unsigned bit=1u<<((b->phase-WAVE_FIRST)/32);
                if(waves&bit)goto fail;
                waves|=bit;
            }
            if(b->actor>=m->actor_count)goto fail;
            const ActorDef *a=m->actors+b->actor;
            if(a->type!=ACTOR_TRIGGER_LIGHT || a->export_index!=b->export_id)goto fail;
        }else if(b->kind!=2 && b->kind!=4)goto fail;
    }
    for(unsigned i=0;i<h.faces;i++)if(tags[i]&0x8000){
        unsigned n=(m->scene.flags[i]&16)?4:3;
        if((tags[i]&32767)+n>h.indices-81u)goto fail;
    }
    for(unsigned i=0;i<h.indices;i++)if(l->corners[i]&0x8000){
        unsigned j=(l->corners[i]&32767)+1,slot;
        do {
            if(j+1>=h.words)goto fail;
            slot=l->records[j];
            unsigned id=slot&32767;
            if(id>=LIGHT_LEVELS || (id>=h.count && id<ROTOR_FIRST))goto fail;
            if(id>=WAVE_FIRST && !(waves&(1u<<((id-WAVE_FIRST)/32))))goto fail;
            j+=2;
        }while(!(slot&0x8000));
    }
    /* The scene view is read-only. Its resident color chunk is owned by m. */
    memcpy((void *)m->scene.colors,tags,h.faces*2);
    /* Sample roughly every 26 Unreal units on either map. */
    l->probe_step=(26*m->unit_scale_q16+32768)>>16;
    l->count=h.count;l->last_tick=UINT32_MAX;
    free(tags);fclose(f);
    return 1;
fail:
    free(tags);fclose(f);light_close(l);
    return 0;
}

#ifndef LIGHT_LOAD_ONLY
/* UnLight.cpp spatial_Rotor and spatial_FastWave. The offline bake
 * handles position, shadows and the steady core of each fan. Evaluate
 * opposite phases together. No new per-vertex trig or light passes. */
static void rotor_levels(uint8_t *out,unsigned tick){
    /* 3.5 rad/s at 60 ticks/s, one turn = 2^32. Cosine via sine. */
    unsigned angle=((tick*39874641u)>>17)+8192;
    for(unsigned j=0;j<32;j++){
        int v=sinLerp((angle+(j<<9))&32767);
        out[j]=(4096+v+64)>>7;
        out[j+32]=(4096-v+64)>>7;
    }
}
static void wave_levels(uint8_t *out,unsigned tick,unsigned level){
    /* 35/32 cycles/s, or seven cycles per 384 ticks. A PC bin is four
     * Unreal units. Subtract elapsed phase so the wave travels outward. */
    if(!level){memset(out,0,32);return;}
    unsigned elapsed=((tick%384)*7*32768+192)/384;
    for(unsigned j=0;j<16;j++){
        int v=sinLerp(((j<<10)-elapsed)&32767);
        out[j]=(level*(7*4096+3*v)+20480)/40960;
        out[j+16]=(level*(7*4096-3*v)+20480)/40960;
    }
}

static void light_tick(WorldLighting *l,const Campaign *c) {
    unsigned tick=c->ticks;
    if(!l->count || tick==l->last_tick)return;
    if(l->panel!=65535)rotor_levels(l->level+ROTOR_FIRST,tick);
    for(unsigned i=0;i<l->count;i++){
        const BakedLight *b=l->lights+i;
        unsigned level;
        if(b->kind==2){
            unsigned angle=(tick*b->step+(b->phase<<7))&32767;
            level=(2458*64+25*sinLerp(angle)+2048)>>12;
        }else if(b->kind==4){
            /* Independent 15 Hz flicker. Never advance the campaign RNG. */
            unsigned x=(tick>>2)+b->export_id*0x9e3779b9u;
            x=(x^(x>>16))*0x7feb352du;
            x=(x^(x>>15))*0x846ca68bu;
            level=x>>26;
            if(level<32)level=0;
        }else{
            const ActorState *state=c->states+b->actor;
            int duration=c->map->actors[b->actor].data[1];
            unsigned remaining=0;
            if(duration>0 && state->timer>tick)
                remaining=((state->timer-tick)*64+duration/2)/(unsigned)duration;
            level=state->enabled ? 64-remaining : remaining;
            if(b->phase)wave_levels(l->level+b->phase,tick,level);
        }
        l->level[i]=level;
    }
    l->last_tick=tick;
}

static inline unsigned light_color(const WorldLighting *l,unsigned tag) {
    if(!(tag&32768))return tag;
    const uint16_t *p=l->records+(tag&32767);
    unsigned base=*p++,r=((base&31)<<6)+32,g=(((base>>5)&31)<<6)+32,b=((base>>10)<<6)+32;
    unsigned slot;
    do{
        slot=*p++;
        unsigned delta=*p++,a=l->level[slot&32767];
        r+=(delta&31)*a;g+=((delta>>5)&31)*a;b+=(delta>>10)*a;
    }while(!(slot&32768));
    return (r>=2048?31:r>>6) | ((g>=2048?31:g>>6)<<5) | ((b>=2048?31:b>>6)<<10);
}
#endif
#endif
