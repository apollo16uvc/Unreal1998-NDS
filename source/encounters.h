#ifndef CAMPAIGN_ENCOUNTERS_H
#define CAMPAIGN_ENCOUNTERS_H
typedef struct { uint16_t slot,export_id; uint8_t mask,odds; } SpawnRule;
#include "../prebuilt/encounters107.h"

/* PC GameInfo.IsRelevant runs once on entry. Keep spawn RNG independent
 * of combat, and never reroll actors restored from a save. */
static void spawn_rules(Campaign *c,int roll,unsigned seed){
    const SpawnRule *rules;
    unsigned count;
    if(c->map->actor_count==608){
        rules=vortex_rules;count=sizeof(vortex_rules)/sizeof(*rules);
    }else if(c->map->actor_count==946){
        rules=nyleve_rules;count=sizeof(nyleve_rules)/sizeof(*rules);
    }else return;
    for(unsigned n=0;n<count;n++){
        const SpawnRule *r=rules+n;
        if(c->map->actors[r->slot].export_index!=r->export_id)continue;
        ActorState *s=c->states+r->slot;
        if(!roll)s->enabled=(r->mask>>c->skill)&1;
        else if(r->odds<100 && s->enabled){
            seed=seed*1664525u+1013904223u;
            if((seed>>8)%100>=r->odds)s->enabled=0;
        }
    }
}
void nyleve_wildlife_roll(Campaign *c,unsigned seed){spawn_rules(c,1,seed);}
void nyleve_skill(Campaign *c){
    for(unsigned i=0;i<c->map->actor_count;i++){
        const ActorDef *a=c->map->actors+i;
        if(a->type==ACTOR_MANTA && !c->states[i].used)
            c->states[i].health=c->skill<=1?a->data[0]*3/5:a->data[0];
    }
    spawn_rules(c,0,0);
}
void campaign_start_skill(Campaign *c,unsigned skill,unsigned seed){
    c->skill=skill>3?3:skill;
    nyleve_skill(c);
    nyleve_wildlife_roll(c,seed);
}

/* Pawn.PreBeginPlay adds the per-instance Skill before clamping. */
static unsigned pawn_skill(const Campaign *c,const ActorDef *a){
    if(a->type==ACTOR_SKAARJ && (a->export_index==VORTEX_DUCT || a->export_index==VORTEX_HALL))return 3;
    if(a->type==ACTOR_BRUTE && a->export_index==4628 && c->skill<3)return c->skill+1;
    return c->skill;
}
/* UnrealGameInfo.ReduceDamage precedes armour. Pawn.TakeDamage falls
 * back to raw damage when the player has no inventory at all. */
static void enemy_hit(Campaign *c,Player *p,int damage,unsigned skill){
    if(c->has_inventory)damage=damage*(2+(int)skill)/5;
    campaign_damage(c,p,damage);
}
#endif
