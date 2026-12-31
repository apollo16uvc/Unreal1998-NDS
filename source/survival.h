#ifndef SURVIVAL_H
#define SURVIVAL_H
/* Included by campaign.c after the actor/mover trace declaration. */
static int wet_point(const Campaign *c,const int32_t at[3]){
    unsigned z=campaign_zone(&c->map->scene,at);
    return z<64 && ((c->water_zones>>z)&1);
}

static void bubble(Campaign *c,const int32_t at[3],unsigned size){
    if(!wet_point(c,at))return;
    /* Leave most of the effect pool available for weapons and explosions. */
    unsigned n=0;
    for(unsigned i=0;i<32;i++)
        if(c->effects[i].life && c->effects[i].kind==FX_BUBBLE && ++n>=8)return;
    spawn_fx(c,FX_BUBBLE,180+random_value(c)%241,size,at);
}

static void exhale(Campaign *c,const SceneCamera *view,const int32_t at[3]){
    for(int side=-1;side<=1;side+=2){
        if(random_value(c)%10)continue;
        int32_t f[3],r[3],u[3],p[3];
        scene_axes(view,f,r,u);
        int x=side*(5+(int)(random_value(c)%6)),y=5+random_value(c)%6;
        for(int j=0;j<3;j++)
            p[j]=at[j]+(int)((int64_t)(20*f[j]+x*r[j]-y*u[j])*c->map->unit_scale_q16/(4096LL*65536));
        bubble(c,p,2+random_value(c)%3);
    }
}

static void water_tick(Campaign *c,Player *p,const SceneCamera *view){
    Survival *v=&c->survival;
    int32_t at[3];
    for(int j=0;j<3;j++)at[j]=p->position[j]/65536;
    unsigned wet=c->water_zones && wet_point(c,at);
    int32_t head[3]={at[0],(p->position[1]+p->eye)/65536,at[2]};
    unsigned under=c->water_zones && wet_point(c,head);
    if(c->water_known && wet!=c->in_water){
        int32_t low[3],high[3],surface[3];
        memcpy(low,c->previous_water_point,sizeof(low));memcpy(high,at,sizeof(high));
        for(int step=0;step<6;step++){
            for(int j=0;j<3;j++)surface[j]=(low[j]+high[j])/2;
            memcpy((unsigned)wet_point(c,surface)==wet?high:low,surface,sizeof(surface));
        }
        position_cue(c,wet?CUE_WATER_IN:CUE_WATER_OUT,0,surface);
        spawn_fx(c,FX_RING,28,256,surface);
    }
    memcpy(c->previous_water_point,at,sizeof(at));
    c->water_known=1;c->in_water=wet;
    if(wet && !p->swimming && p->velocity[1]<0)p->velocity[1]/=4;
    p->swimming=wet?1+(int)under:0;
    if(wet)p->grounded=0;
    if(c->dead)return;
    if(c->emitter){
        ActorState *s=&c->states[c->emitter-1];
        int trigger=wet && ((c->bubble_zones>>campaign_zone(&c->map->scene,at))&1);
        int close=wet && abs(at[1]-s->position[1])<=103*p->scale/65536;
        int dx=at[0]-s->position[0],dz=at[2]-s->position[2],range=81*p->scale/65536;
        close=close && (int64_t)dx*dx+(int64_t)dz*dz<=range*range;
        if((!wet && s->phase) || (!close && s->touched && !trigger))s->timer=0;
        if((close && !s->touched) || (!s->phase && trigger)){
            s->timer=c->ticks+18;s->health=15;s->phase=1;
        }
        if(!trigger)s->phase=0;
        s->touched=close;
        if(s->enabled && s->timer && c->ticks>=s->timer){
            bubble(c,s->position,4+random_value(c)%4);
            s->timer=--s->health>0?c->ticks+120+random_value(c)%120:0;
        }
    }
    if(v->submerged!=under){
        v->submerged=under;v->air_ticks=under?1200:0;
        v->scuba_ticks=0;
        if(under && c->items.amount[ITEM_SCUBA])c->items.active|=1u<<ITEM_SCUBA;
        else c->items.active&=~(1u<<ITEM_SCUBA);
    }
    if(c->items.active&(1u<<ITEM_SCUBA)){
        if(++v->scuba_ticks>=6){
            v->scuba_ticks=0;
            if(under)exhale(c,view,at);
            if(!c->items.amount[ITEM_SCUBA] || !--c->items.amount[ITEM_SCUBA]){
                c->items.active&=~(1u<<ITEM_SCUBA);
                if(under)v->air_ticks=900;
            }
        }
        return;
    }
    if(under && (!v->air_ticks || !--v->air_ticks)){
        /* Drowned bypasses every armour layer. */
        p->health=p->health>5?p->health-5:0;
        v->air_ticks=120;
        bubble(c,head,4);
    }
}

static void battery_tick(Campaign *c){
    if(c->dead || !(c->items.active&((1u<<ITEM_FLASHLIGHT)|(1u<<ITEM_SEARCHLIGHT))))return;
    if(++c->survival.light_ticks<6)return;
    c->survival.light_ticks=0;
    for(unsigned i=ITEM_FLASHLIGHT;i<=ITEM_SEARCHLIGHT;i++)
        if((c->items.active&(1u<<i)) && (!c->items.amount[i] || !--c->items.amount[i]))
            c->items.active&=~(1u<<i);
}

unsigned campaign_beam(Campaign *c,const SceneCamera *view,int32_t point[3]){
    unsigned charge=c->items.amount[ITEM_FLASHLIGHT];
    if(!charge || !(c->items.active&(1u<<ITEM_FLASHLIGHT)) || c->dead)return 0;
    int32_t f[3],r[3],u[3],to[3];
    scene_axes(view,f,r,u);
    for(int j=0;j<3;j++)
        to[j]=view->position[j]+(int)((int64_t)f[j]*10000*c->map->unit_scale_q16/(4096LL*65536));
    SceneHit hit;int actor;
    if(!campaign_trace(c,view->position,to,&hit,&actor))return 0;
    /* Flashlight.Tick backs the light away from the first surface by 64 UU.
     * Clamp at the eye when standing closer than this. */
    unsigned back=64*65536/10000;
    for(int j=0;j<3;j++)
        point[j]=hit.fraction<back?view->position[j]:
            hit.position[j]-(int)((int64_t)f[j]*64*c->map->unit_scale_q16/(4096LL*65536));
    return charge<400?10+charge*3/5:250;
}

static int death_ray(Campaign *c,Player *p,SceneCamera *view){
    int32_t from[3],to[3],r[3],u[3],f[3];
    scene_axes(view,f,r,u);
    int range=190*p->scale/65536;
    for(int j=0;j<3;j++){
        from[j]=p->position[j]/65536;
        to[j]=from[j]-f[j]*range/4096;
    }
    SceneHit h;unsigned owner,limit=65536;
    if(scene_trace(&c->map->scene,from,to,&h))limit=h.fraction;
    if(movers_trace(&c->movers,from,to,&h,&owner) && h.fraction<limit)limit=h.fraction;
    int dist=(int)(range*limit/65536);
    if(limit<65536)dist-=12*p->scale/65536;
    if(dist<0)dist=0;
    for(int j=0;j<3;j++)view->position[j]=from[j]-f[j]*dist/4096;
    return dist;
}

void campaign_death_view(Campaign *c,Player *p,SceneCamera *view,int turn,int look){
    if(!c->dead || view->paused)return;
    if(!c->death_ticks){
        int start=view->yaw,best=-1,angle=start;
        view->pitch=-4768;
        for(int i=0;i<16;i++){
            view->yaw=(start+2048*i)&32767;
            int distance=death_ray(c,p,view);
            if(distance>best){best=distance;angle=view->yaw;}
        }
        view->yaw=angle;
    }else if(c->death_ticks>=60){
        scene_tick(&c->map->scene,view,0,0,0,turn/4,look/4);
    }
    death_ray(c,p,view);
    c->death_ticks++;
}
#endif
