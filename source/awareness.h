#ifndef NY_AWARENESS_H
#define NY_AWARENESS_H
/* Memory is indexed by the same ordered list on every load, including
 * disabled pawns and future factory spawns. Only observations write goal. */
static void ny_remember(Campaign *c,unsigned slot,const int32_t *source){
    EnemyMemory *m=ny_memory(c,slot);
    if(!m)return;
    memcpy(m->goal,source,sizeof(m->goal));
    m->expires=c->ticks+(c->map->actors[slot].type==ACTOR_SKAARJ?90:30)*60;
    m->waypoint=-1;
    m->reroute=0;
}

/* UnPawn.cpp CanHear, loudness in thousandths. Convert the map scale
 * once per noise. Reject inaudible events before BSP and mover traces. */
void campaign_noise(Campaign *c,const int32_t *source,unsigned loudness){
    if(!c->listener_count || !loudness || c->dead)return;
    if(loudness>4000)loudness=4000;
    int scale=c->map->unit_scale_q16;
    int radius=(int)((int64_t)2*loudness*scale/65536);
    int power=(int)((int64_t)1200000*scale*scale/4294967296LL);
    for(unsigned n=0;n<c->listener_count;n++){
        unsigned i=c->listeners[n];
        ActorState *s=c->states+i;
        const ActorDef *a=c->map->actors+i;
        if(!s->enabled || s->used || s->health<=0)continue;
        /* AlarmPoint scripts own both Warriors until released. The two
         * pawn families use overlapping phase numbers. */
        if(a->type==ACTOR_SKAARJ){
            if(s->phase<SK_READY && a->data[4])continue;
        }else if(s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT ||
                 s->phase==NY_SPAWNING || s->phase==NY_DORMANT)continue;
        if(a->type==ACTOR_MANTA && !c->skill && s->last_sound>-2)continue;
        int32_t delta[3];
        int d=ny_delta(s->position,source,delta);
        if(d>radius*radius)continue;
        unsigned threshold=a->type==ACTOR_TENTACLE?10000:300;
        unsigned alert=s->last_sound<=-2?250:0;
        /* perceived=min(power/d,2), alert bonus capped at 0.5. */
        int64_t stimulus=(int64_t)loudness*(d<power/2?2*d:power)
                         +(int64_t)alert*(d<2*power?d/2:power);
        if(!d)stimulus=2*loudness+alert/2;
        if(stimulus<(int64_t)threshold*(d?d:1) || !ny_clear_path(c,s->position,source))continue;
        if(a->type==ACTOR_SKAARJ){
            if(!s->phase || s->phase==SK_READY)s->phase=SK_HUNT;
        }else ny_alert(c,i);
        ny_remember(c,i,source);
        ny_face(s,delta);
    }
}

static void ny_search(Campaign *c,unsigned slot){
    ActorState *s=c->states+slot;
    const ActorDef *a=c->map->actors+slot;
    EnemyMemory *m=ny_memory(c,slot);
    if(!m || !m->expires || c->ticks>=m->expires){
        int next=m?m->resume:0;
        if(next<1 || (unsigned)next>=c->map->actor_count)next=0;
        s->phase=a->type==ACTOR_SKAARJ?SK_READY:next?NY_PATROL:NY_IDLE;
        s->last_sound=next?next:-1;
        s->timer=0;
        if(m){
            c->steering[m-c->memory]=(EnemySteering){0};
            *m=(EnemyMemory){0};
        }
        return;
    }
    s->phase=a->type==ACTOR_SKAARJ?SK_HUNT:NY_HUNT;
    int32_t v[3];
    int d=ny_delta(s->position,m->goal,v);
    int reach=nav_radius(c,a);
    if(a->type!=ACTOR_MANTA && abs(v[1])<=a->height)d-=v[1]*v[1];
    if(d<=reach*reach || a->type==ACTOR_TENTACLE){
        /* Search briefly at the destination instead of walking in place. */
        if(m->expires-c->ticks>180)m->expires=c->ticks+180;
        s->yaw=(s->yaw+546)&32767;
        return;
    }
    ny_pursue(c,a,s,m,m->goal);
}
#endif
