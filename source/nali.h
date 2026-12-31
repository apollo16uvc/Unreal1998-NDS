#ifndef NY_NALI_H
#define NY_NALI_H
/* NyLeve's Levit actor has Ambushing orders and no matching ambush
 * point. Stay at the authored position until frightened. last_sound
 * identifies the threat (-2 for player), touched the refuge slot + 1. */
static void ny_frighten(Campaign *c,unsigned slot,int threat){
    ActorState *s=c->states+slot;
    if(s->health<=0 || s->used)return;
    if(s->phase!=NY_CRINGE && s->phase!=NY_FLEE)
        ny_voice(c,ACTOR_NALI,0,s->position);
    s->last_sound=threat;s->touched=0;s->phase=NY_CRINGE;s->timer=c->ticks+30;
}
/* Nali.Retreating rejects paths toward a visible enemy. NyLeve has
 * no HomeBase, so prefer a nearby reachable point screened by cover. */
static unsigned ny_refuge(Campaign *c,ActorState *s,const int32_t *enemy){
    if(c->map->actor_count!=946 || c->map->actors[763].export_index!=4484)return 0;
    int32_t toward[3];
    ny_delta(s->position,enemy,toward);
    int64_t score=-1;
    unsigned choice=0;
    for(unsigned n=0;n<NY_NAV_COUNT;n++){
        unsigned i=ny_nodes[n];
        const int32_t *pos=c->states[i].position;
        int32_t v[3];int d=ny_delta(s->position,pos,v);
        if(d<80*80 || d>600*600 || abs(v[1])>90)continue;
        int64_t away=-(int64_t)v[0]*toward[0]-(int64_t)v[2]*toward[2];
        if(away<0 || !ny_clear_path(c,s->position,pos))continue;
        /* Cover outranks distance. A short leg gets another decision
         * at the next node instead of running past the turn. */
        int64_t rank=away+d;
        if(!ny_clear_path(c,pos,enemy))rank+=(INT64_C(1)<<32);
        if(rank>score){choice=i+1;score=rank;}
    }
    return choice;
}
static int ny_nali_threat(Campaign *c,const ActorState *s,int range){
    int nearest=range*range,slot=-1;
    for(unsigned n=0;n<c->listener_count;n++){
        unsigned i=c->listeners[n];
        const ActorState *other=c->states+i;
        int32_t v[3];
        if(!other->enabled || other->used || other->health<=0)continue;
        int d=ny_delta(s->position,other->position,v);
        if(d<nearest && ny_clear_path(c,s->position,other->position)){
            nearest=d;slot=(int)i;
        }
    }
    return slot;
}
static void ny_nali(Campaign *c,unsigned slot,const Player *p){
    ActorState *s=c->states+slot;
    const ActorDef *a=c->map->actors+slot;
    int32_t enemy[3],v[3];
    if(s->phase==NY_FADE){
        /* Destruction after escape is distinct from Pawn.Died. */
        if(c->ticks-s->timer>=520)s->used=1;
        return;
    }
    if(s->phase!=NY_CRINGE && s->phase!=NY_FLEE){
        s->phase=NY_IDLE;
        if((slot+c->ticks)%15)return;
        int threat=ny_nali_threat(c,s,a->data[3]);
        if(threat>=0)ny_frighten(c,slot,threat);
        return;
    }
    if((slot+c->ticks)%3)return;
    if(s->last_sound==-2){
        for(int k=0;k<3;k++)enemy[k]=p->position[k]/65536;
    }else{
        const ActorState *other=(unsigned)s->last_sound<c->map->actor_count?c->states+s->last_sound:NULL;
        if(!other || !other->enabled || other->used || other->health<=0){
            int threat=ny_nali_threat(c,s,a->data[3]);
            if(threat<0){s->phase=NY_IDLE;s->last_sound=-1;s->touched=0;return;}
            ny_frighten(c,slot,threat);
            return;
        }
        memcpy(enemy,other->position,sizeof(enemy));
    }
    int d=ny_delta(s->position,enemy,v);
    if(s->phase==NY_CRINGE){
        ny_face(s,v);
        if(c->ticks<s->timer)return;
        s->phase=NY_FLEE;s->timer=c->ticks;s->touched=ny_refuge(c,s,enemy);
    }
    int32_t dir[3]={-v[0],0,-v[2]};
    int reached=c->ticks-s->timer>=120;
    if(s->touched && s->touched<=c->map->actor_count){
        ny_delta(s->position,c->states[s->touched-1].position,dir);
        reached|=(int64_t)dir[0]*dir[0]+(int64_t)dir[2]*dir[2]<40*40;
        if(!reached && (int64_t)dir[0]*v[0]+(int64_t)dir[2]*v[2]>0 &&
           ny_clear_path(c,s->position,enemy)){
            /* A moving pursuer can cut off a previously safe route. */
            s->touched=0;dir[0]=-v[0];dir[2]=-v[2];
        }
    }
    if(reached){
        if(!ny_clear_path(c,s->position,enemy)){
            s->phase=NY_FADE;s->timer=c->ticks;
            s->health=s->health>35?40:s->health+5;
        }else{
            s->touched=ny_refuge(c,s,enemy);
            if(s->touched)s->timer=c->ticks;
            else ny_frighten(c,slot,s->last_sound);
        }
        return;
    }
    int close=600*c->map->unit_scale_q16/65536;
    int backing=d<=close*close && c->ticks-s->timer<30;
    if(!dir[0] && !dir[2])dir[2]=1;
    for(int attempt=0;attempt<3;attempt++){
        ny_face(s,backing?v:dir);
        int len=(int)sqrt((double)dir[0]*dir[0]+(double)dir[2]*dir[2]);
        if(len && ny_move(c,a,s,dir,backing?len*5/2:len))return;
        dir[0]=attempt?-v[2]:v[2];dir[2]=attempt?v[0]:-v[0];
    }
    s->phase=NY_CRINGE;s->timer=c->ticks+60;
    ny_voice(c,ACTOR_NALI,3,s->position);
}
#endif
