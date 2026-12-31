#ifndef COMBAT_H
#define COMBAT_H
#include "scene.h"
typedef struct {
    int weapon,cooldown,animation,flash,impact_life,beam_life;
    unsigned ammo[2],shots;
    int32_t origin[3],end[3];
    SceneHit impact;
    unsigned owned;
    unsigned power_level,disp_state,anim_start,anim_count,anim_ticks,anim_rate,tween_ticks,pose_serial;
    unsigned charge_ticks,charge_drain,alt_latched,pending_weapon,sound_flags;
    unsigned shot_damage,shot_tier,shot_alt,shot_scale;
    unsigned mag_state;
    /* Keep the old 32-bit clip word layout for existing DS saves. */
    uint16_t mag_clip;
    uint8_t stinger_ammo,legacy_shells; /* Merged on load of R109 and earlier. */
    unsigned idle_timer,idle_random;
} Combat;
enum { AUTOMAG_MAX=200, STINGER_MAX=200 };
static inline int automag_ammo(Combat *b,unsigned rounds){
    if(!rounds || b->ammo[1]>=AUTOMAG_MAX)return 0;
    unsigned room=AUTOMAG_MAX-b->ammo[1];
    b->ammo[1]+=rounds<room?rounds:room;
    return 1;
}
void combat_trace(Combat *c,const Scene *s,const SceneCamera *camera);
void combat_reset(Combat *c);
void combat_campaign_reset(Combat *c);
int combat_tick(Combat *c, const Scene *s, const SceneCamera *camera, int fire, int change);
#endif
