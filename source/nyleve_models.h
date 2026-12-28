#ifndef NYLEVE_MODELS_H
#define NYLEVE_MODELS_H
/* The map pack lives only during NyLeve. Shared triangle streams retain
 * original UV seams. Offsets into the pose bank are local to the pack. */
typedef struct {
    uint32_t commands,pose;
    uint16_t slot,export_id,words,faces,vertices,stride,frames,radius;
} NyModel;
_Static_assert(sizeof(NyModel)==24,"NyLeve descriptor");
enum { NY_CAPACITY=NY_COUNT+3+47 };
typedef struct {
    uint16_t state[NY_CAPACITY];
    unsigned count;
    NyModel models[NY_CAPACITY];
    uint16_t commands[NY_COMMANDS/2];
    int16_t poses[NY_POSES/6][3];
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
static int ny_textures[NY_SKINS];
static void ny_release(void){
    if(ny_bank)glDeleteTextures(NY_SKINS,ny_textures);
    ny_bank=NULL;ny_ready=0;
}
static int ny_load(void){
    FILE *f=fopen("nitro:/maps/nyleve.models","rb");
    if(!f)return 0;
    NyBank *bank=ny_bank=(NyBank *)map_scratch();
    if(!bank){fclose(f);return 0;}
    memset(bank,0,sizeof(*bank));
    glGenTextures(NY_SKINS,ny_textures);
    /* Palette matching compares live source addresses. Stage every skin in
     * a distinct part of the unused pose bank, outside DTCM, until all
     * uploads have finished. The pose read then recycles the whole area. */
    _Static_assert(NY_SKINS*2080<=NY_POSES,"NyLeve upload staging");
    if(fread(bank->poses,2080,NY_SKINS,f)!=NY_SKINS)goto fail;
    for(unsigned i=0;i<NY_SKINS;i++){
        const uint8_t *data=(const uint8_t *)bank->poses+2080*i;
        glBindTexture(0,ny_textures[i]);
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
        if(a->type!=ACTOR_SCHOOL && a->type!=ACTOR_SWARM)continue;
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
    fclose(f);return 1;
fail:
    fclose(f);ny_release();return 0;
}
static int ny_pickup(unsigned slot){
    int type=loaded_map.actors[slot].type;
    return (type>=ACTOR_HEALTH && type<=ACTOR_WEAPON_POWERUP) || campaign.role[slot]>=ROLE_FLARE;
}
static __attribute__((noinline,target("arm"))) void ny_select(unsigned budget,unsigned vertices,
        unsigned polys,unsigned points,uint64_t zones){
    int32_t f[3],r[3],u[3];
    scene_axes(&retail_camera,f,r,u);
    unsigned candidates=0;
    int vertical=scene_vertical_tangent();
    NyBank *bank=ny_bank;
    for(unsigned i=0;i<bank->count;i++){
        const NyModel *m=bank->models+i;
        const ActorState *a=campaign.states+ny_bank->state[i];
        int previous=bank->retained[i];bank->retained[i]=0;
        if(a->used || !a->enabled || (loaded_map.actors[m->slot].flags&ACTOR_HIDDEN))continue;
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
            int moving=loaded_map.actors[m->slot].type>=ACTOR_BRUTE;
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
    for(unsigned k=0;k<candidates;k++){
        unsigned i=bank->list[k];
        const NyModel *m=bank->models+i;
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
        if(!model_fits(polys+m->faces,points+m->vertices,budget,vertices,0)){
            prop_omitted+=m->faces;continue;
        }
        polys+=m->faces;points+=m->vertices;
        prop_polygons+=m->faces;prop_points+=m->vertices;
        bank->list[visible_prop_count++]=i;bank->retained[i]=1;
    }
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
        const NyModel *m=ny_bank->models+i;
        const int32_t *p=campaign.states[ny_bank->state[i]].position;
        unsigned frame=m->frames==1?0:(campaign.ticks/7+i)%m->frames;
        const ActorState *state=campaign.states+ny_bank->state[i];
        int pawn=ny_pawn(loaded_map.actors[m->slot].type);
        int type=loaded_map.actors[m->slot].type;
        if(type==ACTOR_SCHOOL && m->frames==16)frame=(campaign.ticks/4+i)%8+(state->phase==NY_MELEE?8:0);
        if(type==ACTOR_RABBIT && m->frames==16)frame=(campaign.ticks/4+i)%8+(state->phase==NY_MOVE?8:0);
        if(pawn && m->frames>=32){
            unsigned age=campaign.ticks-state->timer;
            frame=(campaign.ticks/6+i)&7;
            if(state->phase==NY_MOVE || state->phase==NY_PATROL || state->phase==NY_HUNT ||
               state->phase==NY_DODGE || state->phase==NY_ALARM)frame+=8;
            else if(state->phase==NY_MELEE || state->phase==NY_RECOVER)frame=(m->frames>=40?32:16)+(age>=32?7:age/4);
            else if(state->phase==NY_DROP)frame=31;
            else if(state->phase==NY_ATTACK || state->phase==NY_WINDUP)frame=16+(age>=32?7:age/4);
            else if(state->phase==NY_DEAD)frame=24+(age>=35?7:age/5);
        }
        const int16_t (*pose)[3]=ny_bank->poses+m->pose/6+frame*m->stride;
        unsigned color=model_light(ny_bank->lights+i,&bsp_scene,&lighting,p,campaign.ticks,
                                   ny_pickup(m->slot)?12:7);
        if(flashes.count)color=flash_model(&flashes,&bsp_scene,p,color);
        glPushMatrix();glTranslate3f32(p[0],p[1],p[2]);
        if(pawn || type==ACTOR_BIRD || type==ACTOR_RABBIT || type==ACTOR_SCHOOL || type==ACTOR_SWARM)glRotateYi(8192-state->yaw);
        if(type==ACTOR_FLYING_BODY && state->phase==NY_MOVE)glRotateXi((campaign.ticks-state->timer)*667);
        if(campaign.role[m->slot]==ROLE_BODY && state->timer>campaign.ticks &&
           state->timer-campaign.ticks<=10)glRotateZi((state->timer-campaign.ticks)*54);
        glColor(color);
        const uint16_t *cmd=ny_bank->commands+m->commands/2,*end=cmd+m->words;
        const uint8_t *trim=pawn?ny_trim(m,state,pose):NULL;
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
                glBindTexture(0,ny_textures[key>>4]);
                glTexParameter(0,TEXGEN_TEXCOORD|(key&4?GL_TEXTURE_COLOR0_TRANSPARENT:0));
                glPolyFmt(object_fog(p)|POLY_ALPHA(key&8?18:31)|POLY_CULL_NONE|POLY_ID(key&8?23:0));
                last=key;
            }
            glBegin(count>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
            for(int j=abs(count);j;j--){
                const int16_t *v=pose[*cmd++];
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
