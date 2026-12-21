#ifndef CAMPAIGN_H
#define CAMPAIGN_H
#include "map_file.h"
#include "player.h"
#include "combat.h"
#include "item_amounts.h"
#include "movers.h"
enum { CUE_IMPACT, CUE_PAIN, CUE_DEATH, CUE_GIB, CUE_WATER_IN, CUE_WATER_OUT, CUE_FLARE, CUE_FLARE_END, CUE_ALERT, CUE_ACTOR };
enum { SKAARJ_DUCT_WAIT=3, SKAARJ_DUCT_GLIMPSE=4 };
enum { ROLE_NONE, ROLE_BODY, ROLE_FLARE };
enum { FX_BLAST_ALT=100, FX_BLAST_CHILD, FX_BLACK_SMOKE, FX_SMOKE_ALT, FX_RING };
typedef struct { unsigned kind, sample; int32_t point[3]; } PositionCue;
typedef struct { unsigned touched,used,enabled,timer;int last_sound,phase,health,yaw;int32_t position[3]; } ActorState;
typedef struct { unsigned event,due;int untrigger,other; } PendingEvent;
typedef struct { unsigned sample,actor;int loop; } CampaignSound;
typedef struct { int32_t position[3];unsigned life,size,kind; } CampaignEffect;
typedef struct {int32_t position[3],velocity[3];unsigned life,damage,charged;} CampaignProjectile;
/* PC impact light outlasts the eight sprite frames. Keep its tail out
 * of the particle pool so it cannot starve later explosions. */
typedef struct {int32_t position[3];unsigned born,stage,active;} ImpactLight;
typedef struct {int32_t position[3],velocity[3];unsigned life,kind,owner,mesh,texture,size,bounces;int yaw,pitch;} CampaignDebris;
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

} Campaign;
unsigned campaign_zone(const Scene *scene,const int32_t point[3]);
void campaign_toggle_item(Campaign *c,unsigned item);
void campaign_throw_flare(Campaign *c,const Player *p,const SceneCamera *camera);
int campaign_init(Campaign *c,const MapFile *map,int translator_owned);
void campaign_release(Campaign *c);
void campaign_tick(Campaign *c,Player *player,Combat *combat,SceneCamera *camera);
const char *campaign_string(const Campaign *c,int offset);
void campaign_event(Campaign *c,unsigned event,int untrigger);
void campaign_muzzle(const Campaign *c,const SceneCamera *camera,int32_t origin[3]);
void campaign_shot(Campaign *c,Combat *combat,int damage);
int campaign_open(void *context,const int32_t point[3],const int32_t extent[3]);
void campaign_sound(Campaign *c,unsigned actor,unsigned sample,int loop);
void campaign_damage(Campaign *c,Player *p,int damage);
int campaign_weapon_tick(Campaign *c,Combat *b,const Scene *scene,const SceneCamera *camera,int fire,int alternate,int change);
#endif
