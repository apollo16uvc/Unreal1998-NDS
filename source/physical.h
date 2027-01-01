#ifndef CAMPAIGN_PHYSICAL_H
#define CAMPAIGN_PHYSICAL_H
/* A motion record occupies a saved debris slot only while an actor moves.
 * The actual model, event and collision cylinder stay on the original actor. */
static CampaignDebris *moving_actor(Campaign *c,unsigned i){
    for(unsigned j=0;j<32;j++){
        CampaignDebris *d=c->debris+j;
        if(d->life && d->kind==ACTOR_MOTION && d->owner==i)return d;
    }
    CampaignDebris *d=motion_slot(c,i);
    if(!d)return NULL;
    d->kind=ACTOR_MOTION;d->life=1800;
    for(int k=0;k<3;k++)d->position[k]=c->states[i].position[k]*65536;
    return d;
}
static void kick_actor(Campaign *c,unsigned i,const int32_t origin[3],int speed,int lift){
    CampaignDebris *d=moving_actor(c,i);
    if(!d)return;
    const int32_t *p=c->states[i].position;
    double x=p[0]-origin[0],z=p[2]-origin[2],len=sqrt(x*x+z*z);
    int scale=c->map->unit_scale_q16;
    d->life=1800;
    if(len>0){
        d->velocity[0]=(int)(speed*x*scale/(60*len));
        d->velocity[2]=(int)(speed*z*scale/(60*len));
    }
    if((int64_t)lift*scale>60LL*d->velocity[1])d->velocity[1]=lift*scale/60;
}
static void push_props(Campaign *c,const Player *p){
    if(!p->velocity[0] && !p->velocity[2])return;
    int scale=c->map->unit_scale_q16;
    int32_t pos[3];
    for(int k=0;k<3;k++)pos[k]=p->position[k]/65536;
    for(unsigned j=0;j<c->blocker_count;j++){
        unsigned i=c->blockers[j];
        const ActorDef *a=c->map->actors+i;
        ActorState *s=c->states+i;
        if(!pushable(a) || !s->enabled || s->used || s->phase==LOOT_RELEASED)continue;
        int r=a->radius+24*scale/65536;
        int x=s->position[0]-pos[0],z=s->position[2]-pos[2];
        if(abs(x)>r || abs(z)>r || x*x+z*z>r*r ||
           abs(pos[1]-s->position[1])>=a->height+39*scale/65536 ||
           (int64_t)x*p->velocity[0]+(int64_t)z*p->velocity[2]<=0)continue;
        double vx=p->velocity[0],vz=p->velocity[2],speed=sqrt(vx*vx+vz*vz);
        CampaignDebris *d=moving_actor(c,i);
        if(!d)return;
        /* Motion records do not render. Use their yaw field for the
         * remaining push sound timeout, including across saved games. */
        if(!d->yaw)position_cue(c,CUE_SURFACE,PUSH_START,s->position);
        d->yaw=18;
        double ratio=fmin(120.0,20+speed*60/scale)*scale/(60*speed);
        d->velocity[0]=vx*ratio;d->velocity[2]=vz*ratio;
        if(!d->velocity[1])d->velocity[1]=25*scale/60;
    }
}
static int motion_open(Campaign *c,unsigned i,int32_t at[3],int32_t e[3]){
    if(!scene_box_open(&c->map->scene,at,e) || !movers_clear(&c->movers,at,e))return 0;
    for(unsigned k=0;k<c->blocker_count;k++){
        unsigned j=c->blockers[k];
        ActorState *s=c->states+j;
        const ActorDef *a=c->map->actors+j;
        if(i==j || !s->enabled || s->used || s->phase==LOOT_RELEASED ||
           (a->type!=ACTOR_STEEL && a->type!=ACTOR_BREAKABLE))continue;
        int r=e[0]+a->radius;
        int dx=at[0]-s->position[0],dz=at[2]-s->position[2];
        if(abs(dx)<r && abs(dz)<r && dx*dx+dz*dz<r*r && abs(at[1]-s->position[1])<e[1]+a->height)return 0;
    }
    return 1;
}
static void corpse_hit(Campaign *,unsigned,unsigned,const int32_t [3],const int32_t [3],int,int,int);
static void motion_step(Campaign *c,CampaignDebris *d){
    unsigned i=d->owner;
    if(i>=c->map->actor_count){d->life=0;return;}
    ActorState *s=c->states+i;
    const ActorDef *a=c->map->actors+i;
    if(s->used || !s->enabled || s->phase==LOOT_RELEASED){d->life=0;return;}
    int prop=pushable(a),scale=c->map->unit_scale_q16;
    if(prop && d->yaw>0 && !--d->yaw)position_cue(c,CUE_SURFACE,PUSH_END,s->position);
    int r=prop?a->radius-1:8,h=prop?a->height-1:5;
    int32_t extent[3]={r,h,r};
    /* Some PC cylinders start a few units inside the DS box hull.
     * Resolve once on activation without shrinking subsequent collisions. */
    if(prop && !d->size){
        d->size=1;
        if(!scene_box_open(&c->map->scene,s->position,extent)){
            static const int8_t dirs[][3]={{0,1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
            int found=0;
            for(int step=1;step<=5 && !found;step++)for(unsigned n=0;n<5;n++){
                int32_t at[3];
                for(int k=0;k<3;k++)at[k]=s->position[k]+step*dirs[n][k];
                if(!motion_open(c,i,at,extent))continue;
                for(int k=0;k<3;k++){s->position[k]=at[k];d->position[k]=at[k]*65536;}
                found=1;break;
            }
        }
    }
    int wet=wild_water(c,s->position);
    int gravity=950;
    if(wet){
        /* Barrel 60/50, randomized wooden box 90-150%, steel sinks. */
        int buoy=prop?(a->type==ACTOR_STEEL?1:a->data[12]==10?120:90+(int)((i*7919)%61)):
                 a->type==ACTOR_TENTACLE?200:90;
        gravity=950*(100-buoy)/100;
        for(int j=0;j<3;j++)d->velocity[j]=d->velocity[j]*15/16;
    }
    d->velocity[1]-=(int)((int64_t)scale*gravity/3600);
    if(d->velocity[1]<-20*scale)d->velocity[1]=-20*scale;
    for(int axis=0;axis<3;axis++){
        int next=d->position[axis]+d->velocity[axis];
        int32_t at[3];memcpy(at,s->position,sizeof(at));at[axis]=next/65536;
        if(at[axis]==s->position[axis]){d->position[axis]=next;continue;}
        if(motion_open(c,i,at,extent)){
            d->position[axis]=next;s->position[axis]=at[axis];continue;
        }
        int speed=(int)((int64_t)d->velocity[axis]*60/scale);
        if(axis==1 && speed<0){
            /* A fast body can cross an entire collision height in one
             * tick. Settle at the last open height, not mid-air. */
            int low=at[1],high=s->position[1];
            while(high-low>1){
                at[1]=low+(high-low)/2;
                if(motion_open(c,i,at,extent))high=at[1];else low=at[1];
            }
            s->position[1]=high;d->position[1]=high*65536;
            if(speed<-200){
                if(!prop && speed<-1000){
                    corpse_hit(c,i,200,s->position,s->position,0,0,0);
                    return;
                }
                if(a->type==ACTOR_BREAKABLE){
                    int barrel=a->data[12]==10;
                    if(barrel || speed<-500)s->health-=barrel?100:1-speed/30;
                    if(s->health< -a->data[12]){
                        release_loot(c,i,1,barrel?10000:0);
                        return;
                    }
                }
                if(prop)position_cue(c,CUE_SURFACE,a->type==ACTOR_STEEL?HIT_STONE2:HIT_WOOD2,s->position);
                else position_cue(c,CUE_GIB,0,s->position);
            }
            /* SteelBarrel.HitWall retains 80% of tangential velocity. */
            int steel_barrel=a->type==ACTOR_STEEL && a->radius<16;
            for(int j=0;j<3;j+=2)d->velocity[j]=steel_barrel?d->velocity[j]*4/5:d->velocity[j]*2/3;
            if(abs(d->velocity[0])+abs(d->velocity[2])<scale/12 && !d->yaw){d->life=0;return;}
        }
        if(!prop && axis!=1 && !d->bounces && abs(speed)>60){
            d->velocity[axis]=-d->velocity[axis]*7/10;
            d->velocity[1]=d->velocity[1]*9/10;
            if(abs(d->velocity[1])<120*scale/60)d->bounces=1;
            position_cue(c,CUE_GIB,0,s->position);
            continue;
        }
        d->velocity[axis]=a->type==ACTOR_STEEL && a->radius<16?-d->velocity[axis]/3:0;
    }
    if(wet!=wild_water(c,s->position)){
        position_cue(c,wet?CUE_WATER_OUT:CUE_WATER_IN,0,s->position);
        spawn_fx(c,FX_RING,24,128,s->position);
    }
}
#endif
