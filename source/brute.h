#ifndef NY_BRUTE_H
#define NY_BRUTE_H
/* NyLeve contains LesserBrutes. Keep the low projectile bits available
 * for existing lighting and effects. Zero owner denotes pre-R99 saves. */
enum { ROCKET_OWNER_SHIFT=12, ROCKET_TICKS=7*60 };
static int ny_rocket(Campaign *c,const ActorState *s,const int32_t *target,
                     const Player *player,int side){
    unsigned slot=(unsigned)(s-c->states);
    int radius=c->map->actors[slot].radius;
    int32_t muzzle[3],delta[3],f[3],right[3],up[3];
    SceneCamera aim={.yaw=s->yaw};
    scene_axes(&aim,f,right,up);
    /* StillFire alternates hands. GutShot fires twice from the low port. */
    for(int k=0;k<3;k++){
        int offset=120*f[k]+(side?70*side:55)*right[k]+(side?40:0)*up[k];
        muzzle[k]=s->position[k]+offset*radius/(100*4096);
    }
    if(!ny_clear_path(c,s->position,muzzle))return 0;
    int distance=(int)sqrt((double)ny_delta(muzzle,target,delta));
    if(player && pawn_skill(c,c->map->actors+slot)>1){
        int ticks=(int)((int64_t)distance*60*65536/(700*c->map->unit_scale_q16));
        if(ticks>60)ticks=60;
        for(int k=0;k<3;k++)delta[k]+=(int)((int64_t)player->velocity[k]*ticks/65536);
        distance=(int)sqrt((double)delta[0]*delta[0]+(double)delta[1]*delta[1]+(double)delta[2]*delta[2]);
    }
    if(!distance || (player && ny_friend_in_lane(c,s,muzzle,delta,distance)))return 0;
    for(unsigned i=6;i<12;i++){
        CampaignProjectile *p=c->projectiles+i;
        if(p->life)continue;
        *p=(CampaignProjectile){.life=ROCKET_TICKS,.damage=21,
            .charged=NY_ROCKET|((slot+1)<<ROCKET_OWNER_SHIFT)};
        for(int k=0;k<3;k++){
            p->position[k]=muzzle[k]*65536;
            p->velocity[k]=(int32_t)((int64_t)delta[k]*c->map->unit_scale_q16*700/(distance*60));
        }
        if(player)ny_report(c,slot,target);
        ny_voice(c,ACTOR_BRUTE,3,muzzle);
        return 1;
    }
    return 0;
}
static void ny_push(Player *p,const int32_t *dir,int distance,int speed){
    if(!distance)return;
    if(dir[1]>0)p->grounded=0;
    for(int k=0;k<3;k++)
        p->velocity[k]+=(int32_t)((int64_t)dir[k]*speed*p->scale/(distance*60));
}
static int ny_splash(Campaign *c,const int32_t *at,const int32_t *point,int body,
                     int radius,int damage,int32_t *v,int *distance){
    int d=ny_delta(at,point,v);
    if(d>=(radius+body)*(radius+body) || !ny_clear_path(c,at,point))return 0;
    *distance=(int)sqrt((double)d);
    return *distance<=body?damage:(damage*(radius+body-*distance)+radius/2)/radius;
}
static void ny_explode(Campaign *c,Player *p,CampaignProjectile *shot,const int32_t *at){
    unsigned owner=(shot->charged&~NY_ROCKET)>>ROCKET_OWNER_SHIFT;
    unsigned skill=owner && owner<=c->map->actor_count?pawn_skill(c,c->map->actors+owner-1):c->skill;
    int radius=(int)((50+45*skill)*c->map->unit_scale_q16/65536);
    int32_t target[3],v[3];int dist=0;
    shot->life=0;
    for(int j=0;j<3;j++)target[j]=p->position[j]/65536;
    int damage=ny_splash(c,at,target,17*p->scale/65536,radius,shot->damage,v,&dist);
    if(damage){
        enemy_hit(c,p,damage,skill);
        ny_push(p,v,dist,500*damage/(int)shot->damage);
    }
    /* The shooter is immune to flight contact only, not its own blast. */
    for(unsigned j=0;j<c->blocker_count;j++){
        unsigned i=c->blockers[j];
        const ActorDef *a=c->map->actors+i;
        ActorState *s=c->states+i;
        if(!s->enabled || s->used || s->phase==LOOT_RELEASED ||
           !(a->type==ACTOR_BREAKABLE || a->type==ACTOR_STEEL || ny_pawn(a->type)))continue;
        damage=ny_splash(c,at,s->position,a->radius,radius,shot->damage,v,&dist);
        if(damage){
            /* Pawn.TakeDamage caps same-class damage at 35 percent. */
            if(a->type==ACTOR_BRUTE && s->health>0)damage=damage*35/100;
            damage_from(c,i,damage,s->position,at,OTHER_DAMAGE);
            if(a->type==ACTOR_NALI && owner && owner<=c->map->actor_count)
                ny_frighten(c,i,(int)owner-1);
        }
    }
    spawn_fx(c,ACTOR_EXPLOSION,42,180,at);
    position_cue(c,CUE_NY,16,at);
}
static void ny_rocket_tick(Campaign *c,Player *p,CampaignProjectile *shot,
                           const int32_t *from,const int32_t *to){
    SceneHit h;unsigned door,best=65537,fraction;
    if(scene_trace(&c->map->scene,from,to,&h))best=h.fraction;
    if(movers_trace(&c->movers,from,to,&h,&door) && h.fraction<best)best=h.fraction;
    ActorDef body={.radius=17*p->scale/65536,.height=39*p->scale/65536};
    ActorState player={0};
    for(int k=0;k<3;k++)player.position[k]=p->position[k]/65536;
    if(cylinder_fraction(&body,&player,from,to,&fraction) && fraction<best)best=fraction;
    unsigned owner=(shot->charged&~NY_ROCKET)>>ROCKET_OWNER_SHIFT;
    for(unsigned j=0;j<c->blocker_count;j++){
        unsigned i=c->blockers[j];
        const ActorDef *a=c->map->actors+i;
        const ActorState *s=c->states+i;
        if(i+1==owner || !s->enabled || s->used || s->phase==LOOT_RELEASED ||
           (ny_pawn(a->type) && s->health<=0))continue;
        int k;
        for(k=0;k<3;k++){
            int r=k==1?a->height:a->radius;
            if(abs(from[k]-s->position[k])>r+abs(to[k]-from[k]))break;
        }
        if(k==3 && cylinder_fraction(a,s,from,to,&fraction) && fraction<best)best=fraction;
    }
    if(best<=65536 || !shot->life){
        /* Back off one fraction unit so cover tests start on the near side. */
        int32_t at[3];
        int t=best?(int)best-1:0;
        for(int k=0;k<3;k++)at[k]=from[k]+(to[k]-from[k])*t/65536;
        ny_explode(c,p,shot,at);
    }else{
        for(int k=0;k<3;k++)shot->position[k]+=shot->velocity[k];
        /* Cap trail occupancy so a volley cannot crowd out its explosions. */
        unsigned age=ROCKET_TICKS-shot->life;
        if(age%(4+age/24)==0){
            unsigned free_slots=0;
            for(int j=0;j<32;j++)free_slots+=!c->effects[j].life;
            if(free_slots>16)spawn_fx(c,FX_SMOKE_ALT,34,52,from);
        }
    }
}
#endif
