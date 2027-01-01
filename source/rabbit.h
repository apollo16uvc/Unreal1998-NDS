#ifndef NY_RABBIT_H
#define NY_RABBIT_H
/* NaliRabbit has a damage threshold, no hit point pool. Keep its grazing
 * centre in health (two signed map coordinates), clip length or remaining
 * travel in last_sound, and graze deadline or threat ID in touched. */
static int rabbit_evading(int phase){
    return phase==NY_FLEE || phase==RB_LAND || phase==RB_RUN ||
           phase==RB_ALERT_CALL || phase==RB_ALERT_LOOK;
}
static void rabbit_settle(ActorState *s){
    s->phase=NY_IDLE;s->touched=0;s->last_sound=0;
    s->health=(int)((uint32_t)(uint16_t)s->position[0]<<16 | (uint16_t)s->position[2]);
}
static void rabbit_pause(Campaign *c,ActorState *s,int alert){
    unsigned roll=random_value(c)%10,rate,frames;
    if(!alert && roll<6){
        s->phase=RB_EAT;rate=20+random_value(c)%21;frames=40;
    }else if(roll<(alert?3u:8u)){
        s->phase=alert?RB_ALERT_CALL:RB_CALL;rate=40+random_value(c)%21;frames=16;
        position_cue(c,CUE_NY,RABBIT_CALL,s->position);
    }else{
        s->phase=alert?RB_ALERT_LOOK:RB_LOOK;rate=20+random_value(c)%31;frames=28;
    }
    s->timer=c->ticks;
    s->last_sound=((frames-1)*200+rate-1)/rate;
}
static int rabbit_trace(Campaign *c,const int32_t *from,const int32_t *to,SceneHit *hit){
    SceneHit mover;unsigned door;
    int found=scene_trace(&c->map->scene,from,to,hit);
    if(movers_trace(&c->movers,from,to,&mover,&door) && (!found || mover.fraction<hit->fraction)){
        *hit=mover;return 1;
    }
    return found;
}
static void rabbit_axes(int yaw,int32_t *f){
    SceneCamera cam={.yaw=yaw};
    int32_t r[3],u[3];
    scene_axes(&cam,f,r,u);
}
/* TestDirection probes a short stretch during escape and the entire
 * proposed route during grazing. Try the tangent when close to a wall. */
static int rabbit_route(Campaign *c,const ActorDef *a,ActorState *s,int yaw,int escape,int along){
    int scale=c->map->unit_scale_q16;
    int minimum=escape?150*scale/65536:6*a->radius;
    int length=minimum+(int)(random_value(c)%(escape?451:901))*scale/65536;
    int probe=escape?minimum:length;
    int32_t f[3],end[3];
    rabbit_axes(yaw,f);
    for(int k=0;k<3;k++)end[k]=s->position[k]+f[k]*probe/4096;
    SceneHit h;
    if(rabbit_trace(c,s->position,end,&h)){
        int dist=(int)((int64_t)probe*h.fraction/65536);
        if(dist<minimum && h.normal[1]<11469){
            if(!along)return 0;
            int32_t v[3]={-h.normal[2]*5*a->radius/16384,0,h.normal[0]*5*a->radius/16384};
            for(int k=0;k<3;k++)end[k]=s->position[k]+v[k];
            if(!ny_clear_path(c,s->position,end))return 0;
            ny_face(s,v);s->last_sound=5*a->radius;
            return 1;
        }
        if(!escape)length=dist;
    }
    s->yaw=yaw&32767;s->last_sound=escape?length:length-4*a->radius;
    return s->last_sound>0;
}
static void rabbit_wander(Campaign *c,const ActorDef *a,ActorState *s){
    int32_t v[3]={a->position[0]-s->position[0],0,a->position[2]-s->position[2]};
    if(s->health){
        v[0]=(int16_t)((uint32_t)s->health>>16)-s->position[0];
        v[2]=(int16_t)s->health-s->position[2];
    }
    s->phase=NY_MOVE;s->timer=c->ticks;s->touched=0;
    if(a->data[12] && (int64_t)v[0]*v[0]+(int64_t)v[2]*v[2]>a->data[8]*a->data[8]){
        ny_face(s,v);
        if(rabbit_route(c,a,s,s->yaw,0,1))return;
    }
    unsigned pick=random_value(c)%10;
    int yaw=pick<3?8192:pick<6?0:(int)(random_value(c)&32767);
    if(rabbit_route(c,a,s,yaw,0,0) || rabbit_route(c,a,s,yaw+16384,0,1))return;
    s->touched=c->ticks+360+random_value(c)%361;
    rabbit_pause(c,s,0);
}
static void wild_flee(Campaign *c,ActorState *s,const int32_t threat[3]){
    const ActorDef *a=c->map->actors+(s-c->states);
    int32_t away[3];ny_delta(threat,s->position,away);ny_face(s,away);
    int heading=s->yaw;
    for(int attempt=0;attempt<2;attempt++){
        int yaw=heading+(int)(random_value(c)%16383)-8191;
        if(rabbit_route(c,a,s,yaw,1,1)){
            s->phase=NY_FLEE;s->timer=c->ticks;
            return;
        }
    }
    rabbit_pause(c,s,1);
}
/* Integrate the 360 UU/s leap at 20 Hz. Use the difference between
 * successive heights to avoid drift and preserve a mid-jump save. */
static int rabbit_height(int ticks,int scale){
    return (int)((int64_t)scale*ticks*(43200-950*ticks)/(7200LL*65536));
}
static void rabbit_air(Campaign *c,const ActorDef *a,ActorState *s){
    int age=c->ticks-s->timer,scale=c->map->unit_scale_q16;
    /* Cap the fall speed on deep drops and keep the height calculation bounded. */
    if(age>180)age=180;
    int dy=rabbit_height(age+3,scale)-rabbit_height(age,scale);
    int32_t f[3],at[3],box[3]={a->radius,a->height-2,a->radius};
    rabbit_axes(s->yaw,f);
    int stride=a->data[9]/20;
    for(int k=0;k<3;k++)at[k]=s->position[k]+f[k]*stride/4096;
    if(s->last_sound<=0 || !ny_clear_path(c,s->position,at) || !ny_body_open(c,at,box)){
        /* Several authored placements start with the feet just below the
         * floor. Rise clear before testing forward travel again. */
        at[0]=s->position[0];at[2]=s->position[2];
        if(dy<=0)s->last_sound=0;
    }else s->last_sound-=stride;
    int32_t end[3]={at[0],at[1]+dy+(dy>0?a->height:-a->height),at[2]};
    SceneHit h;
    if(rabbit_trace(c,at,end,&h)){
        if(dy<=0){
            at[1]=h.position[1]+a->height;
            s->phase=RB_LAND;s->timer=c->ticks;
        }else s->timer=c->ticks-21; /* start descending on the next step */
    }else at[1]+=dy;
    if(ny_body_open(c,at,box))memcpy(s->position,at,sizeof(at));
    else if(dy<=0){s->phase=RB_LAND;s->timer=c->ticks;s->last_sound=0;}
}
static int rabbit_overlap(const ActorState *s,const int32_t *p,int r,int h){
    int x=s->position[0]-p[0],z=s->position[2]-p[2];
    return abs(x)<r && abs(z)<r && abs(s->position[1]-p[1])<h && x*x+z*z<r*r;
}
static void rabbit_landing(Campaign *c,const Player *p){
    int32_t pos[3];
    for(int k=0;k<3;k++)pos[k]=p->position[k]/65536;
    int feet=pos[1]-39*p->scale/65536;
    for(unsigned n=0;n<c->tick_actor_count;n++){
        unsigned i=c->tick_actors[n];
        const ActorDef *a=c->map->actors+i;
        ActorState *s=c->states+i;
        if(a->type!=ACTOR_RABBIT || !s->enabled || s->used)continue;
        if(feet>=s->position[1]-a->height-2 && feet<=s->position[1]+a->height+2 &&
           rabbit_overlap(s,pos,a->radius+17*p->scale/65536,a->height+39*p->scale/65536+3) &&
           ny_clear_path(c,pos,s->position))
            damage_from(c,i,10,s->position,pos,OTHER_DAMAGE,0);
    }
}
static void wild_rabbit(Campaign *c,unsigned i,const int32_t *target,int d){
    ActorState *s=c->states+i;
    const ActorDef *a=c->map->actors+i;
    int scale=c->map->unit_scale_q16;
    int alive=1,alert=rabbit_evading(s->phase);
    if(!alert){
        if(rabbit_overlap(s,target,a->radius+17*scale/65536,a->height+39*scale/65536) &&
           ny_clear_path(c,s->position,target)){
            s->touched=1;wild_flee(c,s,target);
        }else for(unsigned n=0;n<c->monster_blockers;n++){
            unsigned slot=c->blockers[n];
            const ActorDef *other=c->map->actors+slot;
            const ActorState *b=c->states+slot;
            if((!ny_pawn(other->type) && other->type!=ACTOR_SKAARJ) ||
               !b->enabled || b->used || b->health<=0)continue;
            if(!rabbit_overlap(s,b->position,a->radius+other->radius,a->height+other->height) ||
               !ny_clear_path(c,s->position,b->position))continue;
            s->touched=slot+2;wild_flee(c,s,b->position);
            break;
        }
        alert=rabbit_evading(s->phase);
    }
    if(s->phase==NY_FLEE){rabbit_air(c,a,s);return;}
    unsigned age=c->ticks-s->timer;
    if(s->phase==RB_LAND && age<8)return;
    if(alert && s->touched>=2 && s->touched-2<c->map->actor_count){
        const ActorState *threat=c->states+s->touched-2;
        int32_t v[3];
        target=threat->position;d=ny_delta(s->position,target,v);
        alive=threat->enabled && !threat->used && threat->health>0;
    }
    int sight=1000*scale/65536;
    int visible=alive && d<sight*sight && ny_clear_path(c,s->position,target);
    if(alert && !visible){rabbit_settle(s);return;}
    if(s->phase==RB_LAND){s->phase=RB_RUN;s->timer=c->ticks;}
    if(s->phase==NY_IDLE){
        if(!visible)return;
        rabbit_wander(c,a,s);return;
    }
    if(s->phase==NY_MOVE || s->phase==RB_RUN){
        if(!alert && age<12)return;
        int32_t f[3],at[3];
        rabbit_axes(s->yaw,f);
        unsigned rate=alert?20:50;
        unsigned fraction=(age/3)%rate;
        int stride=(fraction+1)*a->data[9]/rate-fraction*a->data[9]/rate;
        if(stride>s->last_sound)stride=s->last_sound;
        for(int k=0;k<3;k++)at[k]=s->position[k]+f[k]*stride/4096;
        if(stride>0 && !wild_water(c,at) && ny_step(c,a,s,f,4096,stride)){
            s->last_sound-=stride;
            if(s->last_sound>0)return;
        }
        if(!alert)s->touched=c->ticks+360+random_value(c)%361;
        rabbit_pause(c,s,alert);return;
    }
    if(age<(unsigned)s->last_sound)return;
    if(alert)wild_flee(c,s,target);
    else if(c->ticks<s->touched)rabbit_pause(c,s,0);
    else if(visible)rabbit_wander(c,a,s);
    else rabbit_settle(s);
}
#endif
