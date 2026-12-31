/* Vortex AlarmPoints take priority. Timers, hit reactions and attack
 * windows are all stored in ActorState so a save cannot replay a hit. */
static void sk_start(Campaign *c,ActorState *s,int phase){
    s->phase=phase;
    s->timer=c->ticks;
}
static void sk_pair(Campaign *c,const ActorDef *a,ActorState *s,const int32_t *target,const Player *player){
    int slots[2],n=0;
    for(int i=6;i<12 && n<2;i++)if(!c->projectiles[i].life)slots[n++]=i;
    if(n<2)return;
    SceneCamera facing={.yaw=s->yaw};
    int32_t f[3],r[3],up[3],start[2][3],v[3];
    scene_axes(&facing,f,r,up);
    for(int j=0;j<2;j++){
        for(int k=0;k<3;k++)
            start[j][k]=s->position[k]+(f[k]+(j?-r[k]:r[k]))*9*a->radius/(10*4096);
        start[j][1]+=a->height*2/5;
        if(!ny_clear_path(c,s->position,start[j]))return;
    }
    int dist=(int)sqrt((double)ny_delta(start[0],target,v));
    if(!dist)return;
    int speed=pawn_skill(c,a)==3?880:800;
    if(pawn_skill(c,a)){
        int ticks=(int)((int64_t)dist*60*65536/(speed*c->map->unit_scale_q16));
        if(ticks>60)ticks=60;
        for(int k=0;k<3;k++)v[k]+=(int)((int64_t)player->velocity[k]*ticks/65536);
        dist=(int)sqrt((double)v[0]*v[0]+(double)v[1]*v[1]+(double)v[2]*v[2]);
        if(!dist)return;
    }
    for(int j=0;j<2;j++){
        CampaignProjectile *shot=c->projectiles+slots[j];
        *shot=(CampaignProjectile){.life=420,.damage=16,.charged=SK_BOLT};
        for(int k=0;k<3;k++){
            shot->position[k]=start[j][k]*65536;
            shot->velocity[k]=(int32_t)((int64_t)v[k]*speed*c->map->unit_scale_q16/(60*dist));
        }
        /* Second wrist adds 400 Unreal yaw units. */
        int x=v[0],z=v[2];
        v[0]=(16372*x+628*z)/16384;
        v[2]=(-628*x+16372*z)/16384;
    }
}
static int sk_step(Campaign *c,const ActorDef *a,ActorState *s,int x,int z,int speed){
    int len=(int)sqrt((double)x*x+(double)z*z);
    if(!len)return 0;
    int step=(int)((int64_t)speed*c->map->unit_scale_q16/(60*65536));
    int32_t dir[3]={x,0,z};
    return ny_step(c,a,s,dir,len,step);
}
static void sk_combat(Campaign *c,unsigned i,Player *p){
    const ActorDef *a=c->map->actors+i;
    ActorState *s=c->states+i;
    int phase=s->phase;
    unsigned age=c->ticks-s->timer;
    if(!phase && (c->ticks+i)%6)return;
    int32_t target[3],v[3];
    for(int k=0;k<3;k++)target[k]=p->position[k]/65536;
    int dist=(int)sqrt((double)ny_delta(s->position,target,v));
    int reach=a->radius+57*p->scale/65536;
    int visible=p->health>0 && dist<=(a->data[3]?a->data[3]:2500*p->scale/65536)
                && ny_clear_path(c,s->position,target);
    if(visible){
        ny_face(s,v);
        ny_remember(c,i,target);
    }
    if(phase==SK_HIT || phase==SK_HEAD){
        if(age<12)return;
        if(visible && dist>reach && random_value(c)%4<=pawn_skill(c,a)){
            sk_start(c,s,SK_DODGE_L+(random_value(c)&1));return;
        }
    }else if(phase>=SK_CLAW && phase<=SK_DODGE_R){
        AttackClip clip=sk_attack(phase);
        unsigned duration=attack_end(clip);
        if(age<duration){
            if(!visible)return;
            int damage=0;
            int notify=(clip.first && age==attack_notify(clip,clip.first)) ||
                       (clip.second && age==attack_notify(clip,clip.second));
            if(phase==SK_CLAW && notify)damage=pawn_skill(c,a)==3?17:14;
            if(phase==SK_SPIN && notify)damage=pawn_skill(c,a)==3?20:16;
            if(phase==SK_LUNGE && s->last_sound!=-3){
                int r=a->radius+17*p->scale/65536;
                if((int64_t)v[0]*v[0]+(int64_t)v[2]*v[2]<=r*r && abs(v[1])<=a->height+39*p->scale/65536){
                    damage=30;s->last_sound=-3;
                }else if(age<=28)sk_step(c,a,s,v[0],v[2],500);
            }
            if(damage && dist<=reach){
                enemy_hit(c,p,damage,pawn_skill(c,a));
                ny_push(p,v,dist,phase==SK_LUNGE?600:phase==SK_CLAW?damage*9:damage*10);
                position_cue(c,CUE_IMPACT,0,s->position);
            }
            if(phase>=SK_STRAFE_L){
                int side=(phase==SK_STRAFE_L || phase==SK_DODGE_L)?1:-1;
                if(!sk_step(c,a,s,-side*v[2],side*v[0],phase>=SK_DODGE_L?230:160)
                   && phase>=SK_DODGE_L)sk_start(c,s,SK_READY);
            }
            if(notify && phase>=SK_FIRE && phase<=SK_STRAFE_R)
                sk_pair(c,a,s,target,p);
            return;
        }
    }else if(phase==SK_READY && age<9)return;
    if(!visible){
        EnemyMemory *m=ny_memory(c,i);
        if(m && m->expires && p->health>0){
            if(phase!=SK_HUNT || !((c->ticks+i)%3))ny_search(c,i);
        }else if(phase && phase!=SK_READY)sk_start(c,s,SK_READY);
        return;
    }
    if(!phase)position_cue(c,CUE_ALERT,0,s->position);
    s->last_sound=-1;
    unsigned roll=random_value(c)%100;
    if(dist<=reach){
        int wet=c->water_zones && ((c->water_zones>>campaign_zone(&c->map->scene,s->position))&1);
        unsigned chance=phase==SK_SPIN?30:phase==SK_CLAW?70:50;
        sk_start(c,s,wet || roll<chance?SK_SPIN:SK_CLAW);
    }else if(dist<reach+140*p->scale/65536 && roll<70)
        sk_start(c,s,SK_LUNGE);
    else if((phase==SK_FIRE && roll>=(pawn_skill(c,a)?50u:37u)) || phase==SK_READY)
        sk_start(c,s,SK_STRAFE_L+(random_value(c)&1));
    else sk_start(c,s,SK_FIRE);
}
