#ifndef CAMPAIGN_CARCASS_H
#define CAMPAIGN_CARCASS_H
/* NyLeve's Brutes are LesserBrutes. Map health overrides affect combat,
 * while ScriptedPawn.Gibbed compares against the class defaults. */
static int body_mass(int type){
    switch(type){
    case ACTOR_BRUTE:return 250;
    case ACTOR_SKAARJ:return 150;
    case ACTOR_TENTACLE:return 200;
    case ACTOR_MANTA:return 80;
    default:return 100;
    }
}
static int gibbed(Campaign *c,int type,int overkill){
    int base=type==ACTOR_BRUTE?180:type==ACTOR_NALI?40:type==ACTOR_MANTA?78:
             type==ACTOR_TENTACLE?50:210;
    int total=base+body_mass(type);
    return 2*overkill>total || (overkill>25 &&
        (overkill-25)*1000>total*(20+(int)(random_value(c)%100)) && random_value(c)%5!=0);
}
static void corpse_hit(Campaign *c,unsigned i,unsigned damage,const int32_t at[3],
                       const int32_t origin[3],int bullet,int fatal,int momentum){
    ActorState *s=c->states+i;
    const ActorDef *a=c->map->actors+i;
    int type=a->type,mass=body_mass(type);
    int pawn=ny_pawn(type) || type==ACTOR_SKAARJ;
    int chunks;
    if(fatal){
        chunks=gibbed(c,type,-s->health);
        s->health=0;s->phase=NY_DEAD;s->timer=c->ticks;
        campaign_event(c,a->event,0);
    }else if(pawn){
        int hit=bullet?(int)damage*2/5:(int)damage;
        s->health-=hit;
        chunks=hit*5>2*mass || ((hit>30 || c->ticks-s->timer>=35) && -s->health*5>4*mass);
    }else{
        /* Preserve the placed bodies' scripted execution and loot thresholds. */
        s->health-=(int)damage;
        chunks=s->health<=-40;
    }
    int force=(int)fmin(450,3.0*momentum/(mass+200));
    if(pawn && !fatal && !chunks && momentum && (type!=ACTOR_TENTACLE || s->phase==NY_DROP)){
        /* Carcass.TakeDamage adds momentum to an already moving body. */
        CampaignDebris *d=moving_actor(c,i);
        int32_t dir[3];
        int dist=ny_delta(origin,at,dir);
        if(d && dist){
            int scale=c->map->unit_scale_q16;
            double ratio=force*scale/(60*sqrt((double)dist));
            for(int k=0;k<3;k++){
                int speed=d->velocity[k]+(int)(dir[k]*ratio);
                d->velocity[k]=speed>20*scale?20*scale:speed< -20*scale?-20*scale:speed;
            }
            chunks=c->ticks-s->timer>=35 && d->velocity[1]>150*scale/60;
        }
    }
    if(!chunks){
        if(pawn){
            if(fatal && type!=ACTOR_TENTACLE)
                kick_actor(c,i,origin,force,force/2+30);
        }else if(c->role[i]==ROLE_BODY)s->timer=c->ticks+10;
        return;
    }
    s->used=1;
    for(unsigned j=0;j<32;j++)
        if(c->debris[j].kind==ACTOR_MOTION && c->debris[j].owner==i)c->debris[j].life=0;
    position_cue(c,CUE_GIB,0,at);
    int male=type==ACTOR_CHAIR || (!pawn && !strncmp(campaign_string(c,a->data[0]),"MaleBody",8));
    int count=male?4:type==ACTOR_MANTA?6:type==ACTOR_NALI || type==ACTOR_TENTACLE?7:pawn?8:3;
    static const unsigned mesh[]={15,16,17,12},skin[]={6,7,8,4};
    double x=s->position[0]-origin[0],z=s->position[2]-origin[2],len=sqrt(x*x+z*z);
    for(int n=0;n<count;n++){
        CampaignDebris *g=new_debris(c,i);if(!g)break;
        *g=(CampaignDebris){.kind=3,.mesh=male?mesh[n]:12,.texture=male?skin[n]:4,
            .life=720,.size=male?256:120+random_value(c)%90,.owner=i};
        c->spawned_gibs++;
        for(int j=0;j<3;j++){
            g->position[j]=at[j]*65536;
            if(male && j==1)g->position[j]+=(n==0?25:10)*c->map->unit_scale_q16;
            int speed=j==1?95+23*n:(int)(random_value(c)%111)-55;
            if(j==0)speed+=n&1?85:-85;
            if(j==2)speed+=n&2?78:-78;
            if(j!=1 && len>0)speed+=(int)(force*(j==0?x:z)/len);
            g->velocity[j]=(int32_t)((int64_t)speed*c->map->unit_scale_q16/60);
        }
    }
    if(type==ACTOR_LOOT_BODY)release_loot(c,i,0,0);
}
#endif
