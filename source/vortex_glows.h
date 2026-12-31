#ifndef VORTEX_GLOWS_H
#define VORTEX_GLOWS_H
/* Vortex2 only. The PC corona is a screen-sized, tinted lens sprite.
 * Trace at the emitter, then place the lens independently of its mount. */
typedef struct { uint16_t slot,export_id,color;uint8_t radius,mask; } CoronaDef;
typedef struct { int16_t p[3];uint16_t radius; } LampDef;
#include "../prebuilt/vortex_glows.h"
#include "../prebuilt/nyleve_glows.h"
#include "vortex_glow_trace.h"
enum { NY_CORONAS=sizeof(ny_coronas)/sizeof(*ny_coronas), CORONA_COUNT=sizeof(corona_defs)/sizeof(*corona_defs),
       LAMP_COUNT=sizeof(lamp_defs)/sizeof(*lamp_defs), GLOW_LIMIT=16,
       MAT_LAMPS=42, MAT_ARC=FLASH_ARC_MATERIAL };
static int glow_textures[2];
static unsigned glow_last_tick;
static uint8_t corona_fade[NY_CORONAS>CORONA_COUNT?NY_CORONAS:CORONA_COUNT],lamp_fade[LAMP_COUNT];
/* Capturable in emulator checks without adding another diagnostics page. */
static volatile unsigned glow_mask,glow_lamps,glow_arcs;
static void glow_init(void){
    if(!effect_texture_ready)return;
    for(unsigned i=0;i<2;i++){
        int id;
        glGenTextures(1,&id);
        glBindTexture(0,id);
        if(tracked_texture(GL_RGB8_A5,64,64,TEXGEN_TEXCOORD,glow_masks[i],NULL)
           && glAssignColorTable(0,effect_texture))glow_textures[i]=id;
        else glDeleteTextures(1,&id);
    }
    glBindTexture(0,0);
}

typedef struct {
    int32_t f[3],r[3],u[3];
    unsigned remaining;
} GlowView;
static int glow_depth(const GlowView *view,const int32_t point[3]){
    int d=0,x=0,y=0;
    for(int k=0;k<3;k++){
        int a=point[k]-retail_camera.position[k];
        d+=a*view->f[k];x+=a*view->r[k];y+=a*view->u[k];
    }
    d/=4096;
    if(d<48 || d>bsp_scene.far_clip || abs(x)>d*4100 || abs(y)>d*2680)return 0;
    return d;
}
/* Bring an embedded bulb just in front of its own face along the eye ray.
 * Never displace the projected center sideways. */
static void glow_front(int32_t point[3],int depth,int offset){
    if(offset>depth/3)offset=depth/3;
    int amount=offset*4096/depth;
    for(int k=0;k<3;k++)point[k]+=(retail_camera.position[k]-point[k])*amount/4096;
}
static int glow_clear(const int32_t point[3],int owner){
    SceneHit hit;unsigned actor;
    if(current_map?scene_trace(&bsp_scene,retail_camera.position,point,&hit):!glow_world_clear(&bsp_scene,retail_camera.position,point))return 0;
    return !movers_trace_opaque(&campaign.movers,retail_camera.position,point,&hit,&actor)
        || (int)actor==owner;
}
/* PC-style lens persistence. The emitter still needs line of sight to
 * gain brightness. Only the residual image survives a blocked ray. */
typedef struct {
    int32_t p[3];
    int depth,radius,mask,alpha,color,residual;
    unsigned score,bit;
} GlowCandidate;
static GlowCandidate candidates[GLOW_LIMIT];
static unsigned candidate_count;
static void glow_offer(const int32_t p[3],int depth,int radius,int mask,int alpha,
                       int color,int residual,unsigned bit){
    if(alpha<1)return;
    unsigned score=alpha*(unsigned)radius*256/depth;
    if(bit&glow_mask)score+=score/8;
    unsigned j=candidate_count;
    if(j==GLOW_LIMIT && score<=candidates[j-1].score)return;
    if(j<GLOW_LIMIT)candidate_count++;
    else j--;
    while(j && score>candidates[j-1].score){
        candidates[j]=candidates[j-1];
        j--;
    }
    candidates[j]=(GlowCandidate){{p[0],p[1],p[2]},depth,radius,mask,alpha,color,residual,score,bit};
}
static void glow_draw(GlowView *view,const int32_t p[3],int depth,int radius,int mask,int alpha,int color,int residual){
    if(!view->remaining || !glow_textures[mask] || alpha<1)return;
    /* A flat sprite at bulb depth cuts into its own ceiling. Move the
     * lens along the view ray until its bright inner half clears the
     * mount, scaling by the same fraction to preserve screen size.
     * Keep foreground depth testing and fog from the source position. */
    const int32_t *eye=retail_camera.position;
    int rise=abs(p[1]-eye[1]);
    int core=radius>depth/3?depth/3:radius;
    int shift=core*4096/(2*rise+core);
    if(shift<512)shift=512;
    if(shift>2304)shift=2304;
    /* Project the short afterimage into the foreground so the same wall
     * that triggered decay cannot instantly depth-kill the entire quad. */
    if(residual && depth>128)shift=4096-128*4096/depth;
    int available=depth-bsp_scene.near_clip-5;
    if(available<=0)shift=0;
    else if(shift*depth>available*4096)shift=available*4096/depth;
    int32_t lens[3];
    for(int k=0;k<3;k++)lens[k]=p[k]+(eye[k]-p[k])*shift/4096;
    radius=(radius*(4096-shift)+2048)/4096;
    sprite_quad(lens,radius,glow_textures[mask],alpha,color,64,object_fog(p));
    view->remaining--;
}
static void glow_arc(GlowView *view,const int16_t *a,const int16_t *b,int owner){
    /* Stretch the lens along the discharge. Shared cross-sections keep
     * the halo continuous while allowing partial visibility behind walls. */
    static const int v[4]={6,14,18,26};
    int x=0,y=0;
    for(int k=0;k<3;k++){
        x+=(b[k]-a[k])*view->r[k];
        y+=(b[k]-a[k])*view->u[k];
    }
    x/=4096;y/=4096;
    int length=abs(x)>abs(y)?abs(x)+3*abs(y)/8:abs(y)+3*abs(x)/8;
    if(length<40)return;
    int32_t edge[4][3],side[3];
    for(int k=0;k<3;k++)side[k]=(view->u[k]*x-view->r[k]*y)/length;
    unsigned visible=0;
    int depth=0;
    for(int j=0;j<4;j++){
        for(int k=0;k<3;k++)edge[j][k]=(a[k]*(3-j)+b[k]*j)/3;
        if(!j)continue;
        int32_t mid[3];
        for(int k=0;k<3;k++)mid[k]=(edge[j-1][k]+edge[j][k])/2;
        int d=glow_depth(view,mid);
        if(!d)continue;
        glow_front(mid,d,22);
        if(!glow_clear(mid,owner))continue;
        visible|=1u<<j;
        if(!depth || d<depth)depth=d;
    }
    if(!visible)return;
    int width=depth<960?depth/4:240;
    for(int k=0;k<3;k++)side[k]=side[k]*width/4096;
    for(int j=0;j<4;j++)glow_front(edge[j],depth,22);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(0,glow_textures[1]);
    glColor(RGB15(14,17,31));
    glPolyFmt(object_fog(edge[1])|POLY_ALPHA(arc_power(campaign.ticks))|POLY_CULL_NONE|POLY_ID(8+fx_polygons-FX_BASE));
    glBegin(GL_QUADS);
    for(int j=1;j<=3 && view->remaining;j++){
        if(!(visible&(1u<<j)) || !fx_reserve(1,4))continue;
        for(int i=0;i<4;i++){
            int at=j-(i<2),sign=(i==1 || i==2)?1:-1;
            const int32_t *p=edge[at];
            glTexCoord2t16(sign>0?64*16:0,v[at]*32);
            glVertex3v16(p[0]+sign*side[0],p[1]+sign*side[1],p[2]+sign*side[2]);
        }
        view->remaining--;
        glow_arcs++;
    }
    glEnd();
}
/* Resolve visibility once, before world selection. Only the visible
 * shortlist needs geometry. Arcs are submitted after material discovery. */
static __attribute__((noinline)) unsigned glow_prepare(void){
    candidate_count=glow_lamps=glow_arcs=0;
    if(!glow_textures[0] || !glow_textures[1])return 0;
    static unsigned generation;
    if(generation!=scene_generation || campaign.ticks<glow_last_tick){
        generation=scene_generation;
        glow_mask=0;
        memset(corona_fade,0,sizeof(corona_fade));
        memset(lamp_fade,0,sizeof(lamp_fade));
    }
    unsigned delta=campaign.ticks-glow_last_tick;
    glow_last_tick=campaign.ticks;
    if(delta>5)delta=5;
    GlowView view;
    scene_axes(&retail_camera,view.f,view.r,view.u);
    for(unsigned i=0;i<(current_map?NY_CORONAS:CORONA_COUNT);i++){
        const CoronaDef *def=(current_map?ny_coronas:corona_defs)+i;
        if(def->slot>=loaded_map.actor_count)continue;
        const ActorDef *light=loaded_map.actors+def->slot;
        if(light->export_index!=def->export_id)continue;
        int32_t p[3]={light->position[0],light->position[1],light->position[2]};
        int depth=glow_depth(&view,p);
        int level=corona_fade[i];
        /* Test the visible face of recessed fixtures instead of tracing
         * into the mounting surface. Depth still clips the billboard. */
        if(depth)glow_front(p,depth,current_map?3:12);
        int clear=depth && glow_clear(p,-1);
        corona_fade[i]=level=lens_step(level,clear,delta,20);
        if(!depth || !level)continue;

        unsigned fade=lens_gain(level,20);
        fade=fade*lens_gain(bsp_scene.far_clip-depth,1024)/256;
        fade=fade*lens_gain(depth-48,128)/256;
        int alpha=(fade*30+128)/256;
        glow_offer(p,depth,(depth-12)*def->radius/137,def->mask,alpha,def->color,!clear,1u<<i);
    }
    if(!current_map){
        /* A fixture can survive even if its own surface batch was trimmed. */
        for(unsigned i=0;i<LAMP_COUNT;i++){
            const LampDef *lamp=lamp_defs+i;
            int32_t p[3]={lamp->p[0],lamp->p[1],lamp->p[2]};
            int d=glow_depth(&view,p);
            if(!d || d>=3600){lamp_fade[i]=0;continue;}
            /* Lamp anchors are the centres of solid fittings. Trace to
             * the near face of their bounding box plus a rounding margin. */
            int span=1;
            for(int k=0;k<3;k++){
                int n=abs(p[k]-retail_camera.position[k]);
                if(n>span)span=n;
            }
            glow_front(p,d,(lamp->radius+4)*d/span+2);
            int clear=glow_clear(p,-1);
            lamp_fade[i]=lens_step(lamp_fade[i],clear,delta,16);
            if(!lamp_fade[i])continue;
            int radius=lamp->radius*6+d/18;
            if(radius>d/4)radius=d/4;
            unsigned fade=lens_gain(lamp_fade[i],16)*lens_gain(3600-d,1200)/256;
            int alpha=(14*fade+128)/256;
            glow_offer(p,d,radius,1,alpha,RGB15(31,23,17),!clear,0);
        }
    }
    unsigned demand=candidate_count;
    if(!current_map){
        demand+=3; /* static lower deck arc */
        for(unsigned j=0;j<visible_mover_count;j++){
            const MoverDef *m=&loaded_map.movers[visible_movers[j]];
            if(m->count>=2 && loaded_map.mover_triangles[m->first].material==MAT_ARC)demand+=3;
        }
    }
    return demand>GLOW_LIMIT?GLOW_LIMIT:demand;
}
static void glow_pass(unsigned materials,unsigned geometry,unsigned vertices){
    if(!glow_textures[0] || !glow_textures[1])return;
    GlowView view;
    scene_axes(&retail_camera,view.f,view.r,view.u);
    /* Existing effects have first claim. Spend only otherwise idle slots. */
    view.remaining=GLOW_LIMIT;
    while(view.remaining && (geometry+fx_polygons+view.remaining>SCENE_DRAW_LIMIT ||
          vertices+fx_vertices+4*view.remaining>SCENE_VERTEX_LIMIT ||
          fx_polygons+view.remaining>fx_limit || fx_vertices+4*view.remaining>224))view.remaining--;
    if(!current_map){
        for(unsigned j=0;j<visible_mover_count && view.remaining;j++){
            const MoverDef *m=&loaded_map.movers[visible_movers[j]];
            if(m->count<2 || loaded_map.mover_triangles[m->first].material!=MAT_ARC)continue;
            const int16_t *t=campaign.movers.triangles[m->first];
            const int16_t *q=campaign.movers.triangles[m->first+1];
            int16_t a[3],b[3];
            for(int k=0;k<3;k++){
                a[k]=(t[k]+t[k+3])/2;
                b[k]=(t[k+6]+q[k+6])/2;
            }
            glow_arc(&view,a,b,m->actor);
        }
        if(materials&2){
            /* Centerline of the static crossed strips on the lower deck. */
            static const int16_t a[]={-10056,-5425,2295},b[]={-9459,-4697,2295};
            glow_arc(&view,a,b,-1);
        }
    }
    glow_mask=0;
    for(unsigned i=0;i<candidate_count && view.remaining;i++){
        const GlowCandidate *c=candidates+i;
        glow_draw(&view,c->p,c->depth,c->radius,c->mask,c->alpha,c->color,c->residual);
        if(c->bit)glow_mask|=c->bit;
        else glow_lamps++;
    }
}
#endif
