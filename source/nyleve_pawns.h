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
static int ny_delta(const int32_t *from,const int32_t *to,int32_t *v);
static int cylinder_fraction(const ActorDef *,const ActorState *,const int32_t [3],const int32_t [3],unsigned *);
static int ny_rocket(Campaign *,const ActorState *,const int32_t *,const Player *,int);
static int ny_body_open(Campaign *c,const int32_t *at,const int32_t *box){
    return scene_box_open(&c->map->scene,at,box) && movers_open(&c->movers,at,box);
}
/* Movement proposals share the same scaled step height and body test,
 * including attacks and evasions. A pawn trapped by a moving collider
 * is allowed to separate from it but cannot move deeper into it. */
static int ny_step(Campaign *c,const ActorDef *a,ActorState *s,const int32_t *delta,int distance,int stride){
    if(distance<=0 || stride<=0)return 0;
    int flying=a->type==ACTOR_MANTA;
    int32_t at[3],box[3]={a->radius,a->height-2,a->radius};
    for(int k=0;k<3;k++)at[k]=s->position[k]+((k==1 && !flying)?0:delta[k]*stride/distance);
    int step=25*c->map->unit_scale_q16/65536;
    if(!flying){
        int32_t below[3]={at[0],at[1]-a->height-step-2,at[2]};
        SceneHit ground,moving;
        unsigned door;
        int found=scene_trace(&c->map->scene,at,below,&ground);
        if(movers_trace(&c->movers,at,below,&moving,&door) && (!found || moving.fraction<ground.fraction)){
            ground=moving;found=1;
        }
        if(!found || ground.normal[1]<10000)return 0;
        at[1]=ground.position[1]+a->height+1;
        if(abs(at[1]-s->position[1])>step+1)return 0;
    }
    if(!ny_body_open(c,at,box)){
        /* The leading edge of a wide pawn reaches a stair before its
         * centre trace does. Lift only enough to clear the riser. Bound
         * the lift from the supporting floor so a wall cannot be climbed. */
        if(flying)return 0;
        int low=at[1],high=low+step;
        if(high>s->position[1]+step)high=s->position[1]+step;
        int32_t raised[3]={s->position[0],high,s->position[2]};
        at[1]=high;
        if(high<=low || !ny_body_open(c,at,box) || !ny_body_open(c,raised,box))return 0;
        while(high-low>1){
            at[1]=(low+high)>>1;
            if(ny_body_open(c,at,box))high=at[1];else low=at[1];
        }
        at[1]=high;
    }
    if(!memcmp(s->position,at,sizeof(at)))return 0;
    for(unsigned j=0;j<c->monster_blockers;j++){
        unsigned slot=c->blockers[j];
        const ActorState *b=c->states+slot;
        const ActorDef *ob=c->map->actors+slot;
        if(b==s || !b->enabled || b->used || b->phase==LOOT_RELEASED ||
           ((ny_pawn(ob->type) || ob->type==ACTOR_SKAARJ) && b->health<=0))continue;
        int dx=at[0]-b->position[0],dz=at[2]-b->position[2],r=a->radius+ob->radius;
        if(abs(dx)>=r || abs(dz)>=r || abs(at[1]-b->position[1])>=a->height+ob->height)continue;
        int64_t x=s->position[0]-b->position[0],z=s->position[2]-b->position[2];
        int64_t d=(int64_t)dx*dx+(int64_t)dz*dz;
        if(d<(int64_t)r*r && d<=x*x+z*z)return 0;
    }
    memcpy(s->position,at,sizeof(at));
    return 1;
}
static int ny_move(Campaign *c,const ActorDef *a,ActorState *s,const int32_t *delta,int distance){
    int flying=a->type==ACTOR_MANTA;
    int speed=flying?400:s->phase==NY_PATROL?65:130;
    if(a->type==ACTOR_SKAARJ)speed=440;
    if(a->type==ACTOR_NALI)speed=300;
    if(flying){
        if(c->water_zones && ((c->water_zones>>campaign_zone(&c->map->scene,s->position))&1))speed=300;
        speed=speed*(60+13*c->skill)/100;
    }
    if(s->phase==NY_RUSH)speed=speed*(21+2*pawn_skill(c,a))/10;
    int stride=(int)((int64_t)speed*c->map->unit_scale_q16/(65536*20));
    return ny_step(c,a,s,delta,distance,stride);
}
#include "nyleve_orders.h"
#include "awareness.h"
#include "tactics.h"
#include "nali.h"
#include "brute.h"
#include "creatures.h"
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
    if(a->type==ACTOR_NALI){ny_nali(c,slot,player);return;}
    if(s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT){
        if(!((c->ticks+slot)%3))ny_route(c,a,s,player);
        return;
    }
    int phase=s->phase,brute=a->type==ACTOR_BRUTE,manta=a->type==ACTOR_MANTA;
    unsigned age=c->ticks-s->timer;
    /* Older saves used NY_RECOVER for the Manta breakaway. */
    if(manta && phase==NY_RECOVER && age<36)return;
    AttackClip clip=ny_attack(a->type,phase);
    int playing=clip.frames && age<attack_end(clip);
    int walking=phase>=NY_WALK_FIRE && phase<=NY_WALK_END;
    if(playing){
        if(walking){
            if((c->ticks+slot)%3 && age!=attack_notify(clip,clip.first) &&
               age!=attack_notify(clip,clip.second))return;
        }else if(manta){
            if((c->ticks+slot)%3)return;
            if(phase==NY_REBOUND || phase==NY_WHIP_REBOUND){
                EnemyMemory *m=ny_memory(c,slot);
                if(m)ny_manta_strike(c,slot,player,m->goal);
                return;
            }
        }else{
            unsigned event=phase==NY_GUT_SECOND?clip.second:clip.first;
            if((phase!=NY_LEFT && phase!=NY_GUT && phase!=NY_GUT_SECOND &&
                phase!=NY_PUNCH && phase!=NY_MELEE) || age<attack_notify(clip,event))return;
        }
    }else if(!clip.frames && (c->ticks+slot)%(phase==NY_IDLE?12:3))return;
    int32_t target[3],v[3];
    for(int k=0;k<3;k++)target[k]=player->position[k]/65536;
    int d2=ny_delta(s->position,target,v);
    int range=a->data[3],aware=s->last_sound<=-2;
    if(manta && !c->skill && !aware)return;
    if(aware && a->type!=ACTOR_TENTACLE)range+=range/2;
    int seen=d2>0 && d2<=range*range;
    if(seen && !aware && (brute || manta) && d2>180*180){
        SceneCamera face={.yaw=s->yaw};
        int32_t f[3],r[3],u[3];
        scene_axes(&face,f,r,u);
        seen=v[0]*f[0]+v[2]*f[2]>=0;
    }
    if(seen)seen=ny_clear_path(c,s->position,target);
    int distance=(int)sqrt((double)d2);
    int reach=a->radius+(manta?137:87)*c->map->unit_scale_q16/65536;
    int melee=distance<=reach && (a->type!=ACTOR_TENTACLE ||
              ((c->water_zones>>campaign_zone(&c->map->scene,s->position))&1));
    if(seen){
        if(!aware)ny_alert(c,slot);
        ny_remember(c,slot,target);
        ny_face(s,v);
    }
    if(playing){
        /* Advance even when a notify misses. Never repeat an event after
         * a restore or an occlusion, or reset the clip for a second shot. */
        if(walking){
            if(seen && !melee && !((c->ticks+slot)%3))ny_move(c,a,s,v,distance);
            if(phase==NY_WALK_FIRE && age>=attack_notify(clip,clip.first)){
                if(seen)ny_rocket(c,s,target,player,1);
                s->phase=NY_WALK_LEFT;
            }else if(phase==NY_WALK_LEFT && age>=attack_notify(clip,clip.second)){
                if(seen)ny_rocket(c,s,target,player,-1);
                s->phase=NY_WALK_END;
            }
        }else if(manta){
            if(seen)ny_manta_strike(c,slot,player,target);
        }else if(ny_melee_clip(phase)){
            if(seen && melee){
                enemy_hit(c,player,brute?14:30,pawn_skill(c,a));
                if(brute){ny_push(player,v,distance,140);ny_report(c,slot,target);}
                ny_voice(c,a->type,3,s->position);
            }
            s->phase=phase==NY_PUNCH?NY_PUNCH_END:NY_RECOVER;
        }else{
            if(seen)ny_rocket(c,s,target,player,phase==NY_LEFT?-1:0);
            s->phase=phase==NY_LEFT?NY_ATTACK:phase==NY_GUT?NY_GUT_SECOND:NY_GUT_END;
        }
        return;
    }
    if(clip.frames){
        unsigned interval=brute && a->data[15]==NY_ORDER?a->data[10]:60;
        unsigned refire=brute?(a->data[15]==NY_ORDER?a->data[11]:20):70;
        if(!pawn_skill(c,a))refire=refire*3/4;
        int repeat=seen && !manta && !ny_melee_clip(phase) && !melee && random_value(c)%100<refire;
        s->touched=c->ticks+(repeat?0:interval);
        s->phase=NY_MOVE;
        if(seen && manta){ny_sidestep(c,s);return;}
    }
    if(!seen){
        if(s->phase==NY_PATROL || s->phase==NY_PAUSE){ny_route(c,a,s,player);return;}
        if(aware && a->type==ACTOR_TENTACLE){ny_watch(c,slot);return;}
        if(aware){ny_search(c,slot);return;}
        s->phase=NY_IDLE;return;
    }
    if(manta && (s->phase==NY_RECOVER || s->phase==NY_DODGE))ny_sidestep(c,s);
    if((s->phase==NY_STEP_LEFT || s->phase==NY_STEP_RIGHT) &&
       c->ticks-s->timer<(manta?24u:30u)){
        ny_tactical(c,a,s,v,distance);return;
    }
    if(c->ticks>=s->touched && (melee || !manta)){
        s->timer=c->ticks;
        if(manta){
            s->phase=(random_value(c)&1)?NY_STING_RUN:NY_WHIP_RUN;
            ny_voice(c,a->type,3,s->position);
        }else if(melee)s->phase=brute && random_value(c)%100>=60?NY_PUNCH:NY_MELEE;
        else if(!brute){
            if(ny_spit(c,s,a,target))s->phase=NY_ATTACK;
            else {s->phase=NY_MOVE;s->touched=c->ticks+12;}
        }
        else if(distance*65536<=230*c->map->unit_scale_q16)s->phase=NY_GUT;
        else if(s->phase==NY_ADVANCE || s->phase==NY_RUSH)s->phase=NY_WALK_FIRE;
        else if(ny_rocket(c,s,target,player,1))s->phase=NY_LEFT;
        else ny_sidestep(c,s);
        return;
    }
    if((!melee && brute) || manta)ny_tactical(c,a,s,v,distance);
    else s->phase=NY_MOVE;
}
static void ny_enemy_shot(Campaign *c,Player *p,CampaignProjectile *shot,
                          const int32_t *from,const int32_t *to){
    if(shot->charged&NY_ROCKET){ny_rocket_tick(c,p,shot,from,to);return;}
    ny_sting_tick(c,p,shot,from,to);
}
#endif
