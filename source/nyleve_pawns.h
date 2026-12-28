#ifndef NYLEVE_PAWNS_H
#define NYLEVE_PAWNS_H
/* Reuse the campaign states and projectile pool so save slots and the
 * renderer both observe the same pose, target, shot and death times. */
static void ny_voice(Campaign *c,unsigned type,unsigned cue,const int32_t *p){
    position_cue(c,CUE_NY,(type-ACTOR_BRUTE)*4+cue,p);
}
static int ny_clear_path(Campaign *c,const int32_t *a,const int32_t *b){
    SceneHit h;unsigned door;
    return !scene_trace(&c->map->scene,a,b,&h) && !movers_trace(&c->movers,a,b,&h,&door);
}
static void ny_launch(Campaign *c,const ActorState *a,int brute,const int32_t *delta,int distance){
    /* Six slots always remain available to the player. */
    for(unsigned i=6;i<12;i++){
        CampaignProjectile *p=c->projectiles+i;
        if(p->life)continue;
        *p=(CampaignProjectile){.life=240,.damage=brute?30:12,.charged=brute?NY_ROCKET:NY_STING};
        for(int k=0;k<3;k++){
            p->position[k]=a->position[k]*65536;
            p->velocity[k]=(int32_t)((int64_t)delta[k]*c->map->unit_scale_q16*
                (brute?700:800)/(distance*60));
        }
        break;
    }
}
static void ny_move(Campaign *c,const ActorDef *a,ActorState *s,const int32_t *delta,int distance){
    int flying=a->type==ACTOR_MANTA;
    int speed=flying?400:s->phase==NY_PATROL?65:130;
    int stride=(int)((int64_t)speed*c->map->unit_scale_q16/(65536*20));
    int32_t at[3],box[3]={a->radius,a->height-2,a->radius};
    for(int k=0;k<3;k++)at[k]=s->position[k]+((k==1 && !flying)?0:delta[k]*stride/distance);
    if(!flying){
        int32_t below[3]={at[0],at[1]-a->height-25,at[2]};
        SceneHit ground;
        if(!scene_trace(&c->map->scene,at,below,&ground) || ground.normal[1]<10000)return;
        at[1]=ground.position[1]+a->height+1;
    }
    if(!scene_box_open(&c->map->scene,at,box) || !movers_open(&c->movers,at,box))return;
    for(unsigned j=0;j<c->blocker_count;j++){
        unsigned slot=c->blockers[j];
        const ActorState *b=c->states+slot;
        const ActorDef *ob=c->map->actors+slot;
        if(b==s || !b->enabled || b->used || (ob->type!=ACTOR_BLOCK_ALL && b->health<=0))continue;
        int dx=at[0]-b->position[0],dz=at[2]-b->position[2],r=a->radius+ob->radius;
        if(abs(at[1]-b->position[1])<a->height+ob->height && dx*dx+dz*dz<r*r)return;
    }
    memcpy(s->position,at,sizeof(at));
}
#include "nyleve_orders.h"
static void ny_think(Campaign *c,unsigned slot,Player *player,const SceneCamera *camera){
    const ActorDef *a=c->map->actors+slot;
    ActorState *s=c->states+slot;
    if(!s->enabled || player->health<=0)return;
    if(s->phase==NY_SPAWNING){ny_spawn(c,a,s,camera);return;}
    if(s->used)return;
    if(s->health<=0){
        if(a->type==ACTOR_TENTACLE && s->phase==NY_DEAD && c->ticks-s->timer>=34){
            int32_t below[3]={s->position[0],s->position[1]-14,s->position[2]};
            SceneHit h;
            if(scene_trace(&c->map->scene,s->position,below,&h)){
                s->position[1]=h.position[1]+4;s->phase=NY_DROP;
            }else if(c->ticks-s->timer<250)s->position[1]-=14;
        }
        return;
    }
    if(s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT){
        if(!((c->ticks+slot)%3))ny_route(c,a,s);
        return;
    }
    int attack=s->phase==NY_WINDUP || s->phase==NY_MELEE;
    if((s->phase==NY_ATTACK || s->phase==NY_RECOVER) && c->ticks-s->timer<36)return;
    if(!attack && (c->ticks+slot)%(s->phase==NY_IDLE?12:3))return;
    int32_t target[3],v[3];
    for(int k=0;k<3;k++)target[k]=player->position[k]/65536;
    int d2=ny_delta(s->position,target,v);
    int brute=a->type==ACTOR_BRUTE,manta=a->type==ACTOR_MANTA;
    int range=a->data[3],aware=s->last_sound<=-2;
    if(aware)range+=range/2;
    int seen=d2>0 && d2<=range*range;
    if(seen && !aware && (brute || manta) && d2>180*180){
        SceneCamera face={.yaw=s->yaw};
        int32_t f[3],r[3],u[3];
        scene_axes(&face,f,r,u);
        seen=v[0]*f[0]+v[2]*f[2]>=0;
    }
    if(seen && !attack)seen=ny_clear_path(c,s->position,target);
    if(!seen){
        if(s->phase==NY_PATROL || s->phase==NY_PAUSE){ny_route(c,a,s);return;}
        if(brute && aware){
            if(s->phase!=NY_HUNT){
                s->phase=NY_HUNT;s->timer=c->ticks+240;s->last_sound=-2;
            }
            if(c->ticks<s->timer){
                if(s->last_sound==-2 || !((c->ticks+slot)%45)){
                    int point=ny_waypoint(c,s,target);
                    s->last_sound=point<0?-3:-4-point;
                }
                if(s->last_sound<=-4){
                    int point=-4-s->last_sound;
                    int d=ny_delta(s->position,c->states[point].position,v);
                    if(d>40*40){ny_face(s,v);ny_move(c,a,s,v,(int)sqrt((double)d));}
                }
                return;
            }
        }
        s->phase=NY_IDLE;return;
    }
    int distance=(int)sqrt((double)d2);
    if(a->type==ACTOR_NALI){
        if(distance<300 && s->phase==NY_IDLE){
            ny_voice(c,a->type,0,s->position);s->phase=NY_ATTACK;s->timer=c->ticks;
        }else if(distance>350)s->phase=NY_IDLE;
        return;
    }
    if(!aware)ny_alert(c,slot);
    ny_face(s,v);
    int reach=(manta?103:60)+a->radius+15;
    int melee=distance<=reach;
    if(attack){
        int close=s->phase==NY_MELEE;
        unsigned delay=close?(brute?20:22):brute?18:1;
        if(c->ticks-s->timer<delay)return;
        if(ny_clear_path(c,s->position,target)){
            if(close && distance<=reach+12)campaign_damage(c,player,manta?20:brute?14:30);
            if(!close && !manta)ny_launch(c,s,brute,v,distance);
            ny_voice(c,a->type,3,s->position);
        }
        s->phase=close?NY_RECOVER:NY_ATTACK;
        unsigned interval=brute && a->data[15]==NY_ORDER?a->data[10]:60;
        unsigned refire=brute && a->data[15]==NY_ORDER?a->data[11]:manta?50:70;
        s->touched=c->ticks+((random_value(c)%100<refire)?interval:interval+45)-3*c->skill;
        return;
    }
    if(c->ticks>=s->touched && (melee || !manta)){
        s->phase=melee?NY_MELEE:NY_WINDUP;s->timer=c->ticks;return;
    }
    if(manta && s->phase==NY_RECOVER){s->phase=NY_DODGE;s->timer=c->ticks;}
    if(manta && s->phase==NY_DODGE && c->ticks-s->timer<21){
        int dx=v[0];v[0]=v[2];v[2]=-dx;
        ny_move(c,a,s,v,distance);return;
    }
    s->phase=NY_MOVE;
    if(!melee && (brute || manta))ny_move(c,a,s,v,distance);
}
static void ny_enemy_shot(Campaign *c,Player *p,CampaignProjectile *shot,
                          const int32_t *from,const int32_t *to){
    int rocket=shot->charged==NY_ROCKET,hit=0;
    int32_t target[3];
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int dx=to[0]-target[0],dz=to[2]-target[2];
    if(abs(to[1]-target[1])<=35 && dx*dx+dz*dz<=18*18)hit=1;
    int clear=ny_clear_path(c,from,to);
    if(!clear || hit){
        if(clear && hit)campaign_damage(c,p,shot->damage);
        shot->life=0;
        spawn_fx(c,rocket?ACTOR_EXPLOSION:FX_BLAST_CHILD,rocket?42:24,rocket?180:90,from);
        position_cue(c,CUE_NY,rocket?16:17,from);
    }else{
        for(int j=0;j<3;j++)shot->position[j]+=shot->velocity[j];
    }
}
#endif
