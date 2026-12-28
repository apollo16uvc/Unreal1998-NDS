#ifndef FLASH_LIGHTING_H
#define FLASH_LIGHTING_H
#include "campaign.h"
#include "dispersion.h"
#include "../prebuilt/weapon_lights.h"
#include <stdlib.h>
#include <string.h>
#include "../prebuilt/flash_palette.h"

/* PC LightRadius 9 means 250 Unreal units, scaled to 919 Vortex units.
 * One bit per source per primitive. Positions change the spatial mask,
 * animation only updates the colour. No extra geometry or texture pass. */
enum { FLASH_LIMIT=8, FLASH_RADIUS=919, FLASH_ARC_MATERIAL=73 };
typedef struct {
    int32_t p[3];
    unsigned zone;
    uint8_t rgb[3],moving;
    uint16_t radius;
    uint32_t scale;
    int32_t anchor[3];
} Flash;
typedef struct {
    Flash lights[FLASH_LIMIT];
    uint8_t *mask;
    unsigned count;
    uint8_t falloff[207];
    uint16_t arc[2];
    unsigned arcs,units;
} FlashLighting;

/* Vortex Q12 coordinates, 25 * (LightRadius + 1) Unreal units. */
enum { BOLT_RADIUS=552, HIT_RADIUS=644, FLARE_RADIUS=3126, MUZZLE_RADIUS=368,
       FLASH_MARGIN=160 };
static inline unsigned arc_power(unsigned tick){
    static const uint8_t levels[8]={14,16,12,17,14,13,16,18};
    return levels[tick/5%8];
}
static void flash_reset(FlashLighting *l,const MapFile *m){
    free(l->mask);
    memset(l,0,sizeof(*l));
    if(!m)return;
    l->units=m->unit_scale_q16;
    l->mask=calloc(m->scene.triangle_count,1);
    /* spatial_NonIncidence, quantized by squared distance. */
    for(unsigned i=0;i<sizeof(l->falloff);i++){
        unsigned r=0;
        while(r*r<i*4096)r++;
        l->falloff[i]=((102*FLASH_RADIUS-100*r)*64+50*FLASH_RADIUS)/(100*FLASH_RADIUS);
    }
    if(l->units==56129)return;
    for(unsigned i=0;i<m->mover_count && l->arcs<2;i++){
        const MoverDef *d=m->movers+i;
        if(d->count && m->mover_triangles[d->first].material==FLASH_ARC_MATERIAL)
            l->arc[l->arcs++]=i;
    }
}

static inline int flash_overlap(const int16_t *lo,const int16_t *hi,const int32_t *p,int radius){
    for(int k=0;k<3;k++)
        if(p[k]+radius<lo[k] || p[k]-radius>hi[k])return 0;
    return 1;
}

static void flash_mark(FlashLighting *l,const Scene *s,unsigned slot){
    const Flash *f=l->lights+slot;
    int radius=f->radius+(f->moving?FLASH_MARGIN:0);
    uint16_t stack[64]={0};
    unsigned top=1;
    while(top){
        const SceneTree *n=&s->tree[stack[--top]];
        if(!flash_overlap(n->low,n->high,f->anchor,radius))continue;
        if(!n->count){
            if(top+2>64)break;
            stack[top++]=n->first;stack[top++]=n->right;
            continue;
        }
        for(unsigned i=n->first;i<(unsigned)n->first+n->count;i++){
            const uint8_t *zones=s->triangle_zones[i];
            if((zones[0]!=f->zone && zones[1]!=f->zone) ||
               (s->flags[i]&(2|8)) || s->colors[i]==30*1057)continue;
            if(s->bounds && !flash_overlap(s->bounds[i].low,s->bounds[i].high,f->anchor,radius))continue;
            l->mask[i]|=1u<<slot;
        }
    }
}

/* Keep the exact position for the light calculation. A loose bounding
 * box lets a moving bolt or flare travel without rebuilding every mask
 * on every tick. Never reuse that box across a zone boundary. */
static void flash_add(FlashLighting *l,const Scene *s,uint64_t visible,
                      const int32_t *p,const uint8_t rgb[3],unsigned radius,
                      unsigned moving,unsigned *count,int *dirty){
    if(*count==FLASH_LIMIT)return;
    if(l->units==56129)radius=(radius*56129+120519)/241038;
    Flash *f=&l->lights[*count];
    int fresh=*count>=l->count || f->radius!=radius || f->moving!=moving;
    if(fresh || memcmp(f->p,p,sizeof(f->p))){
        unsigned zone=campaign_zone(s,p);
        if(!zone || !(visible&(UINT64_C(1)<<zone)))return;
        if(fresh || !moving || zone!=f->zone ||
           abs(f->anchor[0]-p[0])>FLASH_MARGIN || abs(f->anchor[1]-p[1])>FLASH_MARGIN ||
           abs(f->anchor[2]-p[2])>FLASH_MARGIN){
            f->zone=zone;f->radius=radius;f->moving=moving;
            /* Normalize squared distance to the shared R31 falloff curve. */
            f->scale=(4096u*FLASH_RADIUS*FLASH_RADIUS+radius*radius/2)/(radius*radius);
            memcpy(f->anchor,p,sizeof(f->anchor));
            *dirty=1;
        }
        memcpy(f->p,p,sizeof(f->p));
    }else if(!(visible&(UINT64_C(1)<<f->zone)))return;
    memcpy(f->rgb,rgb,3);
    (*count)++;
}

static void flash_tick(FlashLighting *l,const Campaign *c,uint64_t visible,
                       const Combat *weapon,const SceneCamera *eye){
    if(!l->mask)return;
    const Scene *s=&c->map->scene;
    unsigned count=0;
    int dirty=0;
    for(unsigned i=0;i<32;i++){
        const CampaignEffect *e=c->effects+i;
        if(!e->life || e->life>42 || (e->kind!=ACTOR_EXPLOSION && e->kind!=FX_BLAST_ALT))continue;
        flash_add(l,s,visible,e->position,flash_palette[42-e->life],FLASH_RADIUS,0,&count,&dirty);
    }
    /* Use the same cadence and blue-white hue as the arc halo. The
     * lower deck strip is fixed. The two chair arcs retract below the
     * floor and should stop emitting when their centres leave the room. */
    unsigned power=arc_power(c->ticks);
    uint8_t rgb[3]={power*14/31,power*17/31,power};
    if(l->units!=56129 && (visible&(UINT64_C(1)<<9))){
        const int32_t lower[3]={-9757,-5061,2295};
        /* Zone 9 has only large boundary quads. The closest wall is
         * 1235 units away and the back wall corners start at 2753. */
        flash_add(l,s,visible,lower,rgb,4*FLASH_RADIUS,0,&count,&dirty);
    }
    if(visible&(UINT64_C(1)<<7))for(unsigned i=0;i<l->arcs;i++){
        const MoverState *m=&c->movers.states[l->arc[i]];
        if(!m->active && !m->key)continue;
        int32_t center[3];
        for(int k=0;k<3;k++)center[k]=(m->bounds.low[k]+m->bounds.high[k])/2;
        flash_add(l,s,visible&(UINT64_C(1)<<7),center,rgb,FLASH_RADIUS,0,&count,&dirty);
    }
    /* Preserve scripted sources first. Reserve the next slots for
     * persistent flares and the pistol before transient bolts and hits. */
    for(unsigned i=0;i<32 && count<FLASH_LIMIT;i++){
        const CampaignDebris *d=&c->debris[i];
        if(d->kind!=5 || !d->life || d->life>585)continue;
        int32_t p[3];
        for(int j=0;j<3;j++)p[j]=d->position[j]/65536;
        flash_add(l,s,visible,p,flare_rgb,FLARE_RADIUS,1,&count,&dirty);
    }
    if(weapon && eye && !c->dead && !weapon->weapon && (weapon->owned&1)){
        unsigned stage=0,power=0;
        if(weapon->disp_state==DISP_CHARGE && weapon->charge_ticks){
            unsigned full=120+36*weapon->power_level;
            unsigned ticks=weapon->charge_ticks<full?weapon->charge_ticks:full;
            power=8+ ticks*48/full;
        }else if((weapon->disp_state==DISP_PRIMARY || weapon->disp_state==DISP_RELEASE)
                 && weapon->anim_ticks<6){
            stage=weapon->shot_tier<5?weapon->shot_tier:0;
            power=(6-weapon->anim_ticks)*10;
        }
        if(power){
            int32_t p[3];campaign_muzzle(c,eye,p);
            uint8_t glow[3];
            for(int k=0;k<3;k++)glow[k]=(bolt_rgb[stage][k]*power+32)>>6;
            flash_add(l,s,visible,p,glow,MUZZLE_RADIUS,1,&count,&dirty);
        }
    }
    for(unsigned i=0;i<12 && count<FLASH_LIMIT;i++){
        const CampaignProjectile *bolt=c->projectiles+i;
        if(!bolt->life)continue;
        unsigned stage=(bolt->charged>>1)&7;
        int32_t p[3];
        for(int j=0;j<3;j++)p[j]=bolt->position[j]/65536;
        static const uint8_t rocket_rgb[3]={21,10,3},sting_rgb[3]={4,16,5};
        const uint8_t *color=bolt->charged==NY_ROCKET?rocket_rgb:
                             bolt->charged==NY_STING?sting_rgb:bolt_rgb[stage<5?stage:0];
        flash_add(l,s,visible,p,color,BOLT_RADIUS,1,&count,&dirty);
    }
    for(unsigned i=0;i<4 && count<FLASH_LIMIT;i++){
        const ImpactLight *hit=&c->impacts[(c->impact_cursor-1-i)&3];
        unsigned age=c->ticks-hit->born;
        if(!hit->active || age>=42)continue;
        unsigned palette=hit->stage<3?hit->stage:3;
        flash_add(l,s,visible,hit->position,impact_rgb[palette][age],HIT_RADIUS,0,&count,&dirty);
    }
    if(count && (dirty || count!=l->count)){
        memset(l->mask,0,s->triangle_count);
        for(unsigned j=0;j<count;j++)flash_mark(l,s,j);
    }
    l->count=count;
}

static inline unsigned flash_color(const FlashLighting *l,unsigned mask,int x,int y,int z,
                                   unsigned color){
    unsigned r=32,g=32,b=32;
    while(mask){
        unsigned bit=mask&-mask;
        const Flash *f=l->lights+__builtin_ctz(bit);
        mask-=bit;
        int dx=x-f->p[0],dy=y-f->p[1],dz=z-f->p[2];
        unsigned d=(unsigned)(dx*dx)+(unsigned)(dy*dy)+(unsigned)(dz*dz);
        if(d>(unsigned)f->radius*f->radius)continue;
        unsigned level=l->falloff[((d>>8)*f->scale)>>16];
        r+=level*f->rgb[0];g+=level*f->rgb[1];b+=level*f->rgb[2];
    }
    r=(color&31)+(r>>6);g=((color>>5)&31)+(g>>6);b=(color>>10)+(b>>6);
    return (r>31?31:r)|((g>31?31:g)<<5)|((b>31?31:b)<<10);
}
static unsigned flash_model(const FlashLighting *l,const Scene *s,const int32_t *p,unsigned color){
    unsigned mask=0,zone=0;
    for(unsigned i=0;i<l->count;i++){
        const Flash *f=l->lights+i;
        int radius=f->radius;
        if(abs(f->p[0]-p[0])>radius || abs(f->p[1]-p[1])>radius ||
           abs(f->p[2]-p[2])>radius)continue;
        if(!zone)zone=campaign_zone(s,p);
        if(zone==f->zone)mask|=1u<<i;
    }
    return mask?flash_color(l,mask,p[0],p[1],p[2],color):color;
}
#endif
