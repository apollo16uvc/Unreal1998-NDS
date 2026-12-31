#ifndef NY_CREATURES_H
#define NY_CREATURES_H
/* Tentacle.uc fires below the suspended body, without leading. */
static int ny_spit(Campaign *c,ActorState *s,const ActorDef *a,const int32_t *target){
    int32_t start[3]={s->position[0],s->position[1]-a->height*6/5,s->position[2]},v[3];
    if(!ny_clear_path(c,s->position,start) || !ny_clear_path(c,start,target))return 0;
    int distance=(int)sqrt((double)ny_delta(start,target,v));
    if(!distance)return 0;
    for(unsigned i=6;i<12;i++){
        CampaignProjectile *p=c->projectiles+i;
        if(p->life)continue;
        *p=(CampaignProjectile){.life=420,.damage=12,.charged=NY_STING};
        for(int k=0;k<3;k++){
            p->position[k]=start[k]*65536;
            p->velocity[k]=(int32_t)((int64_t)v[k]*c->map->unit_scale_q16*800/(distance*60));
        }
        ny_voice(c,a->type,3,start);
        return 1;
    }
    return 0;
}
static void ny_sting_tick(Campaign *c,Player *p,CampaignProjectile *shot,
                          const int32_t *from,const int32_t *to){
    SceneHit h;unsigned door,best=65537,f;
    int victim=-1;
    if(scene_trace(&c->map->scene,from,to,&h))best=h.fraction;
    if(movers_trace(&c->movers,from,to,&h,&door) && h.fraction<best)best=h.fraction;
    ActorDef body={.radius=17*p->scale/65536,.height=39*p->scale/65536};
    ActorState player={0};
    for(int k=0;k<3;k++)player.position[k]=p->position[k]/65536;
    if(cylinder_fraction(&body,&player,from,to,&f) && f<best){best=f;victim=-2;}
    for(unsigned n=0;n<c->blocker_count;n++){
        unsigned i=c->blockers[n];
        const ActorDef *a=c->map->actors+i;
        const ActorState *s=c->states+i;
        if(a->type==(shot->charged==SK_BOLT?ACTOR_SKAARJ:ACTOR_TENTACLE) || !s->enabled || s->used ||
           s->phase==LOOT_RELEASED || (ny_pawn(a->type) && s->health<=0))continue;
        int k;
        for(k=0;k<3;k++)
            if(abs(from[k]-s->position[k])>(k==1?a->height:a->radius)+abs(to[k]-from[k]))break;
        if(k==3 && cylinder_fraction(a,s,from,to,&f) && f<best){best=f;victim=i;}
    }
    if(best>65536 && shot->life){
        for(int k=0;k<3;k++)shot->position[k]+=shot->velocity[k];
        return;
    }
    int32_t at[3];
    for(int k=0;k<3;k++)at[k]=from[k]+(to[k]-from[k])*(int)best/65536;
    shot->life=0;
    if(victim==-2){
        enemy_hit(c,p,shot->damage,shot->charged==SK_BOLT && c->map->actor_count==608?3:c->skill);
        for(int k=0;k<3;k++)p->velocity[k]+=shot->velocity[k]/8;
        if(shot->velocity[1]>0)p->grounded=0;
    }else if(victim>=0)damage_actor(c,(unsigned)victim,shot->damage,at);
    else{
        spawn_fx(c,FX_BLAST_CHILD,24,55,at);
        if(shot->charged==SK_BOLT)position_cue(c,CUE_IMPACT,0,at);
        else position_cue(c,CUE_NY,17,at);
    }
}
static void ny_watch(Campaign *c,unsigned slot){
    ActorState *s=c->states+slot;
    EnemyMemory *m=ny_memory(c,slot);
    if(!m || !m->expires || c->ticks>=m->expires ||
       (s->phase==NY_WATCH && c->ticks>=s->timer && random_value(c)%10==0)){
        s->phase=NY_IDLE;s->last_sound=-1;
        if(m)*m=(EnemyMemory){0};
        return;
    }
    if(s->phase!=NY_WATCH || c->ticks>=s->timer){
        int32_t v[3];ny_delta(s->position,m->goal,v);ny_face(s,v);
        s->phase=NY_WATCH;s->timer=c->ticks+60+random_value(c)%61;
    }
}
static void ny_manta_strike(Campaign *c,unsigned slot,Player *p,const int32_t *target){
    ActorState *s=c->states+slot;
    const ActorDef *a=c->map->actors+slot;
    int32_t aim[3]={target[0],target[1]+31*p->scale/65536,target[2]},v[3];
    /* Manta.MeleeAttack.Bump takes one hit, reverses at half speed and
     * accelerates upwards. Keep the attack clock running until AnimEnd. */
    if(s->phase==NY_REBOUND || s->phase==NY_WHIP_REBOUND){
        ny_delta(aim,s->position,v);
        v[1]=abs(v[1])+a->height;
        int len=(int)sqrt((double)v[0]*v[0]+(double)v[1]*v[1]+(double)v[2]*v[2]);
        ny_move(c,a,s,v,2*len);
        return;
    }
    int d=(int)sqrt((double)ny_delta(s->position,aim,v));
    if(d)ny_move(c,a,s,v,d);
    int distance=(int)sqrt((double)ny_delta(s->position,target,v));
    int r=a->radius+17*p->scale/65536;
    if(abs(v[1])<=a->height+39*p->scale/65536 && (int64_t)v[0]*v[0]+(int64_t)v[2]*v[2]<=r*r &&
       ny_clear_path(c,s->position,target)){
        enemy_hit(c,p,20,c->skill);
        ny_push(p,v,distance,200);
        ny_report(c,slot,target);
        s->phase=s->phase==NY_WHIP_RUN?NY_WHIP_REBOUND:NY_REBOUND;
    }
}
#endif
