#ifndef NY_WILDLIFE_H
#define NY_WILDLIFE_H
/* Coordinates in NyLeve's packed units. The flock leader keeps the
 * casualty mask in health. Individual fish and flies reform on load. */
static int wild_water(Campaign *c,const int32_t at[3]){
    unsigned z=campaign_zone(&c->map->scene,at);
    return z<64 && ((c->water_zones>>z)&1);
}
static int wild_step(Campaign *c,ActorState *s,const int32_t goal[3],int step,int wet){
    int32_t v[3],at[3];
    int d=(int)sqrt((double)ny_delta(s->position,goal,v));
    if(!d)return 1;
    ny_face(s,v);
    if(step>d)step=d;
    for(int k=0;k<3;k++)at[k]=s->position[k]+v[k]*step/d;
    if((wet>=0 && wild_water(c,at)!=wet) || !ny_clear_path(c,s->position,at))return 0;
    memcpy(s->position,at,sizeof(at));
    return 1;
}
/* Stable per-destination offsets, independent of the combat RNG. */
static void wild_offset(int32_t goal[3],const int32_t center[3],int radius,unsigned seed){
    for(int k=0;k<3;k++){
        seed=seed*1664525u+1013904223u;
        goal[k]=center[k]+((int)(seed>>16)-32768)*radius/32768;
    }
}
/* Bird1.Meander chooses FRand()*CircleRadius along a unit vector.
 * Keep a destination stable across ticks without advancing combat RNG. */
static void wild_radial(int32_t goal[3],const int32_t center[3],int radius,unsigned seed){
    int32_t dir[3],zero[3]={0};
    wild_offset(dir,zero,1024,seed);
    int len=(int)sqrt((double)(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]));
    if(!len)len=1;
    int distance=(int)((seed*2654435761u)>>16)*radius/65536;
    for(int k=0;k<3;k++)goal[k]=center[k]+dir[k]*distance/len;
}
static void wild_kill_fish(Campaign *c,ActorState *s){
    ActorState *leader=c->states+s->last_sound;
    unsigned count=c->map->actors[s->last_sound].data[7];
    leader->health|=1u<<s->touched;
    if((unsigned)leader->health==((1u<<count)-1))leader->used=1;
    s->used=1;
}
static void wild_flop(Campaign *c,ActorState *s){
    if(s->phase!=NY_DROP){s->phase=NY_DROP;s->timer=c->ticks;s->yaw=0;}
    /* Transient fish use yaw for orientation, timer for stranding time. */
    unsigned age=c->ticks-s->timer;
    if(age>1800){wild_kill_fish(c,s);return;}
    unsigned period=24+age/24,t=age%period;
    int32_t at[3];memcpy(at,s->position,sizeof(at));
    if(t<18){
        s->yaw=(int)((s->touched*7919+c->ticks/period*12983)&32767);
        SceneCamera face={.yaw=s->yaw};
        int32_t f[3],r[3],u[3];scene_axes(&face,f,r,u);
        at[0]+=f[0]/300;at[2]+=f[2]/300;
    }
    at[1]+=t<6?13:t<12?4:-16;
    SceneHit h;
    if(scene_trace(&c->map->scene,s->position,at,&h)){
        if(h.normal[1]<10000)return;
        memcpy(at,h.position,sizeof(at));at[1]+=5;
    }
    memcpy(s->position,at,sizeof(at));
    if(wild_water(c,at)){s->phase=NY_MOVE;s->timer=0;position_cue(c,CUE_WATER_IN,0,at);}
}
static void ny_school(Campaign *c,unsigned i,Player *p){
    const ActorDef *a=c->map->actors+i;
    ActorState *leader=c->states+i;
    if(!leader->enabled || leader->used || (c->ticks+i)%6)return;
    int fish=a->type==ACTOR_SCHOOL;
    ActorState *group=c->states+c->map->actor_count+a->data[11];
    int32_t target[3],delta[3],goal[3];
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int near=ny_delta(leader->position,target,delta);
    int sight=fish?2141:1713;
    int seen=p->health>0 && near<sight*sight && ny_clear_path(c,leader->position,target);
    if(seen)leader->timer=c->ticks;
    else if(!leader->timer || c->ticks-leader->timer>=300){
        if(leader->timer){
            memset(group,0,a->data[7]*sizeof(*group));
            leader->timer=0;leader->phase=NY_IDLE;
        }
        return;
    }
    int hunt=seen && !a->data[10] && !!c->in_water==fish;
    leader->phase=hunt?NY_HUNT:NY_MOVE;
    if(hunt){
        if(near>40*40)wild_step(c,leader,target,fish?68:17,fish);
    }else if(seen || !fish){
        /* PC schools wander from their current location. Reverse a
         * blocked heading instead of snapping back toward the spawn. */
        const int32_t *from=leader->position;
        wild_radial(goal,from,856,(c->ticks/150+i)*3911);
        goal[1]=(goal[1]+from[1])/2-(fish?107:0);
        if(!wild_step(c,leader,goal,fish?68:17,fish)){
            for(int k=0;k<3;k++)goal[k]=2*from[k]-goal[k];
            wild_step(c,leader,goal,fish?68:17,fish);
        }
    }
    int spawned=0;
    for(int j=0;j<a->data[7];j++){
        if(leader->health&(1u<<j))continue;
        ActorState *s=group+j;
        unsigned seed=(i*721u+j*12539u);
        if(!s->enabled){
            if(!seen || (fish && spawned==3))continue;
            spawned++;
            *s=(ActorState){.enabled=1,.health=5,.last_sound=i,.touched=j,.yaw=seed&32767};
            memcpy(s->position,leader->position,sizeof(s->position));
            wild_offset(goal,leader->position,fish?42:16,seed);
            wild_step(c,s,goal,fish?42:16,fish);
        }
        if(fish && !wild_water(c,s->position)){wild_flop(c,s);continue;}
        if(fish && s->phase==NY_DROP){s->phase=NY_MOVE;s->timer=0;}
        int dist=ny_delta(s->position,target,delta);
        int contact=hunt && fish && dist<50*50 && abs(delta[1])<=39 &&
            delta[0]*delta[0]+delta[2]*delta[2]<=22*22 && ny_clear_path(c,s->position,target);
        if(contact && s->phase!=NY_MELEE)enemy_hit(c,p,2,c->skill);
        s->phase=contact?NY_MELEE:NY_MOVE;
        if(!fish && !ny_clear_path(c,s->position,leader->position))
            memcpy(s->position,leader->position,sizeof(s->position));
        unsigned epoch=c->ticks/42;
        int pursue=fish && hunt && !contact && ((seed+epoch)&1);
        if(pursue){
            memcpy(goal,target,sizeof(goal));
        }else{
            wild_offset(goal,leader->position,fish?a->data[8]/2:a->data[8],seed+epoch*17231);
            if(!fish)goal[1]+=a->data[8]*3/10;
        }
        /* Only a chasing member can breach the surface. The school
         * controller itself must always remain submerged. */
        if(!wild_step(c,s,goal,a->data[9]/10,pursue?-1:fish))
            wild_step(c,s,leader->position,a->data[9]/10,fish);
    }
}
static void wild_bird(Campaign *c,unsigned i){
    ActorState *s=c->states+i;
    const ActorDef *a=c->map->actors+i;
    int32_t goal[3],delta[3];
    if(s->phase==NY_DEAD || s->phase==NY_RECOVER){
        unsigned age=c->ticks-s->timer;
        if(s->phase==NY_RECOVER && age>=24){s->phase=NY_MOVE;s->timer=0;return;}
        memcpy(goal,s->position,sizeof(goal));
        goal[1]-=age>60?80:(int)age+4;
        SceneHit h;
        if(!scene_trace(&c->map->scene,s->position,goal,&h))s->position[1]=goal[1];
        else s->position[1]=h.position[1]+a->height;
        if(age>=600)s->used=1;
        return;
    }
    int step=a->data[9]/10;
    if(s->health<17)step=38;
    if(a->data[7] && s->last_sound!=-2){
        const int32_t *end=c->states[a->data[7]].position;
        if(ny_delta(s->position,end,delta)<86*86){s->used=1;return;}
        if(wild_step(c,s,end,s->health<17?step:step*2,0))return;
        s->last_sound=-2; /* Bird1.MoveToGoal abandons a blocked goal. */
        s->timer=0;
    }
    int32_t center[3]={a->position[0],a->position[1],a->position[2]};
    if(a->data[10] && s->health==17){
        /* PC Circle advances in sixty-degree segments. */
        static const int16_t hex[6][2]={{-887,-512},{-887,512},{0,1024},{887,512},{887,-512},{0,-1024}};
        unsigned n=s->touched%6;
        goal[0]=center[0]+hex[n][0]*a->data[8]/1024;
        goal[2]=center[2]+hex[n][1]*a->data[8]/1024;
        goal[1]=center[1]+(int)((i+n*7)%26)-13;
    }else{
        if(!s->timer)s->timer=c->ticks;
        wild_radial(goal,center,a->data[8],s->timer*379+i);
        if(abs(goal[1]-center[1])>171)goal[1]=center[1];
    }
    if(ny_delta(s->position,goal,delta)<=step*step || !wild_step(c,s,goal,step,0)){
        s->touched=(s->touched+1)%6;s->timer=0;
    }
    s->phase=NY_MOVE;
}
static void wild_flee(Campaign *c,ActorState *s,const int32_t threat[3]){
    int32_t away[3];ny_delta(threat,s->position,away);ny_face(s,away);
    /* Evade picks a heading in the half-plane away from the threat.
     * Alternate the escape angle between jumps without changing aim RNG. */
    unsigned turn=((c->ticks*3911u+(unsigned)(s-c->states)*7919u)>>1)&8191;
    s->yaw=(s->yaw+(int)turn-4096)&32767;
    s->phase=NY_FLEE;s->timer=c->ticks+30+random_value(c)%61;
    s->last_sound=308; /* 360 Unreal units/sec upward */
}
static void wild_rabbit(Campaign *c,unsigned i,const int32_t *target,int d){
    ActorState *s=c->states+i;
    const ActorDef *a=c->map->actors+i;
    /* During Evade, touched stores 1 for the player or pawn slot+2.
     * A passing ScriptedPawn can startle the rabbit without the player. */
    int alive=1;
    if(s->phase==NY_FLEE && s->touched>=2 && s->touched-2<c->map->actor_count){
        const ActorState *threat=c->states+s->touched-2;
        int32_t v[3];
        target=threat->position;d=ny_delta(s->position,target,v);
        alive=threat->enabled && !threat->used && threat->health>0;
    }
    int visible=alive && d<856*856 && ny_clear_path(c,s->position,target);
    if(s->phase!=NY_FLEE){
        if(visible && d<40*40){
            s->touched=1;wild_flee(c,s,target);
        }else for(unsigned n=0;n<c->monster_blockers;n++){
            unsigned slot=c->blockers[n];
            const ActorDef *other=c->map->actors+slot;
            const ActorState *b=c->states+slot;
            if(!ny_pawn(other->type) || !b->enabled || b->used || b->health<=0)continue;
            int dx=b->position[0]-s->position[0],dz=b->position[2]-s->position[2];
            int reach=other->radius+a->radius;
            if(abs(dx)>=reach || abs(dz)>=reach || abs(b->position[1]-s->position[1])>=a->height+other->height ||
               dx*dx+dz*dz>=reach*reach || !ny_clear_path(c,s->position,b->position))continue;
            s->touched=slot+2;wild_flee(c,s,b->position);
            break;
        }
    }
    if(s->phase==NY_IDLE){
        if(!visible){s->touched=0;return;}
        if(s->touched && c->ticks<s->timer)return;
        s->touched=1;s->phase=NY_MOVE;s->timer=c->ticks+36+random_value(c)%121;
        unsigned pick=random_value(c);
        s->yaw=pick%10<3?8192:pick%10<6?16384:(int)(pick&32767);
    }
    int fleeing=s->phase==NY_FLEE;
    if((c->ticks>=s->timer || (fleeing && !visible)) && (!fleeing || !s->last_sound)){
        if(fleeing && visible)wild_flee(c,s,target);
        else{
            s->touched=1;s->phase=NY_IDLE;s->timer=c->ticks+360+random_value(c)%361;
            return;
        }
    }
    if(!fleeing){
        /* bStayClose only applies during grazing, never to escape jumps. */
        int32_t home[3]={a->position[0],a->position[1],a->position[2]},v[3];
        if(ny_delta(s->position,home,v)>a->data[8]*a->data[8])ny_face(s,v);
    }
    int step=fleeing?a->data[9]/10:a->data[9]/25;
    SceneCamera facing={.yaw=s->yaw};
    int32_t f[3],r[3],u[3],at[3];
    scene_axes(&facing,f,r,u);
    for(int k=0;k<3;k++)at[k]=s->position[k]+f[k]*step/4096;
    int32_t below[3]={at[0],at[1]-120,at[2]};
    at[1]+=18;
    SceneHit h;
    if(scene_trace(&c->map->scene,at,below,&h) && h.normal[1]>10000){
        int ground=h.position[1]+a->height;
        at[1]=ground;
        if(fleeing && s->last_sound){
            int y=s->position[1]+s->last_sound/10-4;
            if(y>ground){at[1]=y;s->last_sound-=81;}
            else s->last_sound=0;
        }
        if(!wild_water(c,at) && scene_open(&c->map->scene,at,6) && ny_clear_path(c,s->position,at)){
            memcpy(s->position,at,sizeof(at));return;
        }
    }
    s->yaw=(s->yaw+8192)&32767;
    if(fleeing)s->last_sound=0;
}
static void ny_living(Campaign *c,unsigned i,Player *p){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(!s->enabled || s->used || s->phase==NY_DORMANT)return;
    if(a->type==ACTOR_FLYING_BODY){ny_body(c,s);return;}
    if((c->ticks+i)%6)return;
    int32_t target[3],v[3];
    for(int j=0;j<3;j++)target[j]=p->position[j]/65536;
    int d=ny_delta(s->position,target,v);
    if(!a->data[7] && d>4200*4200 && s->phase!=NY_DEAD)return;
    if(a->type==ACTOR_BIRD)wild_bird(c,i);
    else wild_rabbit(c,i,target,d);
}
#endif
