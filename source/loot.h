#ifndef NY_LOOT_H
#define NY_LOOT_H
/* Reuse the destroyed actor's state so drops survive saves independently
 * of the short-lived debris pool. Only the original prop fires its event. */
static void release_loot(Campaign *c,unsigned i,int fragments){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(fragments){
        position_cue(c,CUE_IMPACT,0,s->position);
        int count=a->data[12]==5?6:a->data[12]==15?8:a->data[12]?12:7;
        /* NyLeve's zero-threshold props are ceramics. Boxes and barrels
         * use WoodFragments with a size multiplier in Q8. */
        int wood=a->data[12]!=0;
        unsigned base=a->data[12]==5?154:a->data[12]==15?256:448;
        for(int n=0;n<count;n++){
            CampaignDebris *d=new_debris(c,i);
            if(!d)break;
            unsigned variant=random_value(c);
            d->kind=CONTAINER_FRAGMENT;
            d->mesh=1+variant%(wood?WOOD_VARIANTS:11);
            d->size=wood?base*(500+(variant>>8)%701)/1000:150;
            d->pitch=(variant>>8)&32767;
            d->life=75;d->yaw=random_value(c)&32767;
            for(int j=0;j<3;j++){
                d->position[j]=s->position[j]*65536;
                int speed=j==1?100+n*16:(int)(random_value(c)%241)-120;
                d->velocity[j]=speed*c->map->unit_scale_q16/60;
            }
        }
    }
    campaign_event(c,a->event,0);
    s->used=!a->data[13];
    if(s->used)return;
    s->phase=LOOT_RELEASED;
    int32_t below[3]={s->position[0],s->position[1]-512,s->position[2]};
    SceneHit h,moving;unsigned owner;
    int floor=scene_trace(&c->map->scene,s->position,below,&h);
    if(movers_trace(&c->movers,s->position,below,&moving,&owner) && (!floor || moving.fraction<h.fraction)){
        h=moving;floor=1;
    }
    if(floor)s->position[1]=h.position[1]+7;
}
static void collect_loot(Campaign *c,const ActorDef *a,ActorState *s,Player *p,Combat *b){
    int32_t pos[3];
    for(int j=0;j<3;j++)pos[j]=p->position[j]/65536;
    int dx=pos[0]-s->position[0],dz=pos[2]-s->position[2];
    if(abs(dx)>32 || abs(dz)>32 || abs(pos[1]-s->position[1])>42 || dx*dx+dz*dz>1024)return;
    SceneHit hit;unsigned mover;
    if(scene_trace(&c->map->scene,pos,s->position,&hit) ||
       movers_trace(&c->movers,pos,s->position,&hit,&mover))return;
    int kind=a->data[13];
    if(kind==LOOT_FLASHLIGHT || kind==LOOT_FLARE){
        int item=kind==LOOT_FLASHLIGHT?ITEM_FLASHLIGHT:ITEM_FLARE;
        unsigned capacity=item_capacity(item);
        if(c->items.amount[item]>=(capacity?capacity:UINT16_MAX))return;
        c->items.amount[item]=capacity?capacity:c->items.amount[item]+1u;
        c->pickup_sound=5;
    }else if(kind==LOOT_STINGERAMMO || kind==LOOT_SHELLBOX){
        if(kind==LOOT_SHELLBOX){
            if(!automag_ammo(b,50))return;
        }else{
            if(b->stinger_ammo>=STINGER_MAX)return;
            unsigned total=b->stinger_ammo+40;
            b->stinger_ammo=total>STINGER_MAX?STINGER_MAX:total;
        }
        c->pickup_sound=2;
    }else{
        ActorDef item={.type=kind==LOOT_CLIP?ACTOR_CLIP:ACTOR_HEALTH,
                       .data={kind==LOOT_BANDAGES?5:20,100}};
        if(!pickup(c,&item,p,b))return;
    }
    s->used=1;
}
#endif
