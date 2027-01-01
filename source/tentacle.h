#ifndef NY_TENTACLE_H
#define NY_TENTACLE_H
/* Dry Tentacles are fixed to the ceiling. In a water zone, accelerate
 * towards the target up to 100 UU/s. Never swim across the zone boundary. */
static int tentacle_swim(Campaign *c,const ActorDef *a,ActorState *s,const int32_t *v,int distance){
    if(s->phase!=NY_SWIM){s->timer=c->ticks;s->phase=NY_SWIM;}
    unsigned age=c->ticks-s->timer;
    if(age%3)return 1;
    int speed=age<60?(int)(age+3)*100/60:100;
    int stride=(int)((int64_t)speed*c->map->unit_scale_q16/(20*65536));
    if(!stride)return 1;
    return ny_step(c,a,s,v,distance,stride);
}

static void tentacle_think(Campaign *c,unsigned slot,Player *p){
    const ActorDef *a=c->map->actors+slot;
    ActorState *s=c->states+slot;
    if(s->health<=0){
        if(s->phase==NY_DEAD)tentacle_drop(c,s);
        return;
    }
    int phase=s->phase;
    unsigned age=c->ticks-s->timer;
    AttackClip clip=ny_attack(a->type,phase);
    int playing=age<attack_end(clip);
    int contact=phase==NY_MELEE && playing && age>=attack_notify(clip,clip.first);
    if(playing && !contact && phase!=NY_CURL)return;
    if(phase==NY_CURL && !playing){s->phase=phase=NY_IDLE;}
    if((phase==NY_READY || phase==NY_TENT_HIT) && c->ticks<s->touched)return;
    if((phase==NY_IDLE || phase==NY_CURL) && (c->ticks+slot)%12)return;
    if((phase==NY_MOVE || phase==NY_WATCH || phase==NY_SWIM) && (c->ticks+slot)%3 &&
       !(phase==NY_SWIM && !(age%3)))return;
    int32_t target[3],v[3];
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int d2=ny_delta(s->position,target,v);
    int seen=p->health>0 && d2 && d2<=a->data[3]*a->data[3] && ny_clear_path(c,s->position,target);
    int swimming=(c->water_zones>>campaign_zone(&c->map->scene,s->position))&1;
    int reach=a->radius+((contact?98:70)+17)*p->scale/65536;
    int melee=swimming && d2<=reach*reach && abs(v[1])<=a->height+39*p->scale/65536;
    if(contact){
        if(seen && melee){
            enemy_hit(c,p,30,pawn_skill(c,a));
            ny_push(p,v,(int)sqrt((double)d2),300);
            position_cue(c,CUE_NY,TN_HIT,s->position);
        }
        s->phase=NY_RECOVER;
        return;
    }
    if(!seen){
        if(s->last_sound<=-2){
            EnemyMemory *m=ny_memory(c,slot);
            if(p->health<=0 && m)m->expires=0;
            ny_watch(c,slot,p,target);
        }
        return;
    }
    ny_remember(c,slot,target);
    ny_face(s,v);
    if(s->last_sound>-2){ny_alert(c,slot);return;}
    if(phase==NY_ATTACK && !melee){
        unsigned refire=pawn_skill(c,a)?70:52;
        if(random_value(c)%100>=refire){
            s->phase=NY_READY;s->timer=c->ticks;s->touched=c->ticks+ALARM_TWEEN;
            return;
        }
    }
    if(melee){
        s->phase=NY_MELEE;s->timer=c->ticks;
        position_cue(c,CUE_NY,TN_WHIP,s->position);
        return;
    }
    if(swimming && ((c->water_zones>>campaign_zone(&c->map->scene,target))&1) &&
       tentacle_swim(c,a,s,v,(int)sqrt((double)d2)))return;
    if(phase==NY_MOVE && c->ticks<s->touched)return;
    s->timer=c->ticks;
    if(ny_spit(c,s,a,target,p))s->phase=NY_ATTACK;
    else {s->phase=NY_MOVE;s->touched=c->ticks+12;}
}
#endif
