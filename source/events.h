#ifndef CAMPAIGN_EVENTS_H
#define CAMPAIGN_EVENTS_H

/* SpecialEvent distinguishes the immediate sender (DamageInstigator)
 * from the pawn that started a dispatcher chain (KillInstigator). */
static int event_instigator(const Campaign *c,int other){
    if(other<0)return -1;
    if((unsigned)other>=c->map->actor_count)return -2;
    unsigned type=c->map->actors[other].type;
    if(type==ACTOR_DISPATCHER)return c->states[other].last_sound;
    return ny_pawn(type) || type==ACTOR_SKAARJ?other:-2;
}

/* Dispatcher.Dispatch sleeps before each populated output. Keep just that
 * output queued, with its one-based slot in the saved dispatcher state. */
static void dispatcher_next(Campaign *c,unsigned i,unsigned start){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    s->phase=0;
    for(unsigned j=start;j<8;j++){
        if(!a->data[j])continue;
        int delay=a->data[8+j];
        if(queue(c,a->data[j],delay>0?(unsigned)delay:0,0,(int)i))s->phase=(int)j+1;
        break;
    }
}

static void dispatcher_continue(Campaign *c,PendingEvent output){
    if((unsigned)output.other>=c->map->actor_count || output.untrigger)return;
    const ActorDef *a=c->map->actors+output.other;
    int slot=c->states[output.other].phase;
    if(a->type==ACTOR_DISPATCHER && slot>=1 && slot<=8 && (unsigned)a->data[slot-1]==output.event)
        dispatcher_next(c,output.other,slot);
}

static void factory_start(Campaign *c,unsigned i){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(s->phase || !s->enabled)return;
    if(a->data[0]!=1){c->unhandled_events++;return;}
    s->health=a->data[2];
    s->phase=s->health>0?1:2;
    s->timer=c->ticks;
    queue(c,a->event,0,0,(int)i);
}

static unsigned factory_interval(Campaign *c,const ActorDef *a){
    unsigned ticks=a->data[3]>0?(unsigned)a->data[3]:1;
    if(a->data[6]==1)ticks=random_value(c)%(2*ticks);
    else if(a->data[6]==2){
        unsigned sum=0;
        for(int j=0;j<4;j++)sum+=random_value(c)%ticks;
        ticks=sum/2;
    }
    return ticks?ticks:1;
}

static int overlaps_pawn(const Campaign *c,const ActorDef *a,unsigned i){
    if(i>=c->map->actor_count)return 0;
    const ActorDef *b=c->map->actors+i;
    const ActorState *s=c->states+i;
    if((!ny_pawn(b->type) && b->type!=ACTOR_SKAARJ) || !s->enabled || s->used || s->health<=0)return 0;
    int64_t x=s->position[0]-a->position[0],z=s->position[2]-a->position[2],r=a->radius+b->radius;
    return abs(s->position[1]-a->position[1])<a->height+b->height && x*x+z*z<r*r;
}

/* Trigger actors have no sound, hit points or animation. Use those saved
 * words as three one-based pawn IDs alongside the player. Low touched bits
 * track overlaps, high bits track which contacts actually sent Trigger. */
static void trigger_contacts(Campaign *c,unsigned i,int player){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    if(s->used || a->data[0]==4 || a->data[0]==2)return;
    int *pawns[]={&s->last_sound,&s->health,&s->phase};
    unsigned inside=s->enabled && player;
    int multi=a->data[0]==1 || a->data[0]==3;
    if(multi && s->enabled){
        for(int j=0;j<3;j++)
            if(*pawns[j]>0 && overlaps_pawn(c,a,*pawns[j]-1))inside|=2u<<j;
    }
    for(unsigned j=0;j<4;j++){
        unsigned bit=1u<<j;
        if(inside&bit)continue;
        if(s->touched&(bit<<4))queue(c,a->event,0,1,j?*pawns[j-1]-1:-1);
        s->touched&=~(bit|(bit<<4));
        if(j)*pawns[j-1]=0;
    }
    if(!s->enabled)return;
    if(multi)for(unsigned k=0;k<c->blocker_count;k++){
        int id=c->blockers[k]+1;
        if(id==*pawns[0] || id==*pawns[1] || id==*pawns[2] || !overlaps_pawn(c,a,id-1))continue;
        for(unsigned j=0;j<3;j++)if(!*pawns[j]){
            *pawns[j]=id;inside|=2u<<j;break;
        }
    }
    int repeat=a->data[1]>0 && c->ticks>=(unsigned)s->yaw;
    for(unsigned j=0;j<4;j++){
        unsigned bit=1u<<j;
        if(!(inside&bit) || ((s->touched&bit) && !repeat) || c->ticks<s->timer)continue;
        if(!queue(c,a->event,0,0,j?*pawns[j-1]-1:-1))continue;
        s->touched|=bit<<4;
        s->timer=c->ticks+(unsigned)a->data[2];
        s->yaw=(int)(c->ticks+(unsigned)a->data[1]);
        if(a->flags&1){s->used=1;break;}
    }
    s->touched|=inside;
}
#endif
