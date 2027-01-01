#include "campaign.h"
#include "dispersion.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Vortex2.unr export indices, independent of the packed actor order. */
enum { VORTEX_HALL=7548, VORTEX_DUCT=7407, MEDICAL_DOOR=2645,
       DUCT_BLAST=2594, DUCT_EXIT=2593 };
/* Let the first fireball grow across the aperture before AlarmPoint2
 * consumes the pawn. Blast timing varies with the ExplosionChain seed. */
enum { DUCT_COVER_TICKS=6 };

static unsigned random_value(Campaign *c){c->random=c->random*1664525u+1013904223u;return c->random>>8;}
void campaign_sound(Campaign *c,unsigned actor,unsigned sample,int loop) {
    if(!sample)return;
    if(c->sound_count==32){c->dropped_sounds++;return;}
    c->sounds[c->sound_count++]=(CampaignSound){sample,actor,loop};
}
/* Inventory.PrioritizeArmor walks the strongest protection first.
 * The HUD displays the sum while suits exclude one another. */
static void armor_sync(Campaign *c,Player *p){
    Survival *v=&c->survival;
    p->armor=v->vest+v->kevlar+c->items.amount[ITEM_TOXIN];
    c->armor_absorption=v->vest?90:v->kevlar?80:p->armor?50:0;
}
static void armor_import(Campaign *c,Player *p){
    Survival *v=&c->survival;
    if(v->vest || v->kevlar || p->armor<=0 || c->items.amount[ITEM_TOXIN])return;
    if(c->armor_absorption==80)v->kevlar=p->armor;
    else if(c->armor_absorption==50)c->items.amount[ITEM_TOXIN]=p->armor;
    else v->vest=p->armor;
}
static int absorb(unsigned *charge,int damage,int percent){
    unsigned used=(unsigned)damage*percent/100;
    if(used>*charge)used=*charge;
    *charge-=used;
    return damage-(int)used;
}
void campaign_damage(Campaign *c,Player *p,int damage) {
    if(damage<=0 || p->health<=0)return;
    armor_import(c,p);
    damage=absorb(&c->survival.vest,damage,90);
    damage=absorb(&c->survival.kevlar,damage,80);
    unsigned suit=c->items.amount[ITEM_TOXIN];
    damage=absorb(&suit,damage,50);
    c->items.amount[ITEM_TOXIN]=suit;
    armor_sync(c,p);
    p->health=p->health>damage?p->health-damage:0;
}
void campaign_landing(Campaign *c,Player *p,int speed){
    if(speed>2000){p->health=0;return;}
    if(speed>=1100)campaign_damage(c,p,15*(speed-1050)/100);
    if(speed>455){
        int32_t point[3];
        for(int j=0;j<3;j++)point[j]=p->position[j]/65536;
        campaign_noise(c,point,(unsigned)speed*1000/650);
    }
    if(speed>252)p->eye-=(speed>1300?13:speed/100)*p->scale;
}
static int player_blocker(const ActorDef *actor) {
    return actor->type==ACTOR_STEEL || actor->type==ACTOR_BREAKABLE || actor->type==ACTOR_SKAARJ || ny_pawn(actor->type) || (actor->type==ACTOR_BLOCK_ALL && actor->data[0]);
}
static int needs_tick(unsigned type) {
    if(ny_pawn(type) || type==ACTOR_BIRD || type==ACTOR_RABBIT || type==ACTOR_FLYING_BODY || type==ACTOR_SCHOOL || type==ACTOR_SWARM)return 1;
    switch (type) {
        case ACTOR_SKAARJ: case ACTOR_EARTHQUAKE: case ACTOR_EXPLOSION:
        case ACTOR_GLASS: case ACTOR_SMOKE: case ACTOR_FACTORY: case ACTOR_DYNAMIC_SOUND:
            return 1;
        default: return 0;
    }
}
static int needs_touch(unsigned type) {
    return type && type<ACTOR_SKAARJ && type!=ACTOR_STEEL && type!=ACTOR_SEAWEED && type!=ACTOR_MOVER &&
           type!=ACTOR_DISPATCHER && type!=ACTOR_SPECIAL_EVENT &&
           (type<ACTOR_EARTHQUAKE || type>ACTOR_SPAWNPOINT);
}
static int actors_clear(Campaign *c,const int32_t point[3],const int32_t extent[3]) {
    for (unsigned slot=0;slot<c->blocker_count;slot++) {
        unsigned i=c->blockers[slot];
        const ActorDef *a=&c->map->actors[i];
        int npc=(a->type==ACTOR_SKAARJ || ny_pawn(a->type)) && !c->states[i].used && c->states[i].health>0;
        if((a->type==ACTOR_STEEL || a->type==ACTOR_BREAKABLE) && !c->states[i].used && c->states[i].phase!=LOOT_RELEASED)npc=1;
        if((!npc && (a->type!=ACTOR_BLOCK_ALL || !a->data[0])) || !c->states[i].enabled)continue;
        const int32_t *position=npc ? c->states[i].position : NULL;
        int64_t dx=point[0]-(position?position[0]:a->position[0]),dz=point[2]-(position?position[2]:a->position[2]),r=a->radius+(extent[0]>extent[2]?extent[0]:extent[2]);
        if(abs(point[1]-(position?position[1]:a->position[1]))<a->height+extent[1] && dx*dx+dz*dz<r*r)return 0;
    }
    return 1;
}
int campaign_open(void *context,const int32_t point[3],const int32_t extent[3]){
    Campaign *c=context;
    return movers_open(&c->movers,point,extent) && actors_clear(c,point,extent);
}
unsigned campaign_zone(const Scene *scene,const int32_t point[3]) {
    if (!scene->plane_zones || !scene->plane_count) return 0;
    int node=0;
    for (unsigned depth=0;depth<scene->plane_count;depth++) {
        const ScenePlane *plane=&scene->planes[node];
        int64_t distance=-(int64_t)plane->distance*16384;
        for (int j=0;j<3;j++) distance+=(int64_t)plane->normal[j]*point[j];
        unsigned side=distance>0;
        int next=side?plane->front:plane->back;
        if (next<0) return scene->plane_zones[node][side];
        node=next;
    }
    return 0;
}
static void position_cue(Campaign *c,unsigned kind,unsigned sample,const int32_t point[3]) {
    if (c->cue_count>=24) return;
    PositionCue *cue=&c->cues[c->cue_count++];
    cue->kind=kind;cue->sample=sample;memcpy(cue->point,point,sizeof(cue->point));
}
static CampaignEffect *spawn_fx(Campaign *c,unsigned kind,unsigned life,unsigned size,const int32_t point[3]) {
    for (unsigned i=0;i<32;i++) if (!c->effects[i].life) {
        CampaignEffect *e=&c->effects[i];
        *e=(CampaignEffect){.kind=kind,.life=life,.size=size};
        memcpy(e->position,point,sizeof(e->position));return e;
    }
    return NULL;
}
static unsigned actor_role(const char *name) {
    if (!strcmp(name,"Flare")) return ROLE_FLARE;
    static const struct {const char *name;unsigned item;} gear[]={
        {"Flashlight",ITEM_FLASHLIGHT},{"SearchLight",ITEM_SEARCHLIGHT},
        {"SCUBAGear",ITEM_SCUBA},{"ToxinSuit",ITEM_TOXIN}
    };
    for(unsigned i=0;i<sizeof(gear)/sizeof(gear[0]);i++)
        if(!strcmp(name,gear[i].name))return ROLE_FLARE+gear[i].item-ITEM_FLARE;
    if (!strncmp(name,"MaleBody",8) || !strcmp(name,"FemaleBody") || !strcmp(name,"NaliCarcass"))
        return ROLE_BODY;
    return ROLE_NONE;
}
/* The packed NyLeve file used a single pawn cylinder. Its owned actor
 * chunk is writable until campaign_init publishes it to the simulation.
 * Preserve the level's individual LesserBrute health overrides. */
void nyleve_prepare(MapFile *map){
    if(!map->allocation || map->unit_scale_q16!=56129)return;
    static const uint8_t defaults[][3]={
        {42,42,0}, {28,36,50}, {27,12,78}, {24,48,40}
    };
    for(unsigned i=0;i<map->actor_count;i++){
        ActorDef *a=(ActorDef *)map->actors+i;
        if(!a->type && (unsigned)a->data[0]<map->string_bytes){
            const char *name=map->strings+a->data[0];
            int barrel=!strcmp(name,"SteelBarrel");
            if(barrel || !strcmp(name,"SteelBox")){
                a->type=ACTOR_STEEL;a->radius=barrel?12:25;a->height=barrel?20:22;
            }else if(!strcmp(name,"SeaWeed"))a->type=ACTOR_SEAWEED;
        }
        if(!ny_pawn(a->type) || a->radius!=34 || a->height!=34)continue;
        const uint8_t *d=defaults[a->type-ACTOR_BRUTE];
        a->radius=(d[0]*map->unit_scale_q16+32768)>>16;
        a->height=(d[1]*map->unit_scale_q16+32768)>>16;
        if(d[2])a->data[0]=d[2];
        a->data[3]=((a->type==ACTOR_TENTACLE?1000:1500)*map->unit_scale_q16+32768)>>16;
    }
    /* Slots are resolved at bake time. Validate the map before assigning
     * orders. Spare actor data words hold immutable script operands. */
    if(map->actor_count!=946 || map->actors[763].export_index!=4484)return;
    /* Legacy actor packs omitted PlayerBumpEvent on CaveLift and WaLift.
     * Both send their own tag in NyLeve.unr. */
    for(unsigned i=0;i<map->actor_count;i++){
        ActorDef *a=(ActorDef *)map->actors+i;
        if(a->type==ACTOR_MOVER && (a->export_index==4097 || a->export_index==4524))
            a->data[12]=a->tag;
    }
    static const uint16_t containers[][8]={
#include "../prebuilt/nyleve_loot.h"
    };
    for(unsigned j=0;j<sizeof(containers)/sizeof(*containers);j++){
        const uint16_t *r=containers[j];
        ActorDef *a=(ActorDef *)map->actors+r[0];
        if(a->export_index!=r[1])continue;
        // Keep the body on its original blood and gib damage path.
        a->type=r[7];
        a->radius=r[3];a->height=r[4];
        a->data[12]=r[2];a->data[13]=r[5];a->data[14]=r[6];
    }
    static const int16_t orders[][10]={
#include "../prebuilt/nyleve_orders.h"
    };
    unsigned members=0;
    for(unsigned i=0;i<sizeof(orders)/sizeof(*orders);i++){
        const int16_t *r=orders[i];
        ActorDef *a=(ActorDef *)map->actors+r[0];
        if(a->export_index!=r[1])continue;
        if(r[2]==NY_FACTORY){
            const ActorDef *prototype=map->actors+r[6];
            a->type=prototype->type;
            a->data[0]=prototype->data[0];a->data[3]=prototype->data[3];
            a->data[14]=a->event;a->event=0;
        }
        if(r[2]==NY_BIRD){a->type=ACTOR_BIRD;a->radius=19;a->height=5;}
        if(r[2]==NY_RABBIT){a->type=ACTOR_RABBIT;a->radius=16;a->height=11;}
        if(r[2]==NY_THROW)a->type=ACTOR_THROW;
        if(r[2]==NY_BODY)a->type=ACTOR_FLYING_BODY;
        for(int k=0;k<7;k++)a->data[7+k]=r[3+k];
        if(r[2]==NY_SCHOOL || r[2]==NY_SWARM){
            a->type=r[2]==NY_SCHOOL?ACTOR_SCHOOL:ACTOR_SWARM;
            a->data[11]=members;members+=a->data[7];
        }
        a->data[15]=r[2];
    }
    /* Capacity is one for each factory. Reuse its saved actor state and
     * the prototype mesh, with a separate dormant phase before spawn. */
    for(unsigned i=0;i<map->actor_count;i++){
        ActorDef *a=(ActorDef *)map->actors+i;
        if(ny_pawn(a->type) && a->data[15]==NY_FACTORY){
            const ActorDef *p=map->actors+a->data[10];
            a->data[1]=a->radius;a->data[2]=a->height;
            a->radius=p->radius;a->height=p->height;
        }
    }
}
#include "encounters.h"
int campaign_init(Campaign *c,const MapFile *map,int translator_owned) {
    *c=(Campaign){.map=map,.has_translator=translator_owned,.random=1,.skill=1};
    if (!movers_init(&c->movers,map)) return 0;
    if (!map->actor_count) return 1;
    unsigned blockers=0,ticking=0,touching=0;
    for (unsigned i=0;i<map->actor_count;i++) {
        const ActorDef *actor=&map->actors[i];
        if((ny_pawn(actor->type) && actor->type!=ACTOR_NALI) || actor->type==ACTOR_SKAARJ){
            if(c->listener_count==NY_LISTENERS){movers_release(&c->movers);return 0;}
            c->listeners[c->listener_count++]=i;
        }
        if(actor->type==ACTOR_SCHOOL || actor->type==ACTOR_SWARM){
            if(actor->data[7]<1 || actor->data[7]>31 || actor->data[11]!=(int)c->flock_count){
                movers_release(&c->movers);return 0;
            }
            c->flock_count+=actor->data[7];
        }
        blockers+=player_blocker(actor) || actor->type==ACTOR_BLOCK_MONSTERS;
        ticking+=needs_tick(actor->type);
        if (!actor->type) c->role[i]=actor_role(campaign_string(c,actor->data[0]));
        else if(actor->type==ACTOR_LOOT_BODY)c->role[i]=ROLE_BODY;
        touching+=needs_touch(actor->type) || c->role[i]>=ROLE_FLARE;
    }
    /* Reserve a member route and a controller route per flock slot. */
    size_t bytes=(map->actor_count+c->flock_count)*sizeof(*c->states)+2*c->flock_count*sizeof(FlockRoute)+(blockers+ticking+touching)*sizeof(uint16_t);
    c->states=calloc(1,bytes);
    if (!c->states) { movers_release(&c->movers);return 0; }
    c->flock=(FlockRoute *)(c->states+map->actor_count+c->flock_count);
    c->blockers=(uint16_t *)(c->flock+2*c->flock_count);
    c->monster_blockers=blockers;
    c->tick_actors=c->blockers+blockers;
    c->touch_actors=c->tick_actors+ticking;
    for (unsigned i=0;i<map->actor_count;i++) {
        if (player_blocker(&map->actors[i])) c->blockers[c->blocker_count++]=(uint16_t)i;
        /* Monster-only barriers live at the tail, outside player and projectile lists. */
        if(map->actors[i].type==ACTOR_BLOCK_MONSTERS)c->blockers[--blockers]=(uint16_t)i;
        if (needs_tick(map->actors[i].type)) c->tick_actors[c->tick_actor_count++]=(uint16_t)i;
        if (needs_touch(map->actors[i].type) || c->role[i]>=ROLE_FLARE) c->touch_actors[c->touch_actor_count++]=(uint16_t)i;
        const ActorDef *a=&map->actors[i];ActorState *s=&c->states[i];s->enabled=!!(a->flags&2);s->last_sound=-1;
        if(a->type==ACTOR_FRUIT)s->timer=510+((i*7919u+c->random)%181);
        if(a->type==ACTOR_TRANSLATOR && translator_owned)s->used=1;
        for(int j=0;j<3;j++)s->position[j]=a->position[j];
        s->health=a->type>=50 ? a->data[0] : 0;s->yaw=a->type>=50 ? a->data[6] : 0;
        if(ny_pawn(a->type)){
            if(a->data[15]==NY_FACTORY){s->phase=NY_DORMANT;s->health=0;s->used=1;}
            else if(a->data[7]){s->phase=NY_PATROL;s->last_sound=a->data[7];}
        }
        if(a->type==ACTOR_SCHOOL || a->type==ACTOR_SWARM)s->health=0;
        if(a->type==ACTOR_BIRD || a->type==ACTOR_RABBIT){
            s->yaw=a->type==ACTOR_RABBIT?a->data[11]:(int)((i*8731)&32767);
            s->health=a->type==ACTOR_BIRD?17:0;
            if(a->type==ACTOR_BIRD && a->data[7])s->phase=NY_DORMANT;
        }
        if(!a->type && !strcmp(campaign_string(c,a->data[0]),"BubbleGenerator"))c->emitter=i+1;
        if (!a->type && !strcmp(campaign_string(c,a->data[0]),"WaterZone")) {
            unsigned zone=campaign_zone(&map->scene,s->position);
            if(zone && zone<64){
                c->water_zones|=UINT64_C(1)<<zone;
                if(a->event)c->bubble_zones|=UINT64_C(1)<<zone;
            }
        }
        if(a->type==ACTOR_DYNAMIC_SOUND) {
            unsigned n=0;while(n<6 && a->data[n])n++;
            if(n && a->data[10]){s->last_sound=(int)(random_value(c)%n);campaign_sound(c,i,(unsigned)a->data[s->last_sound],0);}
            unsigned range=a->data[7]>a->data[6] ? (unsigned)(a->data[7]-a->data[6]) : 0;
            s->timer=(unsigned)a->data[6]+(range?random_value(c)%range:0);
        }
        if(a->type==ACTOR_SKAARJ && a->export_index==VORTEX_DUCT)s->phase=SKAARJ_DUCT_WAIT;
        if(a->type==ACTOR_MOVER && a->export_index==MEDICAL_DOOR)c->medical_door=a;
        if(a->type==ACTOR_TRIGGER && a->export_index==DUCT_BLAST){
            c->duct_blast=s;c->duct_event=a->event;
        }
        if(a->type==ACTOR_TRIGGER && a->export_index==DUCT_EXIT)c->duct_exit=s;
        if(a->type==ACTOR_TRIGGER_LIGHT)s->enabled=(unsigned)a->data[0];
        /* Ambient layers are selected directly from the map on every
         * audio refresh. Only one-shots need a startup queue entry. */
    }
    return 1;
}
void campaign_release(Campaign *c) { movers_release(&c->movers);free(c->states);memset(c,0,sizeof(*c)); }
const char *campaign_string(const Campaign *c,int offset) {
    return offset<0 || (unsigned)offset>=c->map->string_bytes ? "" : c->map->strings+offset;
}
static int queue(Campaign *c,unsigned event,unsigned delay,int untrigger,int other) {
    if (!event) return 0;
    if (c->pending_count>=128) { c->unhandled_events++;return 0; }
    c->pending[c->pending_count++]=(PendingEvent){event,c->ticks+delay,untrigger,other};
    return 1;
}
void campaign_event(Campaign *c,unsigned event,int untrigger) { queue(c,event,0,untrigger,-1); }
static CampaignDebris *new_debris(Campaign *c,unsigned owner) {
    for(unsigned i=0;i<32;i++)if(!c->debris[i].life){c->debris[i]=(CampaignDebris){.owner=owner};return &c->debris[i];}
    /* Retire cosmetic chips and settled shards before dropping gameplay
     * objects. Never reuse live flares, moving actors or factory slots. */
    CampaignDebris *old=NULL;
    for(unsigned i=0;i<32;i++){
        CampaignDebris *d=c->debris+i;
        if(d->kind==WALL_CHIP){old=d;break;}
        if((d->kind==CONTAINER_FRAGMENT || d->kind==2 || d->kind==3) &&
           d->bounces>=4 && (!old || d->life<old->life))old=d;
    }
    if(old)*old=(CampaignDebris){.owner=owner};
    return old;
}
/* Gameplay motion and lit flares may displace a flying shard as a
 * last resort. Cosmetic spawns never have this privilege. */
static CampaignDebris *motion_slot(Campaign *c,unsigned owner){
    CampaignDebris *d=new_debris(c,owner);
    if(d)return d;
    for(unsigned i=0;i<32;i++){
        CampaignDebris *part=c->debris+i;
        if(part->kind==CONTAINER_FRAGMENT && (!d || part->life<d->life))d=part;
    }
    if(d)*d=(CampaignDebris){.owner=owner};
    return d;
}
#include "impacts.h"
static void glass_debris(Campaign *c,unsigned owner) {
    const ActorDef *a=&c->map->actors[owner];
    for(int n=0;n<a->data[5] && n<30;n++) {
        CampaignDebris *d=new_debris(c,owner);if(!d)break;
        d->life=180;d->kind=2;d->mesh=1+random_value(c)%11;d->texture=(unsigned)a->data[7];d->size=(unsigned)a->data[6];
        d->yaw=(int)(random_value(c)&32767);d->pitch=(int)(random_value(c)&32767);
        for(int j=0;j<3;j++) {
            int spread=(int)(random_value(c)%65536)-32768;
            d->position[j]=(a->position[j]+(int)((int64_t)a->data[9]*spread/32768))*65536;
            d->velocity[j]=(int32_t)((int64_t)a->data[10]*spread/30);
        }
        c->spawned_glass++;
    }
}
static int factory_spawn(Campaign *c,unsigned owner,const SceneCamera *camera) {
    const ActorDef *a=&c->map->actors[owner];ActorState *state=&c->states[owner];
    unsigned active=0;for(unsigned i=0;i<32;i++)active+=c->debris[i].life && c->debris[i].kind==1 && c->debris[i].owner==owner;
    if(active>=(unsigned)a->data[1] || !state->health)return 0;
    unsigned spots[16],count=0;
    for(unsigned i=0;i<c->map->actor_count && count<16;i++){
        const ActorDef *spot=c->map->actors+i;
        if(spot->type==ACTOR_SPAWNPOINT && spot->tag==a->tag && c->states[i].enabled)spots[count++]=i;
    }
    unsigned first=count>1?random_value(c)%count:0;
    for(unsigned j=0;j<count;j++){
        unsigned i=spots[(first+j)%count];
        const ActorDef *spot=c->map->actors+i;
        int32_t at[3];for(int j=0;j<3;j++)at[j]=spot->position[j];
        if(a->data[4]) {
            int32_t f[3],r[3],u[3];scene_axes(camera,f,r,u);int64_t facing=0;
            for(int j=0;j<3;j++)facing+=(int64_t)f[j]*(at[j]-camera->position[j]);
            SceneHit hit;unsigned mover;
            if(facing>0 && !scene_trace(&c->map->scene,camera->position,at,&hit) && !movers_trace(&c->movers,camera->position,at,&hit,&mover))continue;
        }
        CampaignDebris *d=new_debris(c,owner);if(!d)return 0;
        *d=(CampaignDebris){.owner=owner,.life=1200,.kind=1,.size=256,.yaw=spot->data[0]};
        for(int j=0;j<3;j++)d->position[j]=at[j]*65536;
        c->spawned_gibs++;
        if(!--state->health)state->phase=2;
        queue(c,spot->event,0,0,(int)i);
        return 1;
    }
    return 0;
}
void campaign_toggle_item(Campaign *c,unsigned item) {
    if(item!=ITEM_FLASHLIGHT && item!=ITEM_SEARCHLIGHT && item!=ITEM_SCUBA)return;
    if(c->items.amount[item]){
        c->items.active^=1u<<item;
        if(item==ITEM_SCUBA)c->survival.scuba_ticks=0;
        else c->survival.light_ticks=0;
    }
}
void campaign_throw_flare(Campaign *c,const Player *p,const SceneCamera *camera) {
    if (!c->items.amount[ITEM_FLARE] || camera->paused || p->health<=0) return;
    CampaignDebris *d=motion_slot(c,0);
    if (!d) return;
    *d=(CampaignDebris){.life=600,.kind=5,.mesh=14,.size=256,.yaw=camera->yaw};
    int32_t f[3],r[3],u[3];scene_axes(camera,f,r,u);
    for (int j=0;j<3;j++) {
        d->position[j]=p->position[j]+(int32_t)((int64_t)p->scale*(10*r[j]-20*u[j])/4096);
        d->velocity[j]=p->velocity[j]+(int32_t)((int64_t)p->scale*450*f[j]/(60*4096));
    }
    d->velocity[1]+=p->scale*100/60;
    c->items.amount[ITEM_FLARE]--;
    position_cue(c,CUE_FLARE,0,camera->position);
}
static void flare_blast(Campaign *c,Player *p,const int32_t at[3]);
static void debris_tick(Campaign *c,Player *p,const SceneCamera *view) {
    int splash=0,clatter=0;
    for(unsigned i=0;i<32;i++) {
        CampaignDebris *d=&c->debris[i];if(!d->life)continue;
        if(d->kind==ACTOR_MOTION)continue;
        d->life--;
        if (d->kind==5 && !d->life) {
            int32_t at[3];for (int j=0;j<3;j++) at[j]=d->position[j]/65536;
            position_cue(c,CUE_FLARE_END,0,at);
            flare_blast(c,p,at);
            at[1]+=(int)((int64_t)p->scale*9/65536);
            spawn_fx(c,ACTOR_EXPLOSION,42,256,at);
            continue;
        }
        if(!d->life || d->kind==4)continue;
        int shard=d->kind==CONTAINER_FRAGMENT || d->kind==2 || d->kind==WALL_CHIP;
        int32_t from[3],to[3];
        for(int j=0;j<3;j++)from[j]=d->position[j]/65536;
        if(d->bounces>=4){
            /* Fragment.Dying checks visibility every 1.5 s. Stagger probes. */
            if(shard && (c->ticks+i*7)%90==0){
                int32_t f[3],r[3],u[3];scene_axes(view,f,r,u);
                int64_t depth=0;
                for(int k=0;k<3;k++)depth+=(int64_t)f[k]*(from[k]-view->position[k]);
                SceneHit h;
                if(depth<0 || scene_trace(&c->map->scene,view->position,from,&h))d->life=0;
            }
            continue;
        }
        int gravity=950;
        int wet=(shard || d->kind==3) && c->water_zones && wet_point(c,from);
        if(wet){
            int wood=d->kind==CONTAINER_FRAGMENT && d->owner<c->map->actor_count && c->map->actors[d->owner].data[12];
            gravity=wood?-100:95;
            for(int j=0;j<3;j++)d->velocity[j]=d->velocity[j]*15/16;
        }
        d->velocity[1]-=(int32_t)((int64_t)c->map->unit_scale_q16*gravity/3600);
        for(int j=0;j<3;j++)to[j]=(d->position[j]+d->velocity[j])/65536;
        SceneHit hit;
        int collided=scene_trace(&c->map->scene,from,to,&hit);
        if(d->kind==5 || d->kind==3 || shard){
            unsigned mover;SceneHit moving_hit;
            if(movers_trace(&c->movers,from,to,&moving_hit,&mover) && (!collided || moving_hit.fraction<hit.fraction)){
                hit=moving_hit;collided=1;
            }
        }
        if(collided) {
            int64_t dot=0,speed=0;for(int j=0;j<3;j++){dot+=(int64_t)d->velocity[j]*hit.normal[j]/16384;speed+=(int64_t)d->velocity[j]*d->velocity[j];}
            const ActorDef *owner=d->owner<c->map->actor_count?c->map->actors+d->owner:NULL;
            int64_t threshold=(int64_t)c->map->unit_scale_q16*350/60;
            if(owner && d->kind==1 && speed>threshold*threshold)position_cue(c,CUE_ACTOR,(unsigned)owner->data[7+random_value(c)%5],hit.position);
            else if(owner && d->kind==2 && !d->bounces)position_cue(c,CUE_ACTOR,(unsigned)owner->data[random_value(c)&1 ? 1 : 3],hit.position);
            else if(d->kind==3 && !d->bounces)position_cue(c,CUE_GIB,0,hit.position);
            if(owner && d->kind==CONTAINER_FRAGMENT && !d->bounces && !clatter){
                threshold=(int64_t)c->map->unit_scale_q16*100/60;
                if(speed>threshold*threshold){
                    unsigned sound=owner->data[12]?HIT_WOOD1:HIT_TINK1;
                    position_cue(c,CUE_SURFACE,sound+(d->mesh&1),hit.position);
                    clatter=1;
                }
            }
            d->bounces++;
            for(int j=0;j<3;j++) {
                int push=(int)((int64_t)c->map->unit_scale_q16*(d->kind==1 ? 3 : 2)/65536)+1;
                d->position[j]=(hit.position[j]+hit.normal[j]*push/16384)*65536;
                d->velocity[j]=(int32_t)(((int64_t)d->velocity[j]-2*dot*hit.normal[j]/16384)*(d->kind==1 ? 8 : d->kind==5 ? 6 : d->kind==3 ? 7 : 5)/10);
            }
            threshold=(int64_t)c->map->unit_scale_q16*120/60;
            if(shard){
                /* 50% restitution. Only settle on upward-facing surfaces. */
                if(hit.normal[1]>11468 && (speed<threshold*threshold || d->kind==WALL_CHIP)){
                    d->bounces=4;d->pitch=0;
                }else if(d->bounces>=4)d->bounces=3;
            }else if(speed<threshold*threshold)d->bounces=4;
        } else {
            for(int j=0;j<3;j++)d->position[j]+=d->velocity[j];
            if(shard && !wet && c->water_zones && wet_point(c,to)){
                for(int j=0;j<3;j++)d->velocity[j]/=5;
                if(!splash){
                    spawn_fx(c,FX_RING,24,128,to);
                    position_cue(c,CUE_WATER_IN,0,to);
                    splash=1;
                }
            }
        }
        if(d->kind==1)for(int j=0;j<3;j++)c->states[d->owner].position[j]=d->position[j]/65536;
        if((d->kind==3 || shard) && d->bounces<4){
            static const unsigned spin[]={256,192,144,108};
            unsigned rate=shard?spin[d->bounces]:256;
            if(wet)rate/=5;
            d->yaw=(d->yaw+(183+37*d->mesh)*rate/256)&32767;
            d->pitch=(d->pitch+(315+13*(shard?d->mesh:d->owner))*rate/256)&32767;
        }
        if(d->kind==5){d->yaw=(d->yaw+353)&32767;d->pitch=(d->pitch+179)&32767;}
    }
}
static void projectile_tick(Campaign *c,Player *p);
static int campaign_trace(Campaign *c,const int32_t from[3],const int32_t to[3],SceneHit *hit,int *actor);
#include "survival.h"
enum DamageSource { PLAYER_ENERGY, PLAYER_BULLET, OTHER_DAMAGE };
static void damage_from(Campaign *c,unsigned actor,unsigned damage,const int32_t at[3],const int32_t origin[3],enum DamageSource source,int momentum);
static void damage_actor(Campaign *c,unsigned actor,unsigned damage,const int32_t at[3]){
    damage_from(c,actor,damage,at,at,OTHER_DAMAGE,0);
}
void campaign_shot(Campaign *c,Combat *b,int damage) {
    campaign_noise(c,b->origin,1000);
    if(!b->weapon) {
        b->impact_life=b->beam_life=0;
        for(unsigned i=0;i<12;i++)if(!c->projectiles[i].life){
            CampaignProjectile *bolt=&c->projectiles[i];*bolt=(CampaignProjectile){.life=360,.damage=c->next_damage?c->next_damage:15,.charged=c->next_charged};
            int32_t direction[3],r[3],u[3];SceneCamera camera={0};
            for(int j=0;j<3;j++)direction[j]=b->end[j]-b->origin[j];
            /* Combat's trace endpoint is not an aim vector when a wall is near.
             * The full direction is supplied by the weapon tick below. */
            camera.yaw=c->aim_yaw;camera.pitch=c->aim_pitch;scene_axes(&camera,direction,r,u);
            for(int j=0;j<3;j++){bolt->position[j]=b->origin[j]*65536;bolt->velocity[j]=(int32_t)((int64_t)direction[j]*c->map->unit_scale_q16*1300/(4096*60));}
            break;
        }
        c->next_damage=c->next_charged=0;return;
    }
    SceneHit hit;int actor;
    if(!campaign_trace(c,b->origin,b->end,&hit,&actor))return;
    b->impact=hit;b->impact_life=18;memcpy(b->end,hit.position,sizeof(b->end));
    unsigned seed=c->ticks*2654435761u+b->shots*7919u;
    bullet_impact(c,b,actor,seed);
    if(actor>=0)damage_from(c,(unsigned)actor,(unsigned)damage,hit.position,b->origin,
                            PLAYER_BULLET,impact_rand(&seed)%5?3000:15000);
}
static void receive_message(Campaign *c,const ActorDef *a) {
    if (!c->has_translator) return;
    if (*campaign_string(c,a->data[0]) || *campaign_string(c,a->data[1])) {
        c->message=a->data[0];c->hint=a->data[1];c->pickup_sound=4;
    }
}
static void chair_slump(Campaign *c,unsigned actor) {
    ActorState *s=&c->states[actor];
    if(s->phase)return;
    s->phase=1;s->timer=c->ticks;
    campaign_sound(c,actor,(unsigned)c->map->actors[actor].data[0],0);
}
static int ny_signal(Campaign *c,unsigned i);
#include "events.h"
static void dispatch(Campaign *c,PendingEvent event,Player *p) {
    c->event_count++;
    for (unsigned i=0;i<c->map->actor_count;i++) {
        const ActorDef *a=&c->map->actors[i];ActorState *s=&c->states[i];
        if (a->tag!=event.event) continue;
        if(c->emitter==i+1){
            s->timer=event.untrigger?0:c->ticks+18;s->health=15;continue;
        }
        if(!event.untrigger && a->type>=ACTOR_BRUTE && ny_signal(c,i))continue;
        if(a->type==ACTOR_CHAIR && !event.untrigger)chair_slump(c,i);
        else if (a->type==ACTOR_MOVER) movers_trigger(&c->movers,i,event.untrigger);
        else if (a->type==ACTOR_DISPATCHER && s->enabled && !event.untrigger) {
            if(!s->phase){
                s->last_sound=event_instigator(c,event.other);
                dispatcher_next(c,i,0);
            }
        } else if (a->type==ACTOR_TRANSLATOR_EVENT && !event.untrigger) receive_message(c,a);
        else if (a->type==ACTOR_SPECIAL_EVENT && !event.untrigger) {
            if (*campaign_string(c,a->data[0])) { c->message=a->data[0];c->hint=0; }
            int target=a->data[2]==2?event_instigator(c,event.other):event.other;
            if(a->data[2]==1 && target==-1)campaign_damage(c,p,a->data[1]);
            else if(a->data[2]==2 && target==-1)p->health=0;
            else if((a->data[2]==1 || a->data[2]==2) && (unsigned)target<c->map->actor_count){
                unsigned type=c->map->actors[target].type;
                ActorState *victim=c->states+target;
                if((ny_pawn(type) || type==ACTOR_SKAARJ) && victim->health>0)
                    damage_actor(c,target,a->data[2]==2?victim->health:a->data[1],victim->position);
            }
            else if((a->data[2]==3 || a->data[2]==4) && !a->data[5])campaign_sound(c,i,(unsigned)a->data[3],0);
            else if(a->data[2]==5)c->ambient_override[i]=(uint16_t)a->data[3];
            else if(a->data[2]==6)c->unhandled_events++;
        } else if(a->type==ACTOR_EARTHQUAKE && !event.untrigger) {
            int64_t d=0;for(int j=0;j<3;j++){int64_t delta=p->position[j]/65536-a->position[j];d+=delta*delta;}
            if(d<(int64_t)a->data[2]*a->data[2]){s->timer=c->ticks+(unsigned)a->data[1];s->health=(int)c->ticks+30;s->phase=1;c->shake_ticks=a->data[1];c->shake_magnitude=a->data[0];if(a->data[3] && p->grounded){p->grounded=0;p->velocity[1]=(int32_t)((int64_t)p->scale*120/60);}}
        } else if((a->type==ACTOR_EXPLOSION || a->type==ACTOR_GLASS) && !event.untrigger && !s->used) {
            s->used=1;s->phase=1;if(a->type==ACTOR_GLASS)queue(c,a->event,0,0,event.other);unsigned delay=(unsigned)a->data[2];s->timer=c->ticks+delay+(delay ? random_value(c)%(delay*2) : 0);
        } else if(a->type==ACTOR_MUSIC && !event.untrigger && !s->used) {
            c->music_section=a->data[2] ? 255 : a->data[0];c->music_transition=a->data[1];c->music_request=1;
            s->used=(unsigned)a->data[3];
        } else if(a->type==ACTOR_SMOKE) {
            if(event.untrigger){s->phase=0;if(!a->data[3])s->used=1;}
            else if(!s->used){s->phase=1;s->health=0;s->timer=c->ticks+(unsigned)a->data[0];}
        } else if(a->type==ACTOR_FACTORY && !event.untrigger) {
            factory_start(c,i);
        } else if(a->type==ACTOR_SPAWNPOINT) {
            /* Navigation points receive no trigger behavior. */
        } else if(a->type==ACTOR_TRIGGER_LIGHT && !event.untrigger) {
            unsigned on=a->data[2]==1 ? 1 : a->data[2]==2 ? 0 : !s->enabled;
            if(on!=s->enabled){
                /* Reverse a partial fade from its current intensity. */
                unsigned remaining=s->timer>c->ticks ? s->timer-c->ticks : 0;
                s->timer=c->ticks+(unsigned)a->data[1]-remaining;
                s->enabled=on;
            }
        } else if(a->type==ACTOR_TRIGGER && !event.untrigger) {
            if(a->data[3])s->enabled=a->data[3]==1 ? !s->enabled : a->data[3]==2;
        } else if(a->type==ACTOR_TELEPORTER && !event.untrigger)s->enabled=!s->enabled;
        else if(!event.untrigger && (!a->type || a->type>=ACTOR_SKAARJ))c->unhandled_events++;

    }
}
static int player_overlap(const ActorDef *a,const Player *p,int r,int h) {
    int32_t x=p->position[0]/65536-a->position[0],z=p->position[2]/65536-a->position[2];
    int32_t y=p->position[1]/65536-a->position[1];
    int32_t radius=r+(int)((int64_t)p->scale*17/65536);
    int32_t height=h+(int)((int64_t)p->scale*39/65536);
    return abs(y)<height && (int64_t)x*x+(int64_t)z*z<(int64_t)radius*radius;
}
static int pickup(Campaign *c,const ActorDef *a,Player *p,Combat *b) {
    switch (a->type) {
    case ACTOR_HEALTH:case ACTOR_BANDAGES:case ACTOR_SUPERHEALTH:case ACTOR_FRUIT:
        if (p->health>=a->data[1]) return 0;
        p->health+=a->data[0];if(p->health>a->data[1])p->health=a->data[1];c->pickup_sound=1;return 1;
    case ACTOR_CLIP:
        if(!automag_ammo(b,a->data[0]))return 0;
        c->pickup_sound=2;return 1;
    case ACTOR_AUTOMAG:case ACTOR_DISPERSION: {
        unsigned index=a->type==ACTOR_AUTOMAG ? 1 : 0,maximum=index ? AUTOMAG_MAX : dispersion_max_ammo(b);
        if ((b->owned&(1u<<index)) && b->ammo[index]>=maximum) return 0;
        if(index){
            automag_ammo(b,a->data[0]);
            if(b->owned&2){c->pickup_sound=2;return 1;}
        }else{
            b->ammo[0]+=(unsigned)a->data[0];
            if(b->ammo[0]>maximum)b->ammo[0]=maximum;
        }
        b->owned|=1u<<index;
        b->weapon=(int)index;b->cooldown=0;if(!index)dispersion_select(b);else { b->idle_random^=c->ticks;automag_select(b); }c->pickup_sound=2;return 1;
    }
    case ACTOR_ARMOR:case ACTOR_KEVLAR:{
        armor_import(c,p);
        unsigned *charge=a->type==ACTOR_ARMOR?&c->survival.vest:&c->survival.kevlar;
        if(a->data[0]<=(int)*charge)return 0;
        *charge=a->data[0];
        if(a->type==ACTOR_KEVLAR)c->items.amount[ITEM_TOXIN]=0;
        armor_sync(c,p);
        c->pickup_sound=a->type==ACTOR_KEVLAR?6:3;return 1;
    }
    case ACTOR_TRANSLATOR:
        if(!c->has_translator)c->pickup_sound=5;
        c->has_translator=1;return 1;
    case ACTOR_WEAPON_POWERUP:
        if(!(b->owned&1))return 0;
        dispersion_upgrade(b);c->pickup_sound=2;return 1;
    default:return 0;
    }
}
#include "loot.h"
#include "nyleve_pawns.h"
#include "skaarj.h"
#include "physical.h"
#include "carcass.h"
void campaign_tick(Campaign *c,Player *p,Combat *b,SceneCamera *camera) {
    c->has_inventory=c->has_translator || p->armor || b->owned || b->stinger_ammo || b->ammo[1];
    if(!c->has_inventory)for(unsigned j=0;j<ITEM_COUNT;j++)if(c->items.amount[j]){c->has_inventory=1;break;}
    c->pickup_sound=0;c->dead=p->health<=0;
    if (camera->paused) return;
    c->ticks++;
    if(c->shake_ticks)c->shake_ticks--;
    for(unsigned i=0;i<32;i++) {
        CampaignEffect *e=&c->effects[i];
        if (!e->life) continue;
        e->life--;
        if(e->kind==FX_BUBBLE){
            e->position[1]+=1+(e->size>4);
            if(!(e->life%8))e->position[0]+=(int)(random_value(c)%3)-1;
            if(!wet_point(c,e->position))e->life=0;
        }
        if ((e->kind==ACTOR_EXPLOSION || e->kind==FX_BLAST_ALT) && (e->life==38 || e->life==32)) {
            unsigned seed=(i*97+c->ticks*13);
            int32_t at[3];memcpy(at,e->position,sizeof(at));
            at[0]+=(int)((int64_t)((int)(seed%61)-30)*p->scale/65536);
            at[1]+=(int)((int64_t)(seed%31)*p->scale/65536);
            at[2]+=(int)((int64_t)((int)((seed/7)%51)-25)*p->scale/65536);
            if (e->life==38 && (seed%5<3 || e->size>=256)) spawn_fx(c,FX_BLAST_CHILD,24,e->size/2,at);
            if (e->life==32 && (seed%10<5 || e->size>=256)) spawn_fx(c,FX_BLACK_SMOKE,90,e->size,at);
        }
    }
    water_tick(c,p,camera);
    if(p->landing_speed){
        if(!p->swimming){
            rabbit_landing(c,p);
            campaign_landing(c,p,p->landing_speed);
        }
        p->landing_speed=0;
    }
    c->dead=p->health<=0;
    battery_tick(c);
    for (unsigned slot=0;slot<c->tick_actor_count;slot++) {
        unsigned i=c->tick_actors[slot];
        const ActorDef *a=&c->map->actors[i];ActorState *s=&c->states[i];
        if(a->type==ACTOR_SCHOOL || a->type==ACTOR_SWARM){ny_school(c,i,p);continue;}
        if(ny_pawn(a->type)){
            if(a->data[15]==NY_FACTORY && s->phase==NY_DORMANT && a->data[1]>0 &&
               player_overlap(a,p,a->data[1],a->data[2]))ny_signal(c,i);
            ny_think(c,i,p,camera);continue;
        }
        if(a->type==ACTOR_BIRD || a->type==ACTOR_RABBIT || a->type==ACTOR_FLYING_BODY){
            ny_living(c,i,p);continue;
        }
        if(a->type==ACTOR_SKAARJ && !s->used && s->enabled && s->health>0) {
            if(s->phase>=SK_READY || (!s->phase && !a->data[4]) ||
               (s->phase==1 && s->last_sound<0)){
                sk_combat(c,i,p);
                continue;
            }
            if(s->touched>c->ticks)continue; /* flinch, retain alarm destination */
            int duct=s->phase==SKAARJ_DUCT_WAIT;
            int exited=c->duct_exit && c->duct_exit->used;
            if(duct && !exited && !(c->duct_blast && c->duct_blast->used))continue;
            if((!s->phase || duct) && a->data[4]) {
                /* The duct pawn is already visible. Trigger6 arms its alarm
                 * even if the player immediately turns away. The corridor
                 * runner still requires a clear view past the rising door. */
                int acquire=duct;
                if(!duct){
                    int32_t target[3];int64_t distance=0;
                    for(int j=0;j<3;j++){target[j]=p->position[j]/65536;int64_t d=target[j]-s->position[j];distance+=d*d;}
                    if(a->export_index==VORTEX_HALL && c->medical_door &&
                       target[2]>=c->medical_door->position[2])continue;
                    SceneHit hit;unsigned blocking_actor;
                    acquire=distance<(int64_t)a->data[3]*a->data[3] &&
                        !scene_trace(&c->map->scene,s->position,target,&hit) &&
                        !movers_trace(&c->movers,s->position,target,&hit,&blocking_actor);
                }
                if(acquire) {
                    s->phase=duct?SKAARJ_DUCT_GLIMPSE:1;s->last_sound=-1;s->timer=c->ticks;
                    position_cue(c,CUE_ALERT,0,s->position);
                    for(unsigned goal=0;goal<c->map->actor_count;goal++)if(c->map->actors[goal].type==ACTOR_ALARM && c->map->actors[goal].tag==(unsigned)a->data[4]){s->last_sound=(int)goal;break;}
                }
            }
            if(s->phase==SKAARJ_DUCT_GLIMPSE && (exited ||
               (c->duct_flash && c->ticks-c->duct_flash>=DUCT_COVER_TICKS)))s->phase=1;
            if(s->phase==1 && s->last_sound>=0) {
                unsigned goal=(unsigned)s->last_sound;const ActorDef *target=&c->map->actors[goal];
                int dx=target->position[0]-s->position[0],dz=target->position[2]-s->position[2];
                int distance=(int)sqrt((double)((int64_t)dx*dx+(int64_t)dz*dz));int radius=(int)((int64_t)p->scale*35/65536);
                if(distance<radius) {
                    queue(c,target->event,0,0,(int)i);campaign_sound(c,goal,(unsigned)target->data[3],0);
                    if(target->data[1]){s->used=1;queue(c,a->event,0,0,(int)i);}
                    else {s->last_sound=-1;for(unsigned next=0;next<c->map->actor_count;next++)if(c->map->actors[next].type==ACTOR_ALARM && c->map->actors[next].tag==(unsigned)target->data[0]){s->last_sound=(int)next;break;}}
                } else {
                    int step=a->data[5]/60;if(step>distance)step=distance;
                    int32_t extent[3]={a->radius,a->height,a->radius},candidate[3]={s->position[0]+dx*step/distance,s->position[1],s->position[2]+dz*step/distance};
                    int open=scene_box_open(&c->map->scene,candidate,extent) && movers_clear(&c->movers,candidate,extent);
                    for(unsigned blocker=0;open && blocker<c->map->actor_count;blocker++) {
                        const ActorDef *wall=&c->map->actors[blocker];
                        if(wall->type!=ACTOR_BLOCK_MONSTERS || !c->states[blocker].enabled)continue;
                        int64_t x=candidate[0]-wall->position[0],z=candidate[2]-wall->position[2],r=a->radius+wall->radius;
                        if(abs(candidate[1]-wall->position[1])<a->height+wall->height && x*x+z*z<r*r)open=0;
                    }
                    /* TriggerAlarm falls back to Attacking if the route fails.
                     * Allow short obstructions and let an overlapping pawn exit. */
                    int64_t px=p->position[0]/65536,pz=p->position[2]/65536;
                    int64_t x=candidate[0]-px,z=candidate[2]-pz,r=a->radius+17*p->scale/65536;
                    int64_t ox=s->position[0]-px,oz=s->position[2]-pz;
                    if(abs(candidate[1]-p->position[1]/65536)<a->height+39*p->scale/65536 &&
                       x*x+z*z<r*r && x*x+z*z<ox*ox+oz*oz)open=0;
                    if(open && step){
                        memcpy(s->position,candidate,sizeof(candidate));
                        s->timer=c->ticks;
                    }else if(c->ticks-s->timer>=60){
                        s->last_sound=-1;
                        sk_start(c,s,SK_READY);
                    }
                    s->yaw=(int)(atan2((double)dx,(double)-dz)*5215.189175)&32767;
                }
            }
        } else if(a->type==ACTOR_EARTHQUAKE && s->phase) {
            if(c->ticks>=s->timer){s->phase=0;continue;}
            if(a->data[3] && c->ticks>=(unsigned)s->health){
                s->health=(int)c->ticks+30;int64_t d=0;for(int j=0;j<3;j++){int64_t delta=p->position[j]/65536-a->position[j];d+=delta*delta;}
                if(d<(int64_t)a->data[2]*a->data[2] && p->grounded){p->grounded=0;p->velocity[1]=(int32_t)((int64_t)p->scale*120/60);}
            }
        } else if((a->type==ACTOR_EXPLOSION || a->type==ACTOR_GLASS) && s->phase && c->ticks>=s->timer) {
            s->phase=0;campaign_sound(c,i,(unsigned)a->data[11],0);
            if(a->type==ACTOR_GLASS)glass_debris(c,i);
            if (a->type==ACTOR_EXPLOSION) {
                unsigned seed=(i*97+c->ticks*13);
                int32_t at[3]={a->position[0],a->position[1]+(int)((int64_t)p->scale*16/65536),a->position[2]};
                /* The legacy Vortex packer looked up "Size" case-sensitively.
                 * All its ExplosionChains except the execution gib use size=2.
                 * Only sprite scale changes, never damage or blast radius. */
                int size=a->data[1];
                if(c->medical_door && c->duct_blast && a->export_index!=7421 && size==256)size=512;
                unsigned scale=(unsigned)((int64_t)size*(a->data[0]/100+102+(int)(seed%129))/256);
                /* Match only the seven chains tagged by scream1. Enlarge
                 * their sprites without changing the damage calculation. */
                if(c->duct_event && a->tag==c->duct_event){
                    if(!c->duct_flash)c->duct_flash=c->ticks;
                    scale=scale*3/2;
                }
                spawn_fx(c,seed&1?FX_BLAST_ALT:ACTOR_EXPLOSION,42,scale,at);
            }
            int damage=a->data[0]/256;int radius=(int)((int64_t)(damage+100)*p->scale/65536);int64_t d=0;
            for(int j=0;j<3;j++){int64_t v=p->position[j]/65536-a->position[j];d+=v*v;}
            int32_t target[3],origin[3];for(int j=0;j<3;j++){target[j]=p->position[j]/65536;origin[j]=a->position[j];}SceneHit cover;
            if(damage>0 && d<(int64_t)radius*radius && !scene_trace(&c->map->scene,origin,target,&cover))campaign_damage(c,p,(int)(damage*(1-sqrt((double)d)/radius)));
            if(a->type==ACTOR_EXPLOSION)for(unsigned next=0;next<c->map->actor_count;next++) {
                const ActorDef *other=&c->map->actors[next];
                ActorState *victim=&c->states[next];
                if(victim->used || (other->flags&ACTOR_HIDDEN))continue;
                if((c->role[next]==ROLE_BODY || other->type==ACTOR_BREAKABLE || other->type==ACTOR_STEEL || ny_pawn(other->type) || (other->type==ACTOR_SKAARJ && victim->phase>=SK_READY)) && victim->enabled && damage>0){
                    double x=victim->position[0]-origin[0],y=victim->position[1]-origin[1],z=victim->position[2]-origin[2];
                    int reach=radius+other->radius;
                    double squared=x*x+y*y+z*z;
                    if(squared<(double)reach*reach && !scene_trace(&c->map->scene,origin,victim->position,&cover)){
                        double distance=fmax(0,sqrt(squared)-other->radius);
                        unsigned dealt=(unsigned)(damage*(1-distance/radius));
                        if(dealt)damage_from(c,next,dealt,victim->position,origin,OTHER_DAMAGE,dealt*300);
                    }
                }
                if(other->type!=ACTOR_EXPLOSION)continue;
                int32_t destination[3];int64_t distance=0;
                for(int j=0;j<3;j++){destination[j]=other->position[j];int64_t delta=destination[j]-origin[j];distance+=delta*delta;}
                if(distance<(int64_t)radius*radius && !scene_trace(&c->map->scene,origin,destination,&cover)){ActorState *armed=&c->states[next];unsigned delay=(unsigned)other->data[2];armed->used=1;armed->phase=1;armed->timer=c->ticks+delay+(delay ? random_value(c)%(delay*2) : 0);}
            }
        } else if(a->type==ACTOR_SMOKE && s->phase && !s->used && c->ticks>=s->timer) {
            for(unsigned k=0;k<32;k++)if(!c->effects[k].life){c->effects[k]=(CampaignEffect){.life=90,.size=(unsigned)(a->data[1]+(a->data[2] ? random_value(c)%(unsigned)a->data[2] : 0)),.kind=(c->ticks+i)&1?ACTOR_SMOKE:FX_SMOKE_ALT};for(int j=0;j<3;j++)c->effects[k].position[j]=a->position[j];break;}
            if(a->data[3] && ++s->health>a->data[3]){s->used=1;s->phase=0;}
            s->timer=c->ticks+(unsigned)a->data[0]+(a->data[0] ? random_value(c)%(unsigned)a->data[0] : 1);
        } else if(a->type==ACTOR_FACTORY){
            if(!s->phase && a->radius && player_overlap(a,p,a->radius,a->height))factory_start(c,i);
            if(s->phase==1 && c->ticks>=s->timer){
                factory_spawn(c,i,camera);
                if(s->phase==1)s->timer=c->ticks+factory_interval(c,a);
            }
        } else if(a->type==ACTOR_DYNAMIC_SOUND && c->ticks>=s->timer) {
            unsigned n=0;while(n<6 && a->data[n])n++;
            if(n && random_value(c)%65536<=(unsigned)a->data[8]) {
                int next=(int)(random_value(c)%n);
                if(n>1 && a->data[9] && next==s->last_sound)next=(next+1+(int)(random_value(c)%(n-1)))%(int)n;
                s->last_sound=next;campaign_sound(c,i,(unsigned)a->data[next],0);
            }
            unsigned range=a->data[7]>a->data[6] ? (unsigned)(a->data[7]-a->data[6]) : 0;
            s->timer=c->ticks+(unsigned)a->data[6]+(range?random_value(c)%range:1);
        }
    }
    movers_tick(&c->movers,p);
    projectile_tick(c,p);
    push_props(c,p);
    for(unsigned j=0;j<32;j++){
        CampaignDebris *d=c->debris+j;
        if(d->kind==ACTOR_MOTION && d->life && --d->life)motion_step(c,d);
    }
    debris_tick(c,p,camera);
    if(b->owned&1){if(!c->recharge)c->recharge=66;if(--c->recharge==0){if(b->ammo[0]<dispersion_max_ammo(b))b->ammo[0]++;c->recharge=b->ammo[0]<10?66:(b->ammo[0]*66+9)/10;}}
    player_camera(p,camera);
    for (unsigned i=0;i<c->map->mover_count;i++) {
        MoverState *s=&c->movers.states[i];
        const ActorDef *a=&c->map->actors[c->map->movers[i].actor];
        if(s->events&16){
            queue(c,a->data[11],0,0,(int)c->map->movers[i].actor);
            queue(c,a->data[12],0,0,(int)c->map->movers[i].actor);
        }
        if (s->events&1){queue(c,a->event,0,0,(int)c->map->movers[i].actor);campaign_sound(c,c->map->movers[i].actor,(unsigned)a->data[7],0);}
        if (s->events&2){queue(c,a->event,0,1,(int)c->map->movers[i].actor);campaign_sound(c,c->map->movers[i].actor,(unsigned)a->data[8],0);}
        if(s->events&4){campaign_sound(c,c->map->movers[i].actor,(unsigned)a->data[6],0);c->states[c->map->movers[i].actor].phase=1;}
        if(s->events&8)campaign_sound(c,c->map->movers[i].actor,(unsigned)a->data[9],0);
        if(s->events&2)c->states[c->map->movers[i].actor].phase=1;
        s->events=0;
    }
    for (unsigned work=0;work<128;work++) {
        int found=-1;
        for (unsigned i=0;i<c->pending_count;i++) if (c->pending[i].due<=c->ticks && (found<0 || c->pending[i].due<c->pending[found].due)) found=(int)i;
        if (found<0) break;
        PendingEvent event=c->pending[found];memmove(c->pending+found,c->pending+found+1,(--c->pending_count-(unsigned)found)*sizeof(*c->pending));dispatch(c,event,p);
        dispatcher_continue(c,event);
    }
    c->dead=p->health<=0;if(c->dead)return;
    for (unsigned slot=0;slot<c->touch_actor_count;slot++) {
        unsigned i=c->touch_actors[slot];
        const ActorDef *a=&c->map->actors[i];ActorState *s=&c->states[i];
        if(a->type==ACTOR_LOOT_BODY || a->type==ACTOR_RESERVE_AMMO || a->type==ACTOR_BREAKABLE){
            if(!s->used && s->enabled && (s->phase==LOOT_RELEASED || a->type==ACTOR_RESERVE_AMMO))
                collect_loot(c,a,s,p,b);
            continue;
        }
        if(a->type==ACTOR_TRIGGER){trigger_contacts(c,i,player_overlap(a,p,a->radius,a->height));continue;}
        int inside=player_overlap(a,p,a->radius,a->height),entered=inside && !s->touched;
        s->touched=(unsigned)inside;
        if (!s->enabled || s->used) continue;
        if (c->role[i]>=ROLE_FLARE && inside) {
            unsigned item=c->role[i]-ROLE_FLARE+ITEM_FLARE;
            unsigned capacity=item_capacity(item);
            unsigned amount=capacity?(a->data[1]>0?(unsigned)a->data[1]:capacity):1;
            if(capacity && c->items.amount[item]>=amount)continue;
            if(!capacity)amount+=c->items.amount[item];
            if(item==ITEM_TOXIN){armor_import(c,p);c->survival.kevlar=0;}
            c->items.amount[item]=amount>UINT16_MAX?UINT16_MAX:amount;
            if(item==ITEM_TOXIN)armor_sync(c,p);
            if(item==ITEM_SCUBA && c->survival.submerged)c->items.active|=1u<<ITEM_SCUBA;
            s->used=1;c->pickup_sound=5;campaign_event(c,a->event,0);
        } else if (a->type>=ACTOR_HEALTH && a->type<=ACTOR_WEAPON_POWERUP && inside) {
            if(a->type==ACTOR_FRUIT){
                int heal=fruit_amount(a,s,c->ticks);
                if(heal<2 || p->health>=100)continue;
                p->health+=heal;if(p->health>100)p->health=100;
                s->used=1;c->pickup_sound=1;campaign_event(c,a->event,0);
                if(c->skill>1)campaign_noise(c,s->position,100*c->skill);
            }else if (pickup(c,a,p,b)) {
                s->used=1;campaign_event(c,a->event,0);
            }
        } else if(a->type==ACTOR_CHAIR && entered)chair_slump(c,i);
        else if (a->type==ACTOR_TRANSLATOR_EVENT && entered && !a->data[4]) receive_message(c,a);
        else if (a->type==ACTOR_TELEPORTER && entered && *campaign_string(c,a->data[0])) {
            const char *url=campaign_string(c,a->data[0]);
            strncpy(c->travel_url,url,sizeof(c->travel_url)-1);s->used=1;
        }
    }
}

static int cylinder_fraction(const ActorDef *a,const ActorState *s,const int32_t from[3],const int32_t to[3],unsigned *fraction) {
    double x=from[0]-s->position[0],z=from[2]-s->position[2],dx=to[0]-from[0],dz=to[2]-from[2],dy=to[1]-from[1];
    double radius=a->radius,low=0,high=1,aa=dx*dx+dz*dz,bb=2*(x*dx+z*dz),cc=x*x+z*z-radius*radius;
    if(aa<.01){if(cc>0)return 0;}
    else {double discriminant=bb*bb-4*aa*cc;if(discriminant<0)return 0;double root=sqrt(discriminant),entry=(-bb-root)/(2*aa),exit=(-bb+root)/(2*aa);if(entry>low)low=entry;if(exit<high)high=exit;}
    double y=from[1]-s->position[1];
    if(fabs(dy)<.01){if(fabs(y)>a->height)return 0;}
    else {double entry=(-a->height-y)/dy,exit=(a->height-y)/dy;if(entry>exit){double swap=entry;entry=exit;exit=swap;}if(entry>low)low=entry;if(exit<high)high=exit;}
    if(low>high || low<0 || low>1)return 0;
    *fraction=(unsigned)(low*65536);return 1;
}
static int campaign_trace(Campaign *c,const int32_t from[3],const int32_t to[3],SceneHit *hit,int *actor) {
    unsigned best=65537,mover_actor;SceneHit candidate;
    *actor=-1;
    if(scene_trace(&c->map->scene,from,to,&candidate)){*hit=candidate;best=hit->fraction;}
    if(movers_trace(&c->movers,from,to,&candidate,&mover_actor) && candidate.fraction<best){*hit=candidate;best=hit->fraction;*actor=(int)mover_actor;}
    for(unsigned i=0;i<c->map->actor_count;i++) {
        const ActorDef *a=&c->map->actors[i];const ActorState *s=&c->states[i];
        if(!s->enabled || s->used || ((a->type==ACTOR_BREAKABLE || a->type==ACTOR_LOOT_BODY) && s->phase==LOOT_RELEASED) || !(a->type==ACTOR_STEEL || a->type==ACTOR_BREAKABLE || c->role[i]==ROLE_BODY || a->type==ACTOR_BIRD || a->type==ACTOR_RABBIT || ny_pawn(a->type) || a->type==ACTOR_SKAARJ || a->type==ACTOR_CHAIR || (a->type==ACTOR_GLASS && !a->data[4]) || (a->type==ACTOR_TRIGGER && a->data[0]==4) || (a->type==ACTOR_EXPLOSION && !a->data[4])))continue;
        ActorDef low;
        if((ny_pawn(a->type) || a->type==ACTOR_SKAARJ) && s->health<=0 && c->ticks-s->timer>=35){
            low=*a;low.height=9;a=&low;
        }
        int reject=0;
        for(int j=0;j<3;j++){int radius=j==1 ? a->height : a->radius;if((from[j]<s->position[j]-radius && to[j]<s->position[j]-radius)||(from[j]>s->position[j]+radius && to[j]>s->position[j]+radius))reject=1;}
        if(reject)continue;
        unsigned fraction;
        if(cylinder_fraction(a,s,from,to,&fraction) && fraction<best){best=fraction;*actor=(int)i;hit->fraction=fraction;for(int j=0;j<3;j++){hit->position[j]=from[j]+(int32_t)((int64_t)(to[j]-from[j])*fraction/65536);hit->normal[j]=0;}}
    }
    for(unsigned i=0;i<32;i++) {
        const CampaignDebris *d=&c->debris[i];
        if (!d->life || d->kind!=5) continue;
        ActorDef flare={.radius=(unsigned)((int64_t)c->map->unit_scale_q16*13/65536),
                        .height=(unsigned)((int64_t)c->map->unit_scale_q16*8/65536)};
        ActorState state={0};unsigned fraction;
        for(int j=0;j<3;j++)state.position[j]=d->position[j]/65536;
        if(cylinder_fraction(&flare,&state,from,to,&fraction) && fraction<best){
            best=fraction;*actor=(int)(c->map->actor_count+i);hit->fraction=fraction;
            for(int j=0;j<3;j++){hit->position[j]=from[j]+(int32_t)((int64_t)(to[j]-from[j])*fraction/65536);hit->normal[j]=0;}
        }
    }
    for(unsigned j=0;j<c->flock_count;j++){
        const ActorState *s=c->states+c->map->actor_count+j;
        if(!s->enabled || s->used || c->map->actors[s->last_sound].type!=ACTOR_SCHOOL)continue;
        ActorDef small={.radius=7,.height=5};unsigned fraction;
        if(cylinder_fraction(&small,s,from,to,&fraction) && fraction<best){
            best=fraction;*actor=(int)(c->map->actor_count+32+j);hit->fraction=fraction;
            for(int k=0;k<3;k++){hit->position[k]=from[k]+(int32_t)((int64_t)(to[k]-from[k])*fraction/65536);hit->normal[k]=0;}
        }
    }
    return best<=65536;
}
static void damage_from(Campaign *c,unsigned actor,unsigned damage,const int32_t at[3],const int32_t origin[3],enum DamageSource source,int momentum) {
    int bullet=source==PLAYER_BULLET;
    if(!damage)return;
    if(actor>=c->map->actor_count) {
        unsigned slot=actor-c->map->actor_count;
        if(slot>=32 && slot-32<c->flock_count){
            ActorState *member=c->states+c->map->actor_count+slot-32;
            if(member->enabled && !member->used && (member->health-=(int)damage)<0)
                wild_kill_fish(c,member);
        }
        if(slot<32 && c->debris[slot].kind==5 && c->debris[slot].life)c->debris[slot].life=1;
        return;
    }
    const ActorDef *a=&c->map->actors[actor];ActorState *s=&c->states[actor];
    if(a->type==ACTOR_BIRD || a->type==ACTOR_RABBIT){
        if(!damage || s->used)return;
        if(a->type==ACTOR_BIRD){
            if(s->phase==NY_DEAD){s->used=1;return;}
            s->health-=(int)damage;s->timer=c->ticks;
            s->phase=s->health>0?NY_RECOVER:NY_DEAD;
            if(s->health<=0 && a->event)campaign_event(c,a->event,0);
        }else if(damage>4){
            s->used=1;
            int range=500*c->map->unit_scale_q16/65536;
            int height=120*c->map->unit_scale_q16/65536;
            for(unsigned n=0;n<c->tick_actor_count;n++){
                unsigned j=c->tick_actors[n];
                ActorState *b=c->states+j;
                int32_t v[3];
                if(c->map->actors[j].type==ACTOR_RABBIT && !b->used && b->enabled &&
                   s->position[1]-b->position[1]<height && ny_delta(s->position,b->position,v)<range*range){
                    b->touched=1;
                    if(b->phase!=NY_FLEE)wild_flee(c,b,origin?origin:s->position);
                }
            }
            /* actor_092 is the original GibP6 already in the bank. */
            position_cue(c,CUE_ACTOR,93,s->position);
            CampaignDebris *chunk=new_debris(c,actor);
            if(chunk){
                *chunk=(CampaignDebris){.kind=3,.mesh=12,.texture=4,.size=166,.life=720,.owner=actor};
                int32_t v[3]={0};
                int dist=origin?(int)sqrt((double)ny_delta(origin,s->position,v)):0;
                int speed=momentum/20;
                if(speed>750)speed=750;
                for(int k=0;k<3;k++){
                    chunk->position[k]=s->position[k]*65536;
                    int vel=(k==1?120:0)+(dist?v[k]*speed/dist:0);
                    chunk->velocity[k]=(int32_t)((int64_t)vel*c->map->unit_scale_q16/60);
                }
                c->spawned_gibs++;
            }
        }else{
            position_cue(c,CUE_NY,RABBIT_CALL,s->position);
            return;
        }
        CampaignDebris *blood=new_debris(c,actor);
        if(blood){
            *blood=(CampaignDebris){.kind=4,.mesh=13,.texture=5,.life=12,.size=48,.owner=actor};
            for(int j=0;j<3;j++)blood->position[j]=at[j]*65536;
        }
        return;
    }
    if((a->type==ACTOR_BREAKABLE || a->type==ACTOR_LOOT_BODY) && (s->used || s->phase==LOOT_RELEASED))return;
    if(a->type==ACTOR_STEEL || a->type==ACTOR_BREAKABLE){
        int barrel=a->type==ACTOR_STEEL?a->radius<16:a->data[12]==10;
        if(momentum && pushable(a) && (a->type==ACTOR_STEEL || s->health-(int)damage>=-a->data[12]))
            kick_actor(c,actor,origin,(int)fmin(480,momentum*(barrel?0.010:0.016)),barrel?10:16);
        if(a->type==ACTOR_STEEL)return;
        // Negative accumulated damage keeps pre-R97 saved props intact.
        s->health-=(int)damage;
        if(s->health < -a->data[12])release_loot(c,actor,1,momentum);
        return;
    }
    if(a->type==ACTOR_MOVER){if(a->data[4] && damage>=(unsigned)a->data[5])movers_trigger(&c->movers,actor,0);}
    else if(a->type==ACTOR_CHAIR && !s->phase)chair_slump(c,actor);
    else if(c->role[actor]==ROLE_BODY || a->type==ACTOR_CHAIR || ny_pawn(a->type) || a->type==ACTOR_SKAARJ) {
        /* CreatureCarcass.Dying ignores hits for the first 0.2 s. */
        if((ny_pawn(a->type) || a->type==ACTOR_SKAARJ) && s->health<=0 &&
           s->phase==NY_DEAD && c->ticks-s->timer<12)return;
        CampaignDebris *blood=new_debris(c,actor);
        if (blood) {
            *blood=(CampaignDebris){.kind=4,.mesh=13,.texture=5,.life=12,.size=64,.owner=actor};
            for(int j=0;j<3;j++) blood->position[j]=at[j]*65536;
        }
        if ((a->type==ACTOR_SKAARJ || ny_pawn(a->type)) && s->health>0) {
            s->health-=(int)(source==OTHER_DAMAGE?damage:damage*(11-pawn_skill(c,a))/10);
            if(ny_pawn(a->type)){
                if(a->type==ACTOR_BRUTE && (s->health>0?random_value(c)%2:damage>=40))
                    position_cue(c,CUE_NY,s->health>0?BR_PAIN2:BR_DIE2,at);
                else if(a->type==ACTOR_TENTACLE && s->health>0 && random_value(c)%2)
                    position_cue(c,CUE_NY,TN_PAIN,at);
                else ny_voice(c,a->type,s->health>0?1:2,at);
                if(a->type==ACTOR_NALI)ny_frighten(c,actor,-2);
                if(s->health>0 && a->type!=ACTOR_NALI){
                    ny_alert(c,actor);
                    if(a->type==ACTOR_TENTACLE && s->phase!=NY_UNCURL){
                        s->phase=NY_TENT_HIT;s->timer=c->ticks;s->touched=c->ticks+12;
                    }
                    if(a->type==ACTOR_MANTA && s->phase==NY_MOVE && a->data[0]>0){
                        EnemyMemory *m=ny_memory(c,actor);
                        int32_t v[3];
                        int reach=150*c->map->unit_scale_q16/65536;
                        if(m && m->expires && (2*damage>(unsigned)s->health ||
                           ny_delta(s->position,m->goal,v)>reach*reach) &&
                           random_value(c)%(unsigned)a->data[0]<3*damage)ny_sidestep(c,s);
                    }
                }
            }
            else {
                position_cue(c,s->health>0?CUE_PAIN:CUE_DEATH,0,at);
                if(s->health>0){
                    if(s->phase==1 || s->phase==SKAARJ_DUCT_WAIT || s->phase==SKAARJ_DUCT_GLIMPSE ||
                       (!s->phase && a->data[4]))s->touched=c->ticks+12;
                    else {
                        if(origin)ny_remember(c,actor,origin);
                        sk_start(c,s,at[1]>s->position[1]+a->height/2?SK_HEAD:SK_HIT);
                    }
                }
            }
            if(s->health<=0)corpse_hit(c,actor,damage,at,origin,bullet,1,momentum);
        }else corpse_hit(c,actor,damage,at,origin,bullet,0,momentum);
    }
    else if(a->type==ACTOR_TRIGGER){if(damage>=(unsigned)a->data[4] && c->ticks>=s->timer){campaign_event(c,a->event,0);s->timer=c->ticks+(unsigned)a->data[2];if(a->flags&1)s->used=1;}}
    else if(a->type==ACTOR_GLASS || a->type==ACTOR_EXPLOSION){s->used=1;s->phase=1;s->timer=c->ticks+(unsigned)a->data[2];if(a->type==ACTOR_GLASS)campaign_event(c,a->event,0);}
}
/* Actor.HurtRadius measures from the collision cylinder and requires
 * line of sight. Check moving doors as well as solid world geometry. */
static void weapon_blast(Campaign *c,Player *p,const int32_t at[3],int range,int power,int momentum){
    int scale=c->map->unit_scale_q16,radius=range*scale/65536;
    if(radius<=0)return;
    int32_t target[3],v[3];int dist;
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int self=ny_splash(c,at,target,17*scale/65536,radius,power,v,&dist);
    if(momentum)self/=c->skill==0?4:c->skill==1?2:1;
    if(self)campaign_damage(c,p,self);
    for(unsigned i=0;i<c->map->actor_count;i++){
        const ActorDef *a=c->map->actors+i;
        const ActorState *s=c->states+i;
        if(!s->enabled || s->used || s->phase==LOOT_RELEASED || (a->flags&ACTOR_HIDDEN))continue;
        if(!(pushable(a) || a->type==ACTOR_BREAKABLE || c->role[i]==ROLE_BODY ||
             ny_pawn(a->type) || a->type==ACTOR_SKAARJ || a->type==ACTOR_RABBIT ||
             a->type==ACTOR_BIRD || (a->type==ACTOR_GLASS && !a->data[4]) ||
             (a->type==ACTOR_EXPLOSION && !a->data[4])))continue;
        int damage=ny_splash(c,at,s->position,a->radius,radius,power,v,&dist);
        if(!damage)continue;
        int32_t point[3];
        for(int k=0;k<3;k++)
            point[k]=s->position[k]-(dist?v[k]*(a->height+a->radius)/(2*dist):0);
        damage_from(c,i,damage,point,at,PLAYER_ENERGY,momentum*damage/power);
    }
    for(unsigned j=0;j<32;j++){
        CampaignDebris *d=c->debris+j;
        if(!d->life || (d->kind!=5 && d->kind!=CONTAINER_FRAGMENT))continue;
        for(int k=0;k<3;k++)target[k]=d->position[k]/65536;
        if(ny_splash(c,at,target,0,radius,power,v,&dist)){
            if(d->kind==5)d->life=1;
            else if(d->bounces>=4)d->life=0;
        }
    }
}
static void flare_blast(Campaign *c,Player *p,const int32_t at[3]){
    weapon_blast(c,p,at,50,50,0);
}
static void projectile_tick(Campaign *c,Player *p) {
    for(unsigned i=0;i<12;i++) {
        CampaignProjectile *bolt=&c->projectiles[i];if(!bolt->life)continue;
        bolt->life--;int32_t from[3],to[3];
        for(int j=0;j<3;j++){from[j]=bolt->position[j]/65536;to[j]=(bolt->position[j]+bolt->velocity[j])/65536;}
        SceneHit hit;int actor;
        if(bolt->charged&(NY_STING|NY_ROCKET)){ny_enemy_shot(c,p,bolt,from,to);continue;}
        if(campaign_trace(c,from,to,&hit,&actor)) {
            ImpactLight *light=&c->impacts[c->impact_cursor++&3];
            light->born=c->ticks;light->active=1;light->stage=(bolt->charged>>1)&7;
            for(int j=0;j<3;j++)light->position[j]=hit.position[j]+hit.normal[j]*8/16384;
            bolt->life=0;c->impact_sound++;position_cue(c,CUE_IMPACT,0,hit.position);
            /* ShootLoad always uses the base DispersionAmmo projectile. */
            int momentum=(bolt->charged&1)?6000*bolt->damage/15:6000;
            if(actor>=0)damage_from(c,(unsigned)actor,bolt->damage,hit.position,from,PLAYER_ENERGY,momentum);
            for(unsigned k=0;k<32;k++)if(!c->effects[k].life){unsigned scale=(unsigned)((bolt->damage/12.0+.8)*256);if(scale>640)scale=640;c->effects[k]=(CampaignEffect){.life=24,.size=scale,.kind=ACTOR_DISPERSION|(((bolt->charged>>1)&7)<<8)};for(int j=0;j<3;j++)c->effects[k].position[j]=hit.position[j]+hit.normal[j]*2/16384;break;}
            if(bolt->charged&1) {
                campaign_noise(c,from,1000);
                int32_t at[3];
                for(int j=0;j<3;j++)at[j]=hit.position[j]+hit.normal[j]*2/16384;
                weapon_blast(c,p,at,150,bolt->damage,momentum);
            }
        } else {
            for(int j=0;j<3;j++)bolt->position[j]+=bolt->velocity[j];
            unsigned age=360-bolt->life;unsigned interval=(bolt->charged&1) ? 3 : 2;
            unsigned available=0;for(unsigned k=0;k<32;k++)available+=!c->effects[k].life;
            if(age>6 && age%interval==0 && available>8)for(unsigned k=0;k<32;k++)if(!c->effects[k].life) {
                unsigned stage=(bolt->charged>>1)&7;float scale=(bolt->charged&1) ? bolt->damage/15.0f*3-1.2f : 1;
                if(scale<.5f)scale=.5f;
                if(scale>4)scale=4;
                static const float modifiers[]={1,1.5f,2,2.5f,3};if(stage>4)stage=0;
                c->effects[k]=(CampaignEffect){.life=15,.size=(unsigned)(25.6f*scale*modifiers[stage]),.kind=0x10000|(stage<<8)|((random_value(c)&32767)<<17)};
                for(int j=0;j<3;j++)c->effects[k].position[j]=to[j];
                break;
            }
        }
    }
}
/* CalcDrawOffset + FireOffset, right handed. Keep the charge light
 * and projectile on the same origin. Offsets in tenths of Unreal units. */
static void muzzle_offset(const Campaign *c,const SceneCamera *camera,int32_t origin[3],
                          const int32_t f[3],const int32_t r[3],const int32_t u[3]){
    for(int j=0;j<3;j++){
        int64_t offset=(int64_t)f[j]*158+r[j]*100-u[j]*170;
        origin[j]=camera->position[j]+(int)(offset*c->map->unit_scale_q16/(4096LL*10*65536));
    }
}
void campaign_muzzle(const Campaign *c,const SceneCamera *camera,int32_t origin[3]){
    int32_t f[3],r[3],u[3];scene_axes(camera,f,r,u);
    muzzle_offset(c,camera,origin,f,r,u);
}
int campaign_weapon_tick(Campaign *c,Combat *b,const Scene *scene,const SceneCamera *camera,int fire,int alternate,int change) {
    if(camera->paused || !b->owned || c->dead)return 0;
    c->aim_yaw=camera->yaw;c->aim_pitch=camera->pitch;
    if(b->weapon==1){
        c->charge_ticks=0;
        int event=automag_tick(b,fire,alternate,change);
        if(event==1){
            /* Weapon.TraceFire uses two independent offsets at 10,000 UU.
             * Keep the unshortened ray for the shared mover/actor trace. */
            int32_t f[3],r[3],u[3];
            scene_axes(camera,f,r,u);
            int spread=b->shot_alt<=34?(int)b->shot_alt:0;
            int x=0,y=0;
            if(spread){
                x=((int)(random_value(c)&65535)-32768)*spread*100/65536;
                y=((int)(random_value(c)&65535)-32768)*spread*100/65536;
                if(spread<30)b->shot_alt+=5;
            }
            for(int j=0;j<3;j++){
                b->origin[j]=camera->position[j];
                int delta=10000*f[j]+x*r[j]+y*u[j];
                b->end[j]=b->origin[j]+(int)((int64_t)delta*c->map->unit_scale_q16/(4096LL*65536));
            }
            b->impact_life=0;b->beam_life=2;
        }
        return event;
    }
    if(b->weapon!=0)return 0;
    int event=dispersion_tick(b,fire,alternate,change);
    if(event==2)automag_select(b);
    c->charge_ticks=b->charge_ticks;c->charge_drain=b->charge_drain;
    if(event==1 || event==3 || (b->charge_ticks && !b->charge_drain))c->recharge=66;
    if(event==1){
        c->next_damage=b->shot_damage;c->next_charged=b->shot_alt|(b->shot_tier<<1)|(b->shot_scale<<8);
        int32_t f[3],r[3],u[3];scene_axes(camera,f,r,u);
        muzzle_offset(c,camera,b->origin,f,r,u);
        for(int j=0;j<3;j++)b->end[j]=b->origin[j]+f[j]*scene->far_clip/4096;
    }
    return event;
}
