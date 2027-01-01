#ifndef NY_TACTICS_H
#define NY_TACTICS_H
/* Only share a confirmed observation with a nearby friend. No TeamTag
 * groups are defined in NyLeve. Receiving a report never relays it. */
static void ny_report(Campaign *c,unsigned slot,const int32_t *target){
    const ActorState *caller=c->states+slot;
    int reach=2000*c->map->unit_scale_q16/65536;
    for(unsigned n=0;n<c->listener_count;n++){
        unsigned i=c->listeners[n];
        ActorState *s=c->states+i;
        if(i==slot || !s->enabled || s->used || s->health<=0 ||
           c->map->actors[i].type!=c->map->actors[slot].type ||
           (s->phase!=NY_IDLE && s->phase!=NY_PAUSE && s->phase!=NY_PATROL))continue;
        int32_t v[3];
        if(ny_delta(s->position,caller->position,v)>reach*reach ||
           !ny_clear_path(c,s->position,caller->position))continue;
        ny_alert(c,i);
        ny_remember(c,i,target);
        ny_delta(s->position,target,v);
        ny_face(s,v);
    }
}

/* Check the first 300 Unreal units of each actual muzzle path. The
 * shooter may still hit a friend who moves into a rocket after launch. */
static int ny_friend_in_lane(Campaign *c,const ActorState *shooter,
                             const int32_t *start,const int32_t *delta,int distance){
    int limit=300*c->map->unit_scale_q16/65536;
    if(limit>distance)limit=distance;
    int32_t end[3];
    for(int k=0;k<3;k++)end[k]=start[k]+delta[k]*limit/distance;
    for(unsigned n=0;n<c->listener_count;n++){
        unsigned i=c->listeners[n];
        const ActorState *other=c->states+i;
        const ActorDef *a=c->map->actors+i;
        if(a->type!=ACTOR_BRUTE || other==shooter || !other->enabled || other->used || other->health<=0)continue;
        unsigned fraction;
        if(abs(other->position[0]-start[0])<=limit+a->radius &&
           abs(other->position[2]-start[2])<=limit+a->radius &&
           cylinder_fraction(a,other,start,end,&fraction))return 1;
    }
    return 0;
}

static void ny_sidestep(Campaign *c,ActorState *s){
    s->phase=(random_value(c)&1)?NY_STEP_LEFT:NY_STEP_RIGHT;
    s->timer=c->ticks;
}

/* Use short movement commitments rather than a new random heading every
 * physics tick. Phase and start time already travel with actor saves. */
static void ny_tactical(Campaign *c,const ActorDef *a,ActorState *s,
                        const int32_t *v,int distance){
    int flying=a->type==ACTOR_MANTA;
    unsigned age=c->ticks-s->timer;
    int evading=s->phase==NY_STEP_LEFT || s->phase==NY_STEP_RIGHT;
    if(evading && age>=(flying?24u:30u)){s->phase=NY_MOVE;evading=0;}
    if(flying && !evading){
        s->phase=NY_MOVE;
        if(ny_move(c,a,s,v,distance))return;
        ny_sidestep(c,s);evading=1;
    }
    if(!evading && (!ny_tactical_phase(s->phase) || age>=42)){
        int scale=c->map->unit_scale_q16;
        int aggression=50+(int)(random_value(c)%201); /* CombatStyle 0.8 */
        if(distance>1000*scale/65536)aggression+=100;
        if(v[1]<-140*scale/65536)aggression-=20;
        s->timer=c->ticks;
        /* LesserBrute.GoBerserk uses class health, even on map overrides. */
        if(s->phase==NY_RUSH || (s->health<135 && random_value(c)%100<70))s->phase=NY_RUSH;
        else if(aggression>(int)(random_value(c)%200))s->phase=NY_ADVANCE;
        else s->phase=(random_value(c)&1)?NY_STRAFE_LEFT:NY_STRAFE_RIGHT;
    }
    if(s->phase==NY_ADVANCE || s->phase==NY_RUSH){
        if(ny_move(c,a,s,v,distance))return;
        ny_sidestep(c,s);evading=1;
    }
    int side=(s->phase==NY_STEP_LEFT || s->phase==NY_STRAFE_LEFT)?1:-1;
    int forward=evading?(flying?-4:0):(distance<220*c->map->unit_scale_q16/65536?-3:5);
    int lateral=10-abs(forward);
    /* Reverse on obstruction. The ground and capsule checks in ny_move
     * are also used here, including against moving doors and crates. */
    for(int attempt=0;attempt<2;attempt++,side=-side){
        int32_t dir[3]={(v[0]*forward+side*v[2]*lateral)/10,
                        flying?distance/2:0,
                        (v[2]*forward-side*v[0]*lateral)/10};
        int length=(int)sqrt((double)dir[0]*dir[0]+(double)dir[1]*dir[1]+(double)dir[2]*dir[2]);
        if(length && ny_move(c,a,s,dir,length)){
            if(attempt)s->phase=evading?(side>0?NY_STEP_LEFT:NY_STEP_RIGHT):
                                         (side>0?NY_STRAFE_LEFT:NY_STRAFE_RIGHT);
            return;
        }
    }
    s->phase=NY_MOVE;
}
#endif
