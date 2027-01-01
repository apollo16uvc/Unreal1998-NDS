#ifndef NYLEVE_ORDERS_H
#define NYLEVE_ORDERS_H
static int ny_delta(const int32_t *from,const int32_t *to,int32_t *v){
    int64_t d2=0;
    for(int k=0;k<3;k++){
        v[k]=to[k]-from[k];
        d2+=(int64_t)v[k]*v[k];
    }
    return d2>INT32_MAX?INT32_MAX:(int)d2;
}
static void ny_face(ActorState *s,const int32_t *v){
    if(v[0] || v[2])s->yaw=(int)(atan2((double)v[0],(double)-v[2])*5215.189175)&32767;
}

#include "pursuit.h"

static void ny_alert(Campaign *c,unsigned i){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT || s->last_sound<=-2)return;
    if(s->phase==NY_PATROL || s->phase==NY_PAUSE)
        for(unsigned n=0;n<c->listener_count;n++)
            if(c->listeners[n]==i)c->memory[n].resume=s->last_sound;
    ny_voice(c,a->type,0,s->position);
    /* A Brute's first alert sets its attack deadline. Search and patrol
     * preserve that stamp, so FirstHatePlayerEvent survives reacquisition. */
    if(a->data[15]==NY_ORDER && a->data[8] && !s->touched)campaign_event(c,a->data[8],0);
    s->last_sound=-2;
    if(a->type==ACTOR_TENTACLE){
        position_cue(c,CUE_NY,TN_CURL,s->position);
        s->phase=NY_UNCURL;s->timer=c->ticks;
        s->touched=c->ticks+attack_end(ny_attack(a->type,NY_UNCURL));
        return;
    }
    s->phase=NY_MOVE;
    s->touched=c->ticks+45-pawn_skill(c,a)*5;
}

static int ny_signal(Campaign *c,unsigned i){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(!s->enabled)return 1;
    if(a->type==ACTOR_THROW){
        ActorState *body=c->states+a->data[7];
        body->phase=NY_MOVE;body->timer=c->ticks;
        body->yaw=a->data[8];body->health=a->data[9];body->last_sound=a->data[10];
        body->touched=0;
    }else if(a->type==ACTOR_BIRD){
        if(!s->used && s->phase==NY_DORMANT)s->phase=NY_MOVE;
    }else if(a->data[15]==NY_FACTORY){
        if(s->phase==NY_DORMANT){
            s->phase=NY_SPAWNING;
            s->timer=c->ticks;
            queue(c,a->data[14],0,0,i);
        }
    }else if(a->type==ACTOR_BRUTE && a->data[9]){
        if(s->health>0 && s->phase!=NY_ALARM && s->phase!=NY_ALARM_WAIT){
            s->phase=NY_ALARM;s->last_sound=a->data[9];s->timer=c->ticks+240;
        }
    }else return 0;
    return 1;
}

/* CreatureFactory defaults to one covert spawn. A blocked or observed
 * SpawnPoint causes a retry, never a second active creature. */
static void ny_spawn(Campaign *c,const ActorDef *a,ActorState *s,const SceneCamera *camera){
    if(c->ticks<s->timer)return;
    s->timer=c->ticks+60;
    int32_t f[3],right[3],up[3];
    scene_axes(camera,f,right,up);
    unsigned n=a->data[13]?3:a->data[12]?2:1,first=random_value(c)%n;
    for(unsigned j=0;j<n;j++){
        unsigned slot=a->data[11+(j+first)%n];
        if(!slot || slot>=c->map->actor_count || !c->states[slot].enabled)continue;
        const int32_t *at=c->states[slot].position;
        int32_t v[3],box[3]={a->radius,a->height-2,a->radius};
        int dist=ny_delta(camera->position,at,v);
        int facing=f[0]*v[0]+f[1]*v[1]+f[2]*v[2];
        if(dist<72*72 || (facing>0 && ny_clear_path(c,camera->position,at)))continue;
        if(!scene_box_open(&c->map->scene,at,box) || !movers_clear(&c->movers,at,box) ||
           !actors_clear(c,at,box))continue;
        memcpy(s->position,at,sizeof(s->position));
        queue(c,c->map->actors[slot].event,0,0,(int)slot);
        s->health=a->type==ACTOR_MANTA && c->skill<=1?a->data[0]*3/5:a->data[0];s->used=0;s->yaw=c->map->actors[slot].data[0];
        s->last_sound=a->data[7]?a->data[7]:-1;
        s->phase=a->data[7]?NY_PATROL:NY_IDLE;
        if(!a->data[7] && (a->type!=ACTOR_MANTA || c->skill))ny_alert(c,(unsigned)(a-c->map->actors));
        return;
    }
}

/* ScriptedPawn.AlarmPaused turns to ShootTarget or the enemy. Keep
 * the hand cursor in the saved attack deadline while the alarm owns it. */
static void ny_alarm_attack(Campaign *c,ActorState *s,const ActorDef *node,const Player *p){
    int32_t target[3],v[3];
    int named=node->data[9]>0 && (unsigned)node->data[9]<c->map->actor_count;
    if(named)memcpy(target,c->states[node->data[9]].position,sizeof(target));
    else for(int j=0;j<3;j++)target[j]=p->position[j]/65536;
    ny_delta(s->position,target,v);
    ny_face(s,v);
    unsigned age=c->ticks+node->data[8]-s->timer;
    AttackClip clip=ny_attack(ACTOR_BRUTE,NY_LEFT);
    if((s->touched==1 && age>=ALARM_TWEEN) ||
       (s->touched==2 && age>=ALARM_TWEEN+attack_notify(clip,clip.first))){
        if(named || ny_clear_path(c,s->position,target))
            ny_rocket(c,s,target,named?NULL:p,s->touched==1?1:-1);
        s->touched++;
    }
}
static void ny_route(Campaign *c,const ActorDef *a,ActorState *s,const Player *p){
    int alarm=s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT;
    int slot=s->last_sound;
    if(slot<=0 || (unsigned)slot>=c->map->actor_count){s->phase=NY_IDLE;s->last_sound=-1;return;}
    const ActorDef *node=c->map->actors+slot;
    int32_t v[3];
    if(s->phase==NY_PAUSE || s->phase==NY_ALARM_WAIT){
        if(c->ticks<s->timer){
            if(alarm && node->data[10])ny_alarm_attack(c,s,node,p);
            return;
        }
        if(alarm)s->touched=c->ticks;
        s->last_sound=node->data[7];
        if(!s->last_sound){
            s->last_sound=alarm?-2:-1;
            s->phase=alarm?NY_MOVE:NY_IDLE;
            return;
        }
        s->phase=alarm?NY_ALARM:NY_PATROL;s->timer=c->ticks+240;
        return;
    }
    int d=ny_delta(s->position,c->states[slot].position,v);
    if(v[0]*v[0]+v[2]*v[2]>35*35 && !(alarm && c->ticks>=s->timer)){
        EnemyMemory *m=ny_memory(c,(unsigned)(s-c->states));
        if(m)ny_pursue(c,a,s,m,c->states[slot].position);
        else {ny_face(s,v);ny_move(c,a,s,v,(int)sqrt((double)d));}
        if(alarm && node->data[11]){
            for(int j=0;j<3;j++)v[j]=p->position[j]/65536-s->position[j];
            ny_face(s,v);
        }
        return;
    }
    EnemyMemory *m=ny_memory(c,(unsigned)(s-c->states));
    if(m){m->waypoint=-1;m->reroute=0;}
    s->timer=c->ticks+node->data[8];s->phase=alarm?NY_ALARM_WAIT:NY_PAUSE;
    if(alarm && node->data[10]){
        s->touched=1;
        ny_alarm_attack(c,s,node,p);
    }
}

/* ThrowStuff supplies a world-space velocity. Apply one damped bounce
 * and keep the thrown body in its original saved actor slot. */
static void ny_body(Campaign *c,ActorState *s){
    if(s->phase!=NY_MOVE)return;
    s->health-=14;
    int32_t next[3]={s->position[0]+s->yaw/60,s->position[1]+s->health/60,s->position[2]+s->last_sound/60};
    SceneHit hit;unsigned door;
    if(scene_trace(&c->map->scene,s->position,next,&hit) || movers_trace(&c->movers,s->position,next,&hit,&door)){
        for(int k=0;k<3;k++)s->position[k]=hit.position[k]+hit.normal[k]/4096;
        if(hit.normal[1]>9000 || s->touched){s->phase=NY_IDLE;return;}
        s->touched=1;
        int v[3]={s->yaw,s->health,s->last_sound};
        int dot=(v[0]*hit.normal[0]+v[1]*hit.normal[1]+v[2]*hit.normal[2])/16384;
        for(int k=0;k<3;k++)v[k]=(v[k]-2*dot*hit.normal[k]/16384)*7/10;
        s->yaw=v[0];s->health=v[1]*9/10;s->last_sound=v[2];
        spawn_fx(c,FX_BLAST_CHILD,8,16,s->position);
        position_cue(c,CUE_PAIN,0,s->position);
    }else memcpy(s->position,next,sizeof(next));
    if(c->ticks-s->timer>240)s->phase=NY_IDLE;
}

#include "wildlife.h"
#endif
