#ifndef NYLEVE_ORDERS_H
#define NYLEVE_ORDERS_H
#include "../prebuilt/nyleve_paths.h"
enum { NY_NAV_COUNT=sizeof(ny_nodes)/sizeof(*ny_nodes) };

static int ny_delta(const int32_t *from,const int32_t *to,int32_t *v){
    int d2=0;
    for(int k=0;k<3;k++){
        v[k]=to[k]-from[k];
        d2+=v[k]*v[k];
    }
    return d2;
}
static void ny_face(ActorState *s,const int32_t *v){
    if(v[0] || v[2])s->yaw=(int)(atan2((double)v[0],(double)-v[2])*5215.189175)&32767;
}

/* Called only when an alerted ground pawn loses sight. Queue and parent
 * storage is shared between searches. Keep it off the ARM9 stack. */
static int ny_waypoint(Campaign *c,const ActorState *s,const int32_t *goal){
    if(c->map->actor_count!=946)return -1;
    static uint16_t queue[NY_NAV_COUNT],parent[NY_NAV_COUNT];
    int start=-1,end=-1,near=600*600,far=600*600;
    for(unsigned j=0;j<NY_NAV_COUNT;j++){
        const int32_t *p=c->states[ny_nodes[j]].position;
        int32_t delta[3];
        int d=ny_delta(s->position,p,delta);
        if(d<near && abs(delta[1])<110 && ny_clear_path(c,s->position,p)){start=j;near=d;}
        d=ny_delta(goal,p,delta);
        if(d<far && abs(delta[1])<110 && ny_clear_path(c,goal,p)){end=j;far=d;}
    }
    if(start<0 || end<0)return -1;
    if(near>60*60 || start==end)return ny_nodes[start];
    memset(parent,255,sizeof(parent));
    int n=1;
    queue[0]=start;parent[start]=start;
    for(int k=0;k<n;k++){
        int node=queue[k];
        for(unsigned j=ny_offsets[node];j<ny_offsets[node+1];j++){
            int next=ny_edges[j];
            if(parent[next]!=UINT16_MAX)continue;
            parent[next]=node;
            if(next==end){
                while(parent[next]!=start)next=parent[next];
                return ny_nodes[next];
            }
            queue[n++]=next;
        }
    }
    return -1;
}

static void ny_alert(Campaign *c,unsigned i){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT || s->last_sound<=-2)return;
    ny_voice(c,a->type,0,s->position);
    if(a->data[15]==NY_ORDER)campaign_event(c,a->data[8],0);
    s->last_sound=-2;
    s->phase=NY_MOVE;
    s->touched=c->ticks+45-c->skill*5;
}

static int ny_signal(Campaign *c,unsigned i){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(!s->enabled)return 1;
    if(a->type==ACTOR_THROW){
        ActorState *body=c->states+a->data[7];
        body->phase=NY_MOVE;body->timer=c->ticks;
        body->yaw=a->data[8];body->health=a->data[9];body->last_sound=a->data[10];
        body->touched=0;
    }else if(a->type==ACTOR_BIRD){
        if(!s->used)s->phase=NY_MOVE;
    }else if(a->data[15]==NY_FACTORY){
        if(s->phase==NY_DORMANT){
            s->phase=NY_SPAWNING;
            s->timer=c->ticks;
            queue(c,a->data[14],0,0,i);
        }
    }else if(a->type==ACTOR_BRUTE && a->data[9]){
        if(s->health>0 && s->phase!=NY_ALARM && s->phase!=NY_ALARM_WAIT){
            s->phase=NY_ALARM;s->last_sound=a->data[9];s->timer=c->ticks+240;
        }
    }else return 0;
    return 1;
}

/* CreatureFactory defaults to one covert spawn. A blocked or observed
 * SpawnPoint causes a retry, never a second active creature. */
static void ny_spawn(Campaign *c,const ActorDef *a,ActorState *s,const SceneCamera *camera){
    if(c->ticks<s->timer)return;
    s->timer=c->ticks+60;
    int32_t f[3],right[3],up[3];
    scene_axes(camera,f,right,up);
    unsigned n=a->data[13]?3:a->data[12]?2:1,first=random_value(c)%n;
    for(unsigned j=0;j<n;j++){
        unsigned slot=a->data[11+(j+first)%n];
        const int32_t *at=c->states[slot].position;
        int32_t v[3],box[3]={a->radius,a->height-2,a->radius};
        int dist=ny_delta(camera->position,at,v);
        int facing=f[0]*v[0]+f[1]*v[1]+f[2]*v[2];
        if(dist<72*72 || (facing>0 && ny_clear_path(c,camera->position,at)))continue;
        if(!scene_box_open(&c->map->scene,at,box) || !movers_open(&c->movers,at,box) ||
           !campaign_open(c,at,box))continue;
        memcpy(s->position,at,sizeof(s->position));
        s->health=a->data[0];s->used=0;s->yaw=c->map->actors[slot].data[0];
        s->last_sound=a->data[7]?a->data[7]:-1;
        s->phase=a->data[7]?NY_PATROL:NY_IDLE;
        if(!a->data[7])ny_alert(c,(unsigned)(a-c->map->actors));
        return;
    }
}

static void ny_route(Campaign *c,const ActorDef *a,ActorState *s){
    int alarm=s->phase==NY_ALARM || s->phase==NY_ALARM_WAIT;
    int slot=s->last_sound;
    if(slot<=0 || (unsigned)slot>=c->map->actor_count){s->phase=NY_IDLE;s->last_sound=-1;return;}
    const ActorDef *node=c->map->actors+slot;
    int32_t v[3];
    if(s->phase==NY_PAUSE || s->phase==NY_ALARM_WAIT){
        if(c->ticks<s->timer)return;
        s->last_sound=node->data[7];
        if(!s->last_sound){
            s->last_sound=alarm?-2:-1;
            s->phase=alarm?NY_MOVE:NY_IDLE;
            return;
        }
        s->phase=alarm?NY_ALARM:NY_PATROL;s->timer=c->ticks+240;
        return;
    }
    int d=ny_delta(s->position,c->states[slot].position,v);
    if(v[0]*v[0]+v[2]*v[2]>35*35 && !(alarm && c->ticks>=s->timer)){
        ny_face(s,v);ny_move(c,a,s,v,(int)sqrt((double)d));return;
    }
    s->timer=c->ticks+node->data[8];s->phase=alarm?NY_ALARM_WAIT:NY_PAUSE;
    if(alarm && node->data[9]){
        int r=ny_delta(s->position,c->states[node->data[9]].position,v);
        if(r>0){ny_face(s,v);ny_launch(c,s,1,v,(int)sqrt((double)r));ny_voice(c,a->type,3,s->position);}
    }
}

/* ThrowStuff supplies a world-space velocity. Apply one damped bounce
 * and keep the thrown body in its original saved actor slot. */
static void ny_body(Campaign *c,ActorState *s){
    if(s->phase!=NY_MOVE)return;
    s->health-=14;
    int32_t next[3]={s->position[0]+s->yaw/60,s->position[1]+s->health/60,s->position[2]+s->last_sound/60};
    SceneHit hit;unsigned door;
    if(scene_trace(&c->map->scene,s->position,next,&hit) || movers_trace(&c->movers,s->position,next,&hit,&door)){
        for(int k=0;k<3;k++)s->position[k]=hit.position[k]+hit.normal[k]/4096;
        if(hit.normal[1]>9000 || s->touched){s->phase=NY_IDLE;return;}
        s->touched=1;
        int v[3]={s->yaw,s->health,s->last_sound};
        int dot=(v[0]*hit.normal[0]+v[1]*hit.normal[1]+v[2]*hit.normal[2])/16384;
        for(int k=0;k<3;k++)v[k]=(v[k]-2*dot*hit.normal[k]/16384)*7/10;
        s->yaw=v[0];s->health=v[1]*9/10;s->last_sound=v[2];
        spawn_fx(c,FX_BLAST_CHILD,8,16,s->position);
        position_cue(c,CUE_PAIN,0,s->position);
    }else memcpy(s->position,next,sizeof(next));
    if(c->ticks-s->timer>240)s->phase=NY_IDLE;
}

/* A school owns a bit per casualty in its serialized state. Only the
 * local formation is transient and reforms when a saved game is opened. */
static void ny_school(Campaign *c,unsigned i,Player *player){
    const ActorDef *a=c->map->actors+i;
    ActorState *leader=c->states+i;
    int fish=a->type==ACTOR_SCHOOL;
    int32_t target[3],delta[3];
    for(int k=0;k<3;k++)target[k]=player->position[k]/65536;
    int near=ny_delta(leader->position,target,delta);
    if(!leader->enabled || near>2600*2600)return;
    int hunt=fish && c->in_water && !a->data[10] && near<1100*1100;
    for(int j=0;j<a->data[7];j++){
        if((c->ticks+j+i)%6 || (leader->health&(1<<j)))continue;
        ActorState *s=c->states+c->map->actor_count+a->data[11]+j;
        if(!s->enabled){
            s->enabled=1;s->health=5;s->last_sound=i;s->touched=j;
            memcpy(s->position,leader->position,sizeof(s->position));
            s->yaw=(i*721+j*12539)&32767;
        }
        int d2=ny_delta(s->position,target,delta);
        int biting=hunt && d2<28*28;
        s->phase=biting?NY_MELEE:NY_MOVE;
        if(biting && c->ticks>=s->timer && ny_clear_path(c,s->position,target)){
            campaign_damage(c,player,2);s->timer=c->ticks+54;
        }
        int32_t v[3],r[3],u[3],at[3];
        int dist=ny_delta(s->position,leader->position,v);
        if(hunt && !biting)ny_face(s,delta);
        else if(dist>a->data[8]*a->data[8])ny_face(s,v);
        else s->yaw=(s->yaw+(int)(random_value(c)&4095)-2048)&32767;
        SceneCamera face={.yaw=s->yaw};
        scene_axes(&face,v,r,u);
        v[1]=hunt?(delta[1]>15?2600:delta[1]<-15?-2600:0):(int)(random_value(c)&2047)-1024;
        for(int k=0;k<3;k++)at[k]=s->position[k]+v[k]*a->data[9]/40960;
        unsigned zone=campaign_zone(&c->map->scene,at);
        if(((c->water_zones>>zone)&1)==(unsigned)fish && ny_clear_path(c,s->position,at))
            memcpy(s->position,at,sizeof(at));
        else s->yaw=(s->yaw+15360)&32767;
    }
}

static void ny_living(Campaign *c,unsigned i,Player *player){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(!s->enabled || s->used || s->phase==NY_DORMANT)return;
    if(a->type==ACTOR_FLYING_BODY){ny_body(c,s);return;}
    if((c->ticks+i)%6)return;
    int bird=a->type==ACTOR_BIRD;
    int32_t v[3],goal[3],at[3];
    for(int j=0;j<3;j++)goal[j]=player->position[j]/65536;
    int d=ny_delta(s->position,goal,v);
    if(!a->data[7] && d>4200*4200)return;
    int step=a->data[9]/10;
    if(a->data[7]){
        d=ny_delta(s->position,c->states[a->data[7]].position,v);
        if(d<86*86){s->used=1;return;}
        ny_face(s,v);
    }else{
        if(!bird && d<350*350){
            v[0]=-v[0];v[2]=-v[2];ny_face(s,v);
            s->timer=c->ticks+35;s->phase=NY_MOVE;
        }else if(bird && a->data[10]){
            int turn=step*5215/a->data[8];
            s->yaw=(s->yaw+turn)&32767;
        }else if(c->ticks>=s->timer){
            s->yaw=(s->yaw+(int)(random_value(c)&16383)-8192)&32767;
            s->phase=bird || s->phase==NY_IDLE?NY_MOVE:NY_IDLE;
            s->timer=c->ticks+(!bird && s->phase==NY_MOVE?24:60+random_value(c)%90);
        }
        if(!bird && s->phase==NY_IDLE)return;
        int dx=s->position[0]-a->position[0],dz=s->position[2]-a->position[2];
        int range=a->data[8];
        if(dx*dx+dz*dz>range*range){
            int32_t inward[3]={-dx,0,-dz};ny_face(s,inward);
        }
        SceneCamera facing={.yaw=s->yaw};
        int32_t right[3],up[3];
        scene_axes(&facing,v,right,up);
        d=4096*4096;
    }
    int length=(int)sqrt((double)d);
    for(int j=0;j<3;j++)at[j]=s->position[j]+v[j]*step/length;
    if(!bird){
        int32_t below[3]={at[0],at[1]-48,at[2]};
        SceneHit ground;
        at[1]+=18;
        if(!scene_trace(&c->map->scene,at,below,&ground) || ground.normal[1]<10000){
            s->yaw=(s->yaw+16384)&32767;return;
        }
        at[1]=ground.position[1]+11;
    }
    if(ny_clear_path(c,s->position,at) && scene_open(&c->map->scene,at,6))
        memcpy(s->position,at,sizeof(at));
    else s->yaw=(s->yaw+11776)&32767;
}
#endif
