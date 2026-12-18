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
    unsigned mag_state,mag_clip,idle_timer,idle_random;
} Combat;
void combat_trace(Combat *c,const Scene *s,const SceneCamera *camera);
void combat_reset(Combat *c);
void combat_campaign_reset(Combat *c);
int combat_tick(Combat *c, const Scene *s, const SceneCamera *camera, int fire, int change);
#endif
