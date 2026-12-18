#include "combat.h"
#include <string.h>

void combat_reset(Combat *c) { *c=(Combat){.ammo={999,100},.owned=3,.anim_start=14,.anim_count=2,.anim_rate=120}; }
void combat_campaign_reset(Combat *c) { *c=(Combat){.weapon=-1,.anim_start=14,.anim_count=2,.anim_rate=120}; }
int combat_tick(Combat *c, const Scene *s, const SceneCamera *camera, int fire, int change) {
    if (camera->paused) return 0;
    if (c->flash) c->flash--;
    if (c->impact_life) c->impact_life--;
    if (c->beam_life) c->beam_life--;
    if (c->cooldown) c->cooldown--;
    if (!c->owned) { c->weapon=-1;return 0; }
    if (change) {
        int old=c->weapon;
        c->weapon=c->owned==3 ? c->weapon^1 : c->owned&1 ? 0 : 1;
        c->cooldown=0;c->animation=0;
        return old==c->weapon ? 0 : 2;
    }
    if (c->weapon<0 || c->weapon>1) return 0;
    int rate=c->weapon ? 10 : 18;
    c->animation=c->cooldown>rate-9 ? 1+(rate-c->cooldown)/3 : 0;
    if (!fire || c->cooldown || !c->ammo[c->weapon]) return 0;
    c->ammo[c->weapon]--; c->shots++; c->cooldown=rate; c->animation=1; c->flash=3;
    combat_trace(c,s,camera);
    return 1;
}
void combat_trace(Combat *c,const Scene *s,const SceneCamera *camera) {
    int32_t f[3],r[3],u[3];
    scene_axes(camera,f,r,u);
    memcpy(c->origin,camera->position,sizeof(c->origin));
    for (int j=0;j<3;j++) c->end[j]=c->origin[j]+f[j]*s->far_clip/4096;
    c->impact_life=scene_trace(s,c->origin,c->end,&c->impact) ? 18 : 0;
    if (c->impact_life) memcpy(c->end,c->impact.position,sizeof(c->end));
    c->beam_life=c->weapon ? 2 : 8;
}
