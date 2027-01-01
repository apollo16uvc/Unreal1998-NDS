#ifndef NY_FLOCK_H
#define NY_FLOCK_H
/* BiterFishSchool, BiterFish, HorseFlySwarm and HorseFly. Each MoveTo
 * retains its destination until arrival or obstruction. Random choices
 * stay local to the individual, independent of the combat RNG. */
static unsigned flock_roll(FlockRoute *r,unsigned range){
    r->seed=r->seed*1664525u+1013904223u;
    return ((r->seed>>16)*range)>>16;
}
static void flock_vector(int32_t *out,const int32_t *v,int length){
    int d=(int)sqrt((double)v[0]*v[0]+(double)v[1]*v[1]+(double)v[2]*v[2]);
    for(int k=0;k<3;k++)out[k]=d?v[k]*length/d:0;
}
static void flock_offset(FlockRoute *r,const int32_t *at,int radius){
    int32_t v[3];
    for(int k=0;k<3;k++)v[k]=(int)flock_roll(r,2049)-1024;
    flock_vector(r->goal,v,radius);
    for(int k=0;k<3;k++)r->goal[k]+=at[k];
}
static int flock_arrive(Campaign *c,ActorState *s,FlockRoute *r,int speed,int accel,int wet){
    int32_t v[3];
    int d2=ny_delta(s->position,r->goal,v);
    r->speed+=accel/20;
    if(r->speed>speed)r->speed=speed;
    int step=(r->speed+10)/20;
    if(d2<=4 || !wild_step(c,s,r->goal,step,wet) || d2<=step*step){
        r->speed=0;r->active=0;
        return 1;
    }
    return 0;
}
static void wild_kill_fish(Campaign *c,ActorState *s){
    ActorState *leader=c->states+s->last_sound;
    unsigned count=c->map->actors[s->last_sound].data[7];
    leader->health|=1u<<s->touched;
    if((unsigned)leader->health==((1u<<count)-1))leader->used=1;
    s->used=1;s->phase=NY_DEAD;s->timer=c->ticks;
    if(s->health < -20){
        CampaignDebris *blood=new_debris(c,s->last_sound);
        if(blood){
            *blood=(CampaignDebris){.kind=4,.mesh=13,.texture=5,.life=12,.size=38,.owner=s->last_sound};
            for(int k=0;k<3;k++)blood->position[k]=s->position[k]*65536;
        }
        s->enabled=0;
    }
}
static void fish_float(Campaign *c,ActorState *s,const int32_t *target){
    unsigned age=c->ticks-s->timer;
    int32_t delta[3];
    if(age>=960 && (age-960)%240<3 &&
       (ny_delta(s->position,target,delta)>2141*2141 || !ny_clear_path(c,target,s->position))){
        s->enabled=0;return;
    }
    if(age%6>=3)return;
    int32_t next[3]={s->position[0],s->position[1]+(wild_water(c,s->position)?2:-14),s->position[2]};
    if(ny_clear_path(c,s->position,next))s->position[1]=next[1];
}
static void fish_flop(Campaign *c,ActorState *s,FlockRoute *r){
    if(s->phase!=NY_DROP){
        s->phase=NY_DROP;s->timer=0;
        r->wait=0;r->active=0;r->speed=0;r->vertical=0;
    }
    if(c->ticks<r->wait)return;
    if(r->wait){
        if(++s->timer>25+flock_roll(r,20)){wild_kill_fish(c,s);return;}
        s->yaw=flock_roll(r,32768);
        r->speed=flock_roll(r,172);r->vertical=51+flock_roll(r,138);
        r->wait=0;
    }
    int32_t f[3],right[3],up[3];
    SceneCamera face={.yaw=s->yaw};
    scene_axes(&face,f,right,up);
    int32_t next[3];
    for(int k=0;k<3;k++)next[k]=s->position[k]+f[k]*r->speed/(4096*20);
    if(r->vertical>-800)r->vertical-=41;
    next[1]+=r->vertical/20;
    SceneHit ground;
    if(scene_trace(&c->map->scene,s->position,next,&ground)){
        r->speed=0;
        if(ground.normal[1]<10000){r->vertical=-41;return;}
        memcpy(next,ground.position,sizeof(next));next[1]+=5;
        r->wait=c->ticks+(s->timer?18+flock_roll(r,18*s->timer):12+flock_roll(r,60));
    }
    memcpy(s->position,next,sizeof(next));
}
static void flock_lead(Campaign *c,ActorState *s,FlockRoute *r,const int32_t *target,int hunt,int fish){
    if(s->phase!=(hunt?NY_HUNT:NY_MOVE)){
        r->active=0;r->wait=0;r->speed=0;
        s->phase=hunt?NY_HUNT:NY_MOVE;
    }
    if(c->ticks<r->wait)return;
    if(hunt)memcpy(r->goal,target,sizeof(r->goal));
    else if(!r->active){
        flock_offset(r,s->position,856);
        r->goal[1]=(r->goal[1]+s->position[1])/2-(fish?107:0);
        if(fish){
            SceneHit hit;
            if(scene_trace(&c->map->scene,s->position,r->goal,&hit) && hit.fraction<5200)
                for(int k=0;k<3;k++)r->goal[k]=2*s->position[k]-r->goal[k];
        }
    }
    r->active=1;
    if(flock_arrive(c,s,r,fish?685:171,fish?3426:856,fish)){
        if(fish)r->wait=c->ticks+(flock_roll(r,10)?30+flock_roll(r,121):300+flock_roll(r,361));
        else if(hunt)r->wait=c->ticks+flock_roll(r,121);
    }
}
static void ny_school(Campaign *c,unsigned i,Player *p){
    const ActorDef *a=c->map->actors+i;
    ActorState *leader=c->states+i;
    if(!leader->enabled || (c->ticks+i)%3 || (leader->used && !leader->timer))return;
    int fish=a->type==ACTOR_SCHOOL;
    ActorState *group=c->states+c->map->actor_count+a->data[11];
    FlockRoute *routes=c->flock+a->data[11],*lead=routes+c->flock_count;
    if(!lead->seed)lead->seed=721*i+1;
    int32_t target[3],delta[3];
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int near=ny_delta(leader->position,target,delta);
    int sight=fish?2141:1713;
    int seen=!leader->used && p->health>0 && near<sight*sight && ny_clear_path(c,leader->position,target);
    if(seen)leader->timer=c->ticks;
    else if(!leader->timer && !leader->used)return;
    int stasis=fish && !seen && c->ticks-leader->timer>=300;
    int hunt=seen && (fish?!a->data[10] && c->in_water:!c->in_water);
    if(!leader->used && (seen || !fish))flock_lead(c,leader,lead,target,hunt,fish);
    else leader->phase=NY_IDLE;
    int spawned=0,live=0;
    for(int j=0;j<a->data[7];j++){
        ActorState *s=group+j;
        FlockRoute *r=routes+j;
        if(leader->health&(1u<<j)){
            if(s->enabled)fish_float(c,s,target);
            live+=s->enabled;
            continue;
        }
        if(!s->enabled){
            if(!seen || (fish && (spawned==3 || (c->ticks+i)%6)))continue;
            spawned++;
            *s=(ActorState){.enabled=1,.health=5,.last_sound=i,.touched=j};
            *r=(FlockRoute){.seed=lead->seed+i*721u+j*12539u};
            r->skin=a->data[12]>5?(int)flock_roll(r,6):a->data[12];
            r->rate=70+flock_roll(r,100);
            r->cycle=flock_roll(r,1600);
            memcpy(s->position,leader->position,sizeof(s->position));
            flock_offset(r,leader->position,fish?43:16);
            wild_step(c,s,r->goal,fish?43:16,fish);
        }
        if(stasis && (near>2*sight*sight || ny_delta(s->position,target,delta)>sight*sight ||
                      !ny_clear_path(c,s->position,target))){
            s->enabled=0;continue;
        }
        live++;
        /* Preserve the animation phase when a new swim leg changes speed. */
        if(fish)r->cycle=(r->cycle+3*r->rate)%1600;
        if(fish && !wild_water(c,s->position)){fish_flop(c,s,r);continue;}
        if(fish && s->phase==NY_DROP){
            s->phase=NY_MOVE;s->timer=0;r->wait=0;r->active=0;r->speed=0;
            position_cue(c,CUE_WATER_IN,0,s->position);
            spawn_fx(c,FX_RING,28,64,s->position);
        }
        int dist=ny_delta(s->position,target,delta);
        int contact=hunt && fish && dist<50*50 && abs(delta[1])<=39 &&
            delta[0]*delta[0]+delta[2]*delta[2]<=22*22 && ny_clear_path(c,s->position,target);
        if(contact && s->phase!=NY_MELEE)enemy_hit(c,p,2,c->skill);
        s->phase=contact?NY_MELEE:NY_MOVE;
        if(c->ticks<r->wait)continue;
        if(!r->active || (r->chase && !hunt)){
            r->active=1;r->chase=fish && hunt && flock_roll(r,2);
            if(fish){
                r->rate=70+flock_roll(r,100);
                int32_t outward[3];
                ny_delta(leader->position,s->position,delta);
                flock_vector(outward,delta,a->data[8]/2);
                flock_offset(r,leader->position,a->data[8]/2);
                for(int k=0;k<3;k++)r->goal[k]+=outward[k];
            }else{
                if(!ny_clear_path(c,s->position,leader->position))
                    memcpy(s->position,leader->position,sizeof(s->position));
                flock_offset(r,leader->position,a->data[8]);
                r->goal[1]+=a->data[8]*3/10;
            }
        }
        if(r->chase)memcpy(r->goal,target,sizeof(r->goal));
        if(flock_arrive(c,s,r,a->data[9],fish?600:856,r->chase?-1:fish)){
            if(fish)r->wait=c->ticks+flock_roll(r,!hunt && flock_roll(r,4)?199:43);
            else if(!seen && a->data[10] && !flock_roll(r,10)){s->enabled=0;live--;}
        }
    }
    if(!live && !seen){leader->timer=0;leader->phase=NY_IDLE;lead->active=0;}
}
#endif
