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
#include "flock.h"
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
#include "rabbit.h"
static void ny_living(Campaign *c,unsigned i,Player *p){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(!s->enabled || s->used || s->phase==NY_DORMANT)return;
    if(a->type==ACTOR_FLYING_BODY){ny_body(c,s);return;}
    if((c->ticks+i)%(a->type==ACTOR_RABBIT?3:6))return;
    int32_t target[3],v[3];
    for(int j=0;j<3;j++)target[j]=p->position[j]/65536;
    int d=ny_delta(s->position,target,v);
    if(!a->data[7] && d>4200*4200 && s->phase!=NY_DEAD && s->phase!=NY_FLEE)return;
    if(a->type==ACTOR_BIRD)wild_bird(c,i);
    else wild_rabbit(c,i,target,d);
}
#endif
