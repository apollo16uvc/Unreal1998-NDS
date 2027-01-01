#ifndef CAMPAIGN_H
#define CAMPAIGN_H
#include "map_file.h"
#include "player.h"
#include "combat.h"
#include "item_amounts.h"
#include "movers.h"
enum { CUE_IMPACT, CUE_PAIN, CUE_DEATH, CUE_GIB, CUE_WATER_IN, CUE_WATER_OUT, CUE_FLARE, CUE_FLARE_END, CUE_ALERT, CUE_ACTOR, CUE_NY, CUE_SURFACE };
/* Extra NyLeve one-shots follow the legacy four-voice groups and impacts. */
enum { BR_IGNITE=18, BR_BLAST, BR_WALK1, BR_WALK2, BR_PAIN2, BR_DIE2, BR_NEAR,
       TN_CURL, TN_WHIP, TN_HIT, TN_PAIN, RABBIT_CALL };
enum { HIT_STONE1, HIT_STONE2, HIT_RICOCHET, HIT_WOOD1, HIT_WOOD2, HIT_TINK1, HIT_TINK2, PUSH_START, PUSH_END };
enum { ACTOR_BREAKABLE=33, ACTOR_RESERVE_AMMO, ACTOR_LOOT_BODY, ACTOR_STEEL, ACTOR_SEAWEED };
enum { CONTAINER_FRAGMENT=7, ACTOR_MOTION=8, WALL_CHIP=9 };
#define WOOD_VARIANTS 9
static inline int pushable(const ActorDef *a){
    return a->type==ACTOR_STEEL || (a->type==ACTOR_BREAKABLE && a->data[12]>0);
}
enum { LOOT_HEALTH=1,LOOT_BANDAGES,LOOT_CLIP,LOOT_FLARE,LOOT_FLASHLIGHT,LOOT_STINGERAMMO,LOOT_SHELLBOX };
enum { LOOT_RELEASED=100 };
enum { NY_ORDER=1, NY_NODE, NY_FACTORY, NY_BIRD, NY_RABBIT, NY_THROW, NY_BODY, NY_SCHOOL, NY_SWARM };
enum { ACTOR_BIRD=55, ACTOR_RABBIT, ACTOR_THROW, ACTOR_FLYING_BODY, ACTOR_SCHOOL, ACTOR_SWARM };
enum { NY_IDLE, NY_MOVE, NY_DEAD, NY_ATTACK, NY_WINDUP,
       NY_PATROL, NY_PAUSE, NY_ALARM, NY_ALARM_WAIT, NY_MELEE, NY_RECOVER,
       NY_DORMANT, NY_SPAWNING, NY_DODGE, NY_DROP, NY_HUNT, NY_LEFT, NY_GUT, NY_GUT_SECOND, NY_PUNCH,
       NY_ADVANCE, NY_RUSH, NY_STRAFE_LEFT, NY_STRAFE_RIGHT, NY_STEP_LEFT, NY_STEP_RIGHT, NY_STING_RUN, NY_WHIP_RUN, NY_WATCH, NY_CRINGE, NY_FLEE, NY_FADE,
       NY_GUT_END, NY_PUNCH_END, NY_REBOUND, NY_WHIP_REBOUND,
       NY_WALK_FIRE, NY_WALK_LEFT, NY_WALK_END, NY_READY,
       NY_UNCURL, NY_CURL, NY_TENT_HIT, NY_SWIM,
       RB_EAT, RB_CALL, RB_LOOK, RB_LAND, RB_RUN, RB_ALERT_CALL, RB_ALERT_LOOK };
static inline int ny_tactical_phase(int phase){return phase>=NY_ADVANCE && phase<=NY_STEP_RIGHT;}
#define NY_ROCKET (1u<<30)
#define NY_STING (1u<<29)
static inline int ny_pawn(unsigned type){return type>=ACTOR_BRUTE && type<=ACTOR_NALI;}
enum { SKAARJ_DUCT_WAIT=3, SKAARJ_DUCT_GLIMPSE=4,
       SK_READY, SK_CLAW, SK_SPIN, SK_LUNGE, SK_FIRE, SK_STRAFE_L, SK_STRAFE_R,
       SK_DODGE_L, SK_DODGE_R, SK_HIT, SK_HEAD, SK_DEATH_CLIP, SK_HUNT };
#define SK_BOLT (NY_STING | (1u<<28))
typedef struct { unsigned char first,count,ticks; } SkClip;
static const SkClip sk_clips[]={
#include "../prebuilt/skaarj103.h"
};
enum { ROLE_NONE, ROLE_BODY, ROLE_FLARE };
enum { FX_BLAST_ALT=100, FX_BLAST_CHILD, FX_BLACK_SMOKE, FX_SMOKE_ALT, FX_RING, FX_BUBBLE, FX_PUFF, FX_STING_SPARK };
typedef struct { unsigned kind, sample; int32_t point[3]; } PositionCue;
typedef struct { unsigned touched,used,enabled,timer;int last_sound,phase,health,yaw;int32_t position[3]; } ActorState;
#include "attack_timing.h"
static inline int fruit_amount(const ActorDef *a,const ActorState *s,unsigned ticks){
    if(ticks<s->timer)return 0;
    int grown=1+(ticks-s->timer)/30;
    return grown<a->data[0]?grown:a->data[0];
}
enum { NY_LISTENERS=48 };
typedef struct {
    int32_t goal[3];
    unsigned expires;
    int resume, waypoint;
    unsigned reroute;
} EnemyMemory;
/* Transient steering hints. Saved goals/waypoints remain in EnemyMemory. */
typedef struct {
    unsigned retry,until;
    int16_t blocked,side;
} EnemySteering;
typedef struct { unsigned event,due;int untrigger,other; } PendingEvent;
typedef struct { unsigned sample,actor;int loop; } CampaignSound;
typedef struct { int32_t position[3];unsigned life,size,kind; } CampaignEffect;
typedef struct {int32_t position[3],velocity[3];unsigned life,damage,charged;} CampaignProjectile;
/* PC impact light outlasts the eight sprite frames. Keep its tail out
 * of the particle pool so it cannot starve later explosions. */
typedef struct {int32_t position[3];unsigned born,stage,active;} ImpactLight;
typedef struct {int32_t position[3],velocity[3];unsigned life,kind,owner,mesh,texture,size,bounces;int yaw,pitch;} CampaignDebris;
/* Serialized after enemy memory to keep older save layouts intact. */
typedef struct {
    unsigned vest,kevlar,air_ticks,submerged,scuba_ticks,light_ticks;
} Survival;
/* Short-lived flock steering is rebuilt on activation and after loading. */
typedef struct {
    int32_t goal[3];
    unsigned seed,wait;
    int16_t speed,vertical;
    uint8_t active,chase,skin,rate;
    uint16_t cycle;
} FlockRoute;
#define DEBRIS_DRAW_LIMIT 272
typedef struct {
    const MapFile *map;
    ActorState *states;
    PendingEvent pending[128];
    unsigned pending_count,ticks,event_count,unhandled_events;
    int has_translator,show_message,message,hint,pickup_sound;
    char travel_url[128];
    Movers movers;
    CampaignSound sounds[32];unsigned sound_count,dropped_sounds,random;
    CampaignEffect effects[32];
    int music_section,music_transition,music_request,shake_ticks,shake_magnitude;
    int armor_absorption,completed,dead;
    CampaignProjectile projectiles[12];
    unsigned recharge,charge_ticks,charge_drain,next_damage,next_charged;
    int aim_yaw,aim_pitch,impact_sound;
    CampaignDebris debris[32];unsigned spawned_gibs,spawned_glass;
    uint16_t ambient_override[2048];
    uint16_t *blockers, *tick_actors, *touch_actors;
    unsigned blocker_count, tick_actor_count, touch_actor_count;
    unsigned char role[2048];
    uint64_t water_zones;
    unsigned water_known, in_water, cue_count;
    PositionCue cues[24];
    int32_t previous_water_point[3];
    ItemAmounts items;
    /* Optional links within the loaded retail Vortex map. */
    const ActorDef *medical_door;
    const ActorState *duct_blast,*duct_exit;
    unsigned duct_event,duct_flash;
    ImpactLight impacts[4];
    unsigned impact_cursor;
    unsigned skill;

    unsigned flock_count;
    unsigned listener_count;
    uint16_t listeners[NY_LISTENERS];
    EnemyMemory memory[NY_LISTENERS];
    unsigned has_inventory; /* Derived each simulation tick. */
    Survival survival;
    unsigned emitter,death_ticks;
    uint64_t bubble_zones;
    EnemySteering steering[NY_LISTENERS];
    unsigned path_tick,monster_blockers;
    FlockRoute *flock;
} Campaign;
unsigned campaign_beam(Campaign *c,const SceneCamera *view,int32_t point[3]);
void campaign_landing(Campaign *c,Player *p,int speed);
void campaign_death_view(Campaign *c,Player *p,SceneCamera *view,int turn,int look);
void campaign_start_skill(Campaign *c,unsigned skill,unsigned seed);
unsigned campaign_zone(const Scene *scene,const int32_t point[3]);
void campaign_toggle_item(Campaign *c,unsigned item);
void campaign_throw_flare(Campaign *c,const Player *p,const SceneCamera *camera);
int campaign_init(Campaign *c,const MapFile *map,int translator_owned);
void campaign_release(Campaign *c);
void campaign_tick(Campaign *c,Player *player,Combat *combat,SceneCamera *camera);
const char *campaign_string(const Campaign *c,int offset);
void nyleve_prepare(MapFile *map);
void nyleve_skill(Campaign *c);
void nyleve_wildlife_roll(Campaign *c,unsigned seed);
void campaign_event(Campaign *c,unsigned event,int untrigger);
void campaign_muzzle(const Campaign *c,const SceneCamera *camera,int32_t origin[3]);
void campaign_noise(Campaign *c,const int32_t *source,unsigned loudness);
void campaign_shot(Campaign *c,Combat *combat,int damage);
int campaign_open(void *context,const int32_t point[3],const int32_t extent[3]);
void campaign_sound(Campaign *c,unsigned actor,unsigned sample,int loop);
void campaign_damage(Campaign *c,Player *p,int damage);
int campaign_weapon_tick(Campaign *c,Combat *b,const Scene *scene,const SceneCamera *camera,int fire,int alternate,int change);
#endif
