#ifndef CAMPAIGN_IMPACTS_H
#define CAMPAIGN_IMPACTS_H
/* AutoMag.ProcessTraceHit and WallHitEffect. Cosmetic decisions must
 * not advance the shared shot-spread and encounter random sequence. */
static unsigned impact_rand(unsigned *seed){
    *seed=*seed*1664525u+1013904223u;
    return *seed>>8;
}
static void scatter(int32_t velocity[3],int speed,int scale,unsigned *seed){
    int v[3],length=0;
    for(int k=0;k<3;k++){
        v[k]=(int)(impact_rand(seed)%2049)-1024;
        length+=v[k]*v[k];
    }
    double factor=(double)speed*scale/(60*sqrt(length?length:1));
    for(int k=0;k<3;k++)velocity[k]=(int32_t)(v[k]*factor);
}
static int wet_point(const Campaign *,const int32_t [3]);
static void bullet_impact(Campaign *c,Combat *b,int actor,unsigned seed){
    const SceneHit *hit=&b->impact;
    int32_t at[3];
    int scale=c->map->unit_scale_q16;
    b->impact_life=0;
    if(actor>=0){
        if((unsigned)actor>=c->map->actor_count)return;
        unsigned type=c->map->actors[actor].type;
        if(ny_pawn(type) || type==ACTOR_SKAARJ || type==ACTOR_CHAIR ||
           type==ACTOR_BIRD || type==ACTOR_RABBIT || c->role[actor]==ROLE_BODY)return;
    }
    for(int k=0;k<3;k++){
        /* Actor cylinders have no surface normal. Offset toward the gun. */
        int delta=b->origin[k]-hit->position[k];
        at[k]=hit->position[k]+(actor>=0?(delta>0)-(delta<0):
            (int)((int64_t)hit->normal[k]*9*scale/(16384*65536)));
    }
    if(c->water_zones && wet_point(c,at)){
        spawn_fx(c,FX_BUBBLE,45,3,at);
        return;
    }
    spawn_fx(c,FX_PUFF,24,110,at);
    if(actor>=0)return;
    b->impact_life=10;
    unsigned decision=impact_rand(&seed)%100;
    if(decision<10)position_cue(c,CUE_SURFACE,HIT_RICOCHET,at);
    if(decision<60)position_cue(c,CUE_SURFACE,decision<35?HIT_STONE1:HIT_STONE2,at);
    for(int n=0;n<3;n++){
        if(impact_rand(&seed)%10>=3)continue;
        /* Leave slots for physical objects and the next destruction burst. */
        unsigned free_slots=0;
        for(int j=0;j<32;j++)free_slots+=!c->debris[j].life;
        if(free_slots<=12)break;
        CampaignDebris *chip=new_debris(c,0);
        if(!chip)break;
        chip->kind=WALL_CHIP;chip->mesh=1+impact_rand(&seed)%11;
        chip->size=77+impact_rand(&seed)%103;chip->life=180;
        chip->yaw=impact_rand(&seed)&32767;
        int speed=impact_rand(&seed)%201;
        scatter(chip->velocity,speed,scale,&seed);
        for(int k=0;k<3;k++){
            chip->position[k]=at[k]*65536;
            chip->velocity[k]+=(int)((int64_t)hit->normal[k]*250*scale/(60*16384));
        }
    }
}
#endif
