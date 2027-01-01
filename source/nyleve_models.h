#ifndef NYLEVE_MODELS_H
#define NYLEVE_MODELS_H
#include "render_policy.h"
/* The map pack lives only during NyLeve. Shared triangle streams retain
 * original UV seams. Offsets into the pose bank are local to the pack. */
typedef struct {
    uint32_t commands,pose;
    uint16_t slot,export_id,words,faces,vertices,stride,frames,radius;
} NyModel;
_Static_assert(sizeof(NyModel)==24,"NyLeve descriptor");
enum { NY_CAPACITY=NY_COUNT+3+47 };
/* Only one map renders at a time. Every accepted instance overwrites
 * its selection, including a return to the original full-detail mesh. */
_Static_assert(PROP_INSTANCE_COUNT<=NY_CAPACITY,"shared enemy queue");
static EnemyRequest threats[NY_CAPACITY];
static const EnemyMesh *reduced_mesh[NY_CAPACITY];
static unsigned enemy_candidates,enemy_missed;
static int accept_enemy(const EnemyRequest *r){
    enemy_candidates++;
    if(r->level==ENEMY_SKIP){enemy_missed++;prop_omitted+=r->faces;return 0;}
    const EnemyMesh *lod=r->level?r->levels+r->level-1:NULL;
    reduced_mesh[r->instance]=lod;
    prop_polygons+=r->faces;prop_points+=r->vertices;
    if(r->level==ENEMY_MEDIUM || r->level==ENEMY_COMPACT)lod_medium++;
    if(r->level==ENEMY_LOW || r->level==ENEMY_MINIMUM)lod_far++;
    return 1;
}
static const EnemyMesh *ny_enemy_lods(const NyModel *m){
    /* Match shared streams, including runtime factory copies. Never
     * index an unrelated pose if the model pack changes. */
    if(m->commands==24284 && m->stride==233 && m->faces==438)return brute_lods;
    if(m->commands==3512 && m->stride==100 && m->faces==196)return tentacle_lods;
    if(m->commands==19088 && m->stride==135 && m->faces==269)return manta_lods;
    return NULL;
}
typedef struct {
    int wood_texture,spike_texture;
    uint16_t state[NY_CAPACITY];
    unsigned count;
    NyModel models[NY_CAPACITY];
    uint16_t commands[NY_COMMANDS/2];
    int16_t poses[NY_POSES/6][3],attacks[EXTRA_POINTS][3];
    uint8_t tent[TENT_FRAMES][TENT_STRIDE][3];
    int16_t tent_scratch[TENT_STRIDE][3];
    ModelProbe lights[NY_CAPACITY];
    uint64_t zones[NY_CAPACITY];
    SightRay rays[NY_CAPACITY][2];
    uint16_t list[NY_CAPACITY],rank[NY_CAPACITY];
    uint8_t retained[NY_CAPACITY];
} NyBank;
static NyBank *ny_bank;
static uint8_t *map_scratch(void){
    static uint8_t *storage;
    if(!storage)storage=malloc(sizeof(NyBank)>MAP_SCRATCH_BYTES?sizeof(NyBank):MAP_SCRATCH_BYTES);
    return storage;
}
#include "../prebuilt/rabbit135/chunk.h"
enum { NY_FISH_BASE=25, NY_EXTRA_FISH=5, NY_TEXTURES=NY_SKINS+1+NY_EXTRA_FISH };
static int ny_textures[NY_TEXTURES];
static void ny_release(void){
    if(ny_bank)glDeleteTextures(NY_TEXTURES,ny_textures);
    ny_bank=NULL;ny_ready=0;
}
static int ny_load(void){
    FILE *f=fopen("nitro:/maps/nyleve.models","rb");
    if(!f)return 0;
    NyBank *bank=ny_bank=(NyBank *)map_scratch();
    if(!bank){fclose(f);return 0;}
    memset(bank,0,sizeof(*bank));
    glGenTextures(NY_TEXTURES,ny_textures);
    glBindTexture(0,ny_textures[NY_SKINS]);
    if(!tracked_texture(GL_RGB16,32,32,TEXGEN_TEXCOORD,rabbit_skin,NULL) ||
       !tracked_palette(16,rabbit_skin+512))goto fail;
    /* Palette matching compares live source addresses. Stage every skin in
     * a distinct part of the unused pose bank, outside DTCM, until all
     * uploads have finished. The pose read then recycles the whole area. */
    _Static_assert((NY_SKINS+NY_EXTRA_FISH)*2080<=NY_POSES,"NyLeve upload staging");
    if(fread(bank->poses,2080,NY_SKINS,f)!=NY_SKINS)goto fail;
    /* Replace the shared single fish tile and append the other five. */
    FILE *fish=fopen("nitro:/maps/fish.bin","rb");
    if(!fish)goto fail;
    uint8_t *tiles=(uint8_t *)bank->poses;
    int complete=fread(tiles+NY_FISH_BASE*2080,2080,1,fish)==1 &&
        fread(tiles+NY_SKINS*2080,2080,NY_EXTRA_FISH,fish)==NY_EXTRA_FISH;
    fclose(fish);
    if(!complete)goto fail;
    for(unsigned i=0;i<NY_SKINS+NY_EXTRA_FISH;i++){
        const uint8_t *data=tiles+2080*i;
        glBindTexture(0,ny_textures[i+(i>=NY_SKINS)]);
        if(!tracked_texture(GL_RGB16,64,64,TEXGEN_TEXCOORD,data,NULL) ||
           !tracked_palette(16,data+2048))goto fail;
    }
    if(fread(bank->models,sizeof(NyModel),NY_COUNT,f)!=NY_COUNT ||
       fread(bank->commands,1,NY_COMMANDS,f)!=NY_COMMANDS ||
       fread(bank->poses,1,NY_POSES,f)!=NY_POSES)goto fail;
    for(unsigned i=0;i<NY_COUNT;i++){
        const NyModel *m=bank->models+i;
        if(m->slot>=loaded_map.actor_count || loaded_map.actors[m->slot].export_index!=m->export_id ||
           !m->frames || m->pose>=NY_POSES || m->commands>=NY_COMMANDS ||
           (unsigned)m->frames*m->stride>(NY_POSES-m->pose)/6 ||
           m->words>(NY_COMMANDS-m->commands)/2)goto fail;
    }
    bank->count=NY_COUNT;
    for(unsigned i=0;i<NY_COUNT;i++){
        const NyModel *m=bank->models+i;
        const ActorDef *a=loaded_map.actors+m->slot;
        bank->state[i]=m->slot;
        /* WoodFragments uses the full-size wooden box skin, including
         * when the source was a barrel. Resolve it before loot swaps. */
        if((a->type==ACTOR_TENTACLE || (a->type==ACTOR_BREAKABLE && a->data[12]==20)) && m->words){
            unsigned skin=bank->commands[m->commands/2]>>4;
            if(skin>=NY_SKINS)goto fail;
            if(a->type==ACTOR_TENTACLE)bank->spike_texture=ny_textures[skin];
            else bank->wood_texture=ny_textures[skin];
        }
        if(a->type!=ACTOR_SCHOOL && a->type!=ACTOR_SWARM)continue;
        if(a->type==ACTOR_SCHOOL && bank->commands[m->commands/2]>>4!=NY_FISH_BASE)goto fail;
        for(int j=0;j<a->data[7];j++){
            if(bank->count>=NY_CAPACITY)goto fail;
            unsigned n=j?bank->count++:i;
            if(j)bank->models[n]=*m;
            bank->state[n]=loaded_map.actor_count+a->data[11]+j;
        }
    }
    for(unsigned i=0;i<loaded_map.actor_count;i++){
        const ActorDef *a=loaded_map.actors+i;
        if(!ny_pawn(a->type) || a->data[15]!=NY_FACTORY)continue;
        if(bank->count>=NY_CAPACITY)goto fail;
        unsigned j=0;
        while(j<NY_COUNT && bank->models[j].slot!=a->data[10])j++;
        if(j==NY_COUNT)goto fail;
        bank->state[bank->count]=i;
        NyModel *spawn=&bank->models[bank->count++];
        *spawn=bank->models[j];spawn->slot=i;spawn->export_id=a->export_index;
    }
    fclose(f);
    f=fopen("nitro:/maps/combat.bin","rb");
    if(!f){ny_release();return 0;}
    if(fread(bank->attacks,1,sizeof(bank->attacks),f)!=sizeof(bank->attacks))goto fail;
    if(fread(bank->tent,1,sizeof(bank->tent),f)!=sizeof(bank->tent))goto fail;
    fclose(f);return 1;
fail:
    fclose(f);ny_release();return 0;
}
static int ny_fragment_texture(unsigned owner,int wood){
    if(!current_map || !ny_ready || !ny_bank)return 0;
    if(wood)return ny_bank->wood_texture;
    for(unsigned i=0;i<NY_COUNT;i++){
        const NyModel *m=ny_bank->models+i;
        if(m->slot==owner && m->words){
            unsigned skin=ny_bank->commands[m->commands/2]>>4;
            return skin<NY_SKINS?ny_textures[skin]:0;
        }
    }
    return 0;
}
// Retain the source state index while borrowing the pickup mesh and skin.
static const NyModel *ny_display_model(NyBank *bank,unsigned i){
    const NyModel *base=bank->models+i;
    if(campaign.states[bank->state[i]].phase!=LOOT_RELEASED)return base;
    unsigned model=loaded_map.actors[base->slot].data[14];
    return model<NY_COUNT?bank->models+model:base;
}
static int ny_pickup(unsigned slot){
    int type=loaded_map.actors[slot].type;
    return type==ACTOR_RESERVE_AMMO || (type>=ACTOR_HEALTH && type<=ACTOR_WEAPON_POWERUP) || campaign.role[slot]>=ROLE_FLARE;
}
static __attribute__((noinline,target("arm"))) void ny_select(unsigned budget,unsigned vertices,
        unsigned borrow,unsigned polys,unsigned points,uint64_t zones){
    int32_t f[3],r[3],u[3];
    scene_axes(&retail_camera,f,r,u);
    unsigned candidates=0;
    int vertical=scene_vertical_tangent();
    NyBank *bank=ny_bank;
    for(unsigned i=0;i<bank->count;i++){
        const NyModel *m=ny_display_model(bank,i);
        const ActorState *a=campaign.states+ny_bank->state[i];
        int previous=bank->retained[i];bank->retained[i]=0;
        int carcass=loaded_map.actors[m->slot].type==ACTOR_SCHOOL && a->phase==NY_DEAD;
        if((a->used && !carcass) || !a->enabled || (loaded_map.actors[m->slot].flags&ACTOR_HIDDEN))continue;
        int d=0,x=0,y=0;
        for(int j=0;j<3;j++){
            int v=a->position[j]-retail_camera.position[j];
            d+=v*f[j];x+=v*r[j];y+=v*u[j];
        }
        int radius=m->radius*7/4+3;
        d>>=12;x>>=12;y>>=12;
        if(RENDER_CPU_CULL){
            if(d+radius<bsp_scene.near_clip || d-radius>bsp_scene.far_clip ||
               abs(x)*4096>(d+radius)*3825+radius*4096 ||
               abs(y)*4096>(d+radius)*vertical+radius*4096)continue;
            int moving=pushable(loaded_map.actors+m->slot) || campaign.role[m->slot]==ROLE_BODY || a->phase==LOOT_RELEASED || loaded_map.actors[m->slot].type>=ACTOR_BRUTE;
            if(!moving && bsp_scene.node_mask && d>1300 && !(bsp_scene.node_mask[256+(i>>3)]&(1u<<(i&7)))){
                prop_occlusion_culled++;continue;
            }
            int32_t e[3]={radius,radius,radius};
            if(!bank->zones[i] || moving)bank->zones[i]=scene_box_zones(&bsp_scene,a->position,e);
            if(bank->zones[i] && (!(zones&bank->zones[i]) ||
                !scene_model_visible(&bsp_scene,&retail_camera,a->position,e,bank->zones[i]))){
                prop_portal_culled++;continue;
            }
            if(behind_cover(a->position,e)){prop_occlusion_culled++;continue;}
        }
        int rank=d+abs(x)/2+abs(y)/2-radius;
        if(ny_pickup(m->slot))rank-=100;
        if(ny_pawn(loaded_map.actors[m->slot].type) && a->health>0)rank-=160;
        if(previous)rank-=64;
        rank=rank<0?0:rank;
        unsigned k=candidates++;
        while(k && bank->rank[k-1]>rank){
            bank->rank[k]=bank->rank[k-1];bank->list[k]=bank->list[k-1];k--;
        }
        bank->rank[k]=rank;bank->list[k]=i;
    }
    unsigned enemies=0,ordinary=0;
    for(unsigned k=0;k<candidates;k++){
        unsigned i=bank->list[k];
        const NyModel *m=ny_display_model(bank,i);
        /* World occlusion and priority both precede the loan. A cheap
         * center ray and an extremity keep tall vegetation on the skyline. */
        const int32_t *p=campaign.states[ny_bank->state[i]].position;
        if(RENDER_CPU_CULL && bank->rank[k]>160 &&
           !clear_sight(&bank->rays[i][0],p)){
            int32_t tip[3]={p[0],p[1]+m->radius,p[2]};
            if(!clear_sight(&bank->rays[i][1],tip)){
                prop_occlusion_culled++;continue;
            }
        }
        const ActorDef *def=loaded_map.actors+m->slot;
        const ActorState *state=campaign.states+bank->state[i];
        if(state->health>0 && ((def->type>=ACTOR_BRUTE && def->type<=ACTOR_MANTA) ||
            (def->type==ACTOR_SCHOOL && !def->data[10]))){
            threats[enemies++]=(EnemyRequest){ny_enemy_lods(m),i,m->faces,m->vertices,0};
        }else bank->list[ordinary++]=i;
    }
    /* The existing protected prefix is never on loan. Spend extra world
     * slots on keeping threats present, then cap optional detail upgrades. */
    prop_lod_saved=enemy_allocate(threats,enemies,budget,vertices,borrow,160,polys,points);
    unsigned selected=0;
    for(unsigned j=0;j<enemies;j++){
        if(!accept_enemy(threats+j))continue;
        unsigned i=threats[j].instance;
        bank->retained[i]=1;
        bank->list[ordinary+selected++]=i;
    }
    polys+=prop_polygons;points+=prop_points;
    unsigned credit=borrow<64?borrow:64;
    for(unsigned k=0;k<ordinary;k++){
        unsigned i=bank->list[k];
        const NyModel *m=ny_display_model(bank,i);
        if(!model_fits(polys+m->faces,points+m->vertices,budget,vertices,credit)){
            prop_omitted+=m->faces;continue;
        }
        polys+=m->faces;points+=m->vertices;
        prop_polygons+=m->faces;prop_points+=m->vertices;
        reduced_mesh[i]=NULL;
        bank->list[visible_prop_count++]=i;bank->retained[i]=1;
    }
    memmove(bank->list+visible_prop_count,bank->list+ordinary,selected*sizeof(*bank->list));
    visible_prop_count+=selected;
    lod_near=visible_prop_count-lod_medium-lod_far;
}
#include "../prebuilt/nyleve_trim.h"
/* Reserve complete models in selection, as in Vortex. Decide which strip
 * ends are safe only after selecting the current animation frame. */
static __attribute__((noinline,target("arm"))) const uint8_t *ny_trim(
        const NyModel *m,const ActorState *state,const int16_t (*pose)[3]){
    if(!RENDER_CPU_CULL || !backface_enabled)return NULL;
    const unsigned char *mask=ny_strip_mask(m);
    if(!mask)return NULL;
    static CharacterPlan plan;
    int distance=0;
    for(int k=0;k<3;k++){
        plan.eye[k]=retail_camera.position[k]-state->position[k];
        if(abs(plan.eye[k])>distance)distance=abs(plan.eye[k]);
    }
    if(distance<=2*(int)m->radius+bsp_scene.near_clip)return NULL;
    /* Invert the same model-to-world rotation used below. */
    int angle=state->yaw-8192;
    int x=plan.eye[0],z=plan.eye[2],co=cosLerp(angle),si=sinLerp(angle);
    plan.eye[0]=(co*x+si*z)>>12;
    plan.eye[2]=(co*z-si*x)>>12;
    CharacterStream stream={ny_bank->commands+m->commands/2,m->words,m->vertices};
    plan_strips(&plan,&stream,mask,pose,distance);
    prop_polygons-=plan.faces;
    prop_points-=plan.vertices;
    return plan.vertices?plan.trim:NULL;
}
static __attribute__((noinline,target("arm"))) void ny_draw(void){
    glEnable(GL_TEXTURE_2D);
    for(unsigned k=0;k<visible_prop_count;k++){
        unsigned i=ny_bank->list[k];
        const NyModel *m=ny_display_model(ny_bank,i);
        const int32_t *p=campaign.states[ny_bank->state[i]].position;
        unsigned frame=m->frames==1?0:(campaign.ticks/7+i)%m->frames;
        const ActorState *state=campaign.states+ny_bank->state[i];
        int pawn=ny_pawn(loaded_map.actors[m->slot].type);
        int type=loaded_map.actors[m->slot].type;
        unsigned fish_skin=0;
        if(type==ACTOR_SCHOOL && m->frames==16){
            const FlockRoute *route=campaign.flock+(ny_bank->state[i]-loaded_map.actor_count);
            fish_skin=route->skin;
            if(state->phase==NY_DEAD)frame=0;
            else if(state->phase==NY_DROP)frame=(state->timer&1?8:0)+(campaign.ticks/24+i)%8;
            else frame=(route->cycle+((campaign.ticks+m->slot)%3)*route->rate)/200%8;
        }
        /* The resident eight entries sample the four Flying poses twice. */
        if(type==ACTOR_SWARM && m->frames==8)frame=((campaign.ticks/2+i)%4)*2;
        if(type==ACTOR_BIRD && m->frames>1){
            if(state->phase==NY_DEAD || state->phase==NY_RECOVER)frame=0;
            else if(loaded_map.actors[m->slot].data[7] && state->phase==NY_MOVE)
                frame=(campaign.ticks/3+i)%m->frames;
        }
        if(pawn && type!=ACTOR_TENTACLE && m->frames>=32){
            unsigned age=campaign.ticks-state->timer;
            AttackClip attack=ny_attack(type,state->phase);
            frame=(campaign.ticks/6+i)&7;
            if(type==ACTOR_BRUTE && state->phase==NY_ALARM_WAIT &&
               (unsigned)state->last_sound<loaded_map.actor_count){
                const ActorDef *node=loaded_map.actors+state->last_sound;
                unsigned elapsed=age+node->data[8];
                AttackClip fire=ny_attack(type,NY_LEFT);
                if(node->data[10] && elapsed>=ALARM_TWEEN && elapsed<ALARM_TWEEN+attack_end(fire))
                    frame=16+attack_sample(fire,elapsed-ALARM_TWEEN,8);
            }else if(type==ACTOR_NALI && state->phase==NY_CRINGE)
                frame=16+((campaign.ticks+60-state->timer)/6)%8;
            else if(type==ACTOR_NALI && state->phase==NY_FLEE)frame=8+(campaign.ticks/4)%8;
            else if(type==ACTOR_NALI && (state->phase==NY_IDLE || state->phase==NY_FADE))
                frame=state->phase==NY_FADE?(age/25)%8:(campaign.ticks/14)%8;
            else if(attack.frames){
                unsigned base=ny_melee_clip(state->phase) && m->frames>=40?32:16;
                frame=base+attack_sample(attack,age,8);
            }
            else if(ny_tactical_phase(state->phase) || state->phase==NY_MOVE || (state->phase==NY_HUNT && type!=ACTOR_TENTACLE) || state->phase==NY_PATROL ||
               state->phase==NY_DODGE || state->phase==NY_ALARM){
                if(type==ACTOR_BRUTE)frame=8+brute_cycle(campaign.ticks,ny_bank->state[i],state->phase)*8/100;
                else frame+=8;
            }
            else if(state->phase==NY_DROP)frame=31;
            else if(state->phase==NY_DEAD)frame=24+(age>=35?7:age/5);
        }
        const int16_t (*pose)[3]=ny_bank->poses+m->pose/6+frame*m->stride;
        if(type==ACTOR_RABBIT && m->stride==RABBIT_STRIDE){
            pose=ny_bank->attacks+RABBIT_BASE+rabbit_frame(state,campaign.ticks)*RABBIT_STRIDE;
            pose=pose_transition(scene_generation,ny_bank->state[i],campaign.ticks,
                                 state->phase,state->timer,pose,m->stride);
        }
        if(type==ACTOR_TENTACLE && m->stride==TENT_STRIDE){
            TentPose t=tent_pose(state->phase,campaign.ticks-state->timer,campaign.ticks+i);
            tent_unpack(ny_bank->tent_scratch,ny_bank->tent,t);
            pose=pose_transition(scene_generation,ny_bank->state[i],campaign.ticks,
                                 t.clip,t.clip==141?0:state->timer,ny_bank->tent_scratch,TENT_STRIDE);
        }else if(pawn && type!=ACTOR_NALI && state->health>0 && m->frames>=32){
            unsigned group=frame/8;
            int extra=ny_extra_pose(type,state->phase,m->stride);
            if(extra>=0){
                unsigned sample=extra==BRUTE_FIGHTER?0:frame%8;
                pose=ny_bank->attacks+extra+sample*m->stride;
                group=5+extra;
            }
            pose=pose_transition(scene_generation,ny_bank->state[i],campaign.ticks,
                                 group,group>=2?state->timer:0,pose,m->stride);
        }
        unsigned color=model_light(ny_bank->lights+i,&bsp_scene,&lighting,p,campaign.ticks,
                                   ny_pickup(m->slot)?12:7);
        if(state->phase==LOOT_RELEASED && loaded_map.actors[ny_bank->models[i].slot].data[13]==LOOT_FLASHLIGHT)
            color=RGB15(14,29,31);
        int fading=type==ACTOR_NALI && state->phase==NY_FADE && campaign.ticks-state->timer>=486;
        if(fading)color=RGB15(31,31,31);
        int lift=0;
        if(pawn && state->phase==NY_DEAD && type!=ACTOR_TENTACLE)
            lift=corpse_offset(pose,m->stride,6);
        if(type==ACTOR_TENTACLE && state->phase==NY_DROP)
            lift=corpse_offset(pose,m->stride,4);
        MeshLight field={.base=color};
        if(!fading && flashes.count){
            int32_t origin[3]={p[0],p[1]+lift,p[2]};
            mesh_lights(&field,&flashes,&bsp_scene,p,origin,m->radius*7/4+3,color);
        }
        int scale_y=4096;
        glPushMatrix();glTranslate3f32(p[0],p[1]+lift,p[2]);
        if(pawn && state->health>0){
            /* Recoil uses the impact lifetime without changing attack timers. */
            for(unsigned k=0;k<32;k++){
                const CampaignDebris *hit=campaign.debris+k;
                if(hit->life && hit->kind==4 && hit->owner==m->slot){
                    mesh_rotate(&field,0,hit->life*(hit->position[1]/65536>p[1]?80:40));
                    break;
                }
            }
        }
        if(type==ACTOR_FRUIT){
            int growth=fruit_amount(loaded_map.actors+m->slot,state,campaign.ticks);
            scale_y=1024+growth*3072/29;
            glScalef32(4096,scale_y,4096);
        }
        if(type==ACTOR_SEAWEED)mesh_rotate(&field,2,sinLerp((campaign.ticks*63+i*1103)&32767)/6);
        if((type==ACTOR_BIRD && state->phase==NY_DEAD) ||
           (type==ACTOR_SCHOOL && (state->phase==NY_DROP || state->phase==NY_DEAD)))
            mesh_rotate(&field,2,state->phase==NY_DEAD && (i&1)?-8192:8192);
        if(pawn || type==ACTOR_BIRD || type==ACTOR_RABBIT || type==ACTOR_SCHOOL || type==ACTOR_SWARM)mesh_rotate(&field,1,8192-state->yaw);
        if(type==ACTOR_FLYING_BODY && state->phase==NY_MOVE)mesh_rotate(&field,0,(campaign.ticks-state->timer)*667);
        if(campaign.role[m->slot]==ROLE_BODY && state->timer>campaign.ticks &&
           state->timer-campaign.ticks<=10)mesh_rotate(&field,2,(state->timer-campaign.ticks)*54);
        glColor(field.base);
        const EnemyMesh *lod=reduced_mesh[i];
        const uint16_t *cmd=lod?lod->stream.data:ny_bank->commands+m->commands/2;
        const uint16_t *end=cmd+(lod?lod->stream.words:m->words);
        /* Full-mesh backface masks use a different strip topology. */
        const uint8_t *trim=pawn && !lod?ny_trim(m,state,pose):NULL;
        int last=-1;
        while(cmd<end){
            int key=*cmd++,count=(int16_t)*cmd++;
            unsigned tail=0;
            if(trim){
                int head=*trim++;
                tail=*trim++;
                cmd+=head*2;
                count-=head+(int)tail;
                if(!count)continue;
            }
            if(key!=last){
                glBindTexture(0,ny_textures[fish_skin?NY_SKINS+fish_skin:(unsigned)key>>4]);
                glTexParameter(0,TEXGEN_TEXCOORD|(ny_cutout(key)?GL_TEXTURE_COLOR0_TRANSPARENT:0));
                int alpha=key&8?18:31;
                if(fading){
                    unsigned elapsed=campaign.ticks-state->timer-486;
                    alpha=elapsed>=33?1:31-(int)(elapsed*30/33);
                }
                glPolyFmt(object_fog(p)|POLY_ALPHA(alpha)|POLY_CULL_NONE|POLY_ID(fading?22:key&8?23:0));
                last=key;
            }
            glBegin(count>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
            for(int j=abs(count);j;j--){
                const int16_t *v=pose[*cmd++];
                if(field.count)glColor(mesh_color(&field,&flashes,v[0],v[1]*scale_y/4096,v[2]));
                unsigned uv=*cmd++;
                glTexCoord2t16((uv&255)*4,(uv>>8)*4);
                glVertex3v16(v[0],v[1],v[2]);
            }
            glEnd();
            cmd+=tail*2;
        }
        glPopMatrix(1);
    }
}
#endif
