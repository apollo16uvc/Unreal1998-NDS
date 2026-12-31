#include "scene.h"
#include "render_options.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef __NDS__
#include <nds.h>
#define SCENE_HOT ITCM_CODE
#else
#define SCENE_HOT
#endif

void scene_reset(const Scene *s, SceneCamera *c) {
    *c=(SceneCamera){.yaw=s->yaw,.pitch=s->pitch};
    memcpy(c->position,s->spawn,sizeof(c->position));
}
/* Export maps UE (X,Y,Z) to (X,Z,-Y), with DS yaw = 8192 - UE yaw/2.
 * For a viewer facing UE +X the right axis is UE +Y, hence DS -Z.
 * Keep this basis shared by projection, visibility, motion and sound. */
void scene_axes(const SceneCamera *c, int32_t f[3], int32_t r[3], int32_t u[3]) {
#ifdef __NDS__
    /* Several passes and spatial audio request the same orientation.
     * A projectile or another camera simply replaces the last entry. */
    static struct { int valid,yaw,pitch; int32_t f[3],r[3],u[3]; } last;
    if(last.valid && last.yaw==c->yaw && last.pitch==c->pitch){
        memcpy(f,last.f,sizeof(last.f));memcpy(r,last.r,sizeof(last.r));memcpy(u,last.u,sizeof(last.u));
        return;
    }
    int32_t sy=sinLerp(c->yaw),cy=cosLerp(c->yaw),sp=sinLerp(c->pitch),cp=cosLerp(c->pitch);
    f[0]=sy*cp/4096; f[1]=sp; f[2]=-cy*cp/4096;
    r[0]=-cy; r[1]=0; r[2]=-sy;
    u[0]=-sy*sp/4096; u[1]=cp; u[2]=cy*sp/4096;
    last.valid=1;last.yaw=c->yaw;last.pitch=c->pitch;
    memcpy(last.f,f,sizeof(last.f));memcpy(last.r,r,sizeof(last.r));memcpy(last.u,u,sizeof(last.u));
#else
    float yaw=c->yaw*(6.283185307f/32768),pitch=c->pitch*(6.283185307f/32768);
    float sy=sinf(yaw),cy=cosf(yaw),sp=sinf(pitch),cp=cosf(pitch);
    f[0]=(int32_t)(sy*cp*4096); f[1]=(int32_t)(sp*4096); f[2]=(int32_t)(-cy*cp*4096);
    r[0]=(int32_t)(-cy*4096); r[1]=0; r[2]=(int32_t)(-sy*4096);
    u[0]=(int32_t)(-sy*sp*4096); u[1]=(int32_t)(cp*4096); u[2]=(int32_t)(cy*sp*4096);
#endif
}
static SCENE_HOT int open_volume(const Scene *s,const int32_t p[3],int radius,const int32_t box[3]) {
    if (!s->plane_count) return s->root_outside;
    struct Work { int node, outside,parent; } stack[128];
    unsigned top=1,work=0;
    stack[0]=(struct Work){0,s->root_outside,0};
    while (top) {
        struct Work w=stack[--top];
        if (w.node<0) {
            if(w.outside)continue;
            if(box && s->plane_hulls) {
                unsigned index=s->plane_hulls[w.parent];
                if(index==65535)continue;
                const SceneHull *h=&s->hulls[index];int separated=0;
                for(int j=0;j<3;j++)if(p[j]+box[j]<=h->bounds.low[j] || p[j]-box[j]>=h->bounds.high[j])separated=1;
                if(separated)continue;
                for(unsigned i=h->first;i<h->first+h->count;i++) {
                    const SceneHullPlane *plane=scene_hull_plane(s,i);int64_t distance=-(int64_t)plane->distance*16384,extent=0;
                    for(int j=0;j<3;j++){distance+=(int64_t)plane->normal[j]*p[j];extent+=(int64_t)abs(plane->normal[j])*box[j];}
                    if(distance>=extent){separated=1;break;}
                }
                if(separated)continue;
            }
            return 0;
        }
        if ((unsigned)w.node>=s->plane_count || ++work>s->plane_count*2) return 0;
        const ScenePlane *n=&s->planes[w.node];
        int32_t distance=-n->distance*16384;
        for (int j=0;j<3;j++) distance+=n->normal[j]*p[j];
        int back=w.outside && !n->csg,front=w.outside || n->csg;
        int32_t extent=radius>=0 ? radius*16384 : 0;
        if (box) for (int j=0;j<3;j++) extent+=abs(n->normal[j])*box[j];
        if(box && s->plane_hulls)extent=extent*11/10;
        if (top+2>128) return 0;
        if (distance<=extent) stack[top++]=(struct Work){n->back,back,w.node};
        if (distance>=-extent) stack[top++]=(struct Work){n->front,front,w.node};
    }
    return 1;
}
int scene_open(const Scene *s,const int32_t p[3],int radius) { return open_volume(s,p,radius,NULL); }
int scene_box_open(const Scene *s,const int32_t p[3],const int32_t box[3]) { return open_volume(s,p,-1,box); }
SCENE_HOT int scene_trace(const Scene *s, const int32_t start[3], const int32_t end[3], SceneHit *hit) {
    struct Work { int node,outside,face,sign; unsigned low,high; } stack[128];
    unsigned top=1,work=0;
    stack[0]=(struct Work){s->plane_count ? 0 : -1,s->root_outside,-1,1,0,65536};
    /* Most BSP nodes descend on the same subsegment. Recompute only
     * an endpoint whose split fraction actually changed. */
    unsigned lo=0,hi=65536;
    int32_t a[3]={start[0],start[1],start[2]},b[3]={end[0],end[1],end[2]};
    while (top) {
        struct Work w=stack[--top];
        if (w.node<0) {
            if (w.outside) continue;
            hit->fraction=w.low;
            for (int j=0;j<3;j++) {
                int64_t delta=(int64_t)(end[j]-start[j])*w.low;
                hit->position[j]=start[j]+(int32_t)((delta+(delta<0 ? -32768 : 32768))/65536);
                hit->normal[j]=w.face<0 ? 0 : s->planes[w.face].normal[j]*w.sign;
            }
            return 1;
        }
        if ((unsigned)w.node>=s->plane_count || ++work>s->plane_count*2 || top+2>128) return 0;
        const ScenePlane *p=&s->planes[w.node];
        if(lo!=w.low){
            lo=w.low;
            for(int j=0;j<3;j++)a[j]=start[j]+(int32_t)((int64_t)(end[j]-start[j])*lo/65536);
        }
        if(hi!=w.high){
            hi=w.high;
            for(int j=0;j<3;j++)b[j]=start[j]+(int32_t)((int64_t)(end[j]-start[j])*hi/65536);
        }
        int32_t d[2]={
            p->normal[0]*a[0]+p->normal[1]*a[1]+p->normal[2]*a[2]-p->distance*16384,
            p->normal[0]*b[0]+p->normal[1]*b[1]+p->normal[2]*b[2]-p->distance*16384
        };
        int near=d[0]>0,far=d[1]>0;
        int child[2]={p->back,p->front};
        int outside[2]={w.outside && !p->csg,w.outside || p->csg};
        if (near==far) {
            w.node=child[near]; w.outside=outside[near]; stack[top++]=w;
        } else {
            int64_t numerator=(int64_t)d[0]*(w.high-w.low),denominator=(int64_t)d[0]-d[1];
#ifdef __NDS__
            unsigned middle=w.low+(unsigned)div64_64(numerator,denominator);
#else
            unsigned middle=w.low+(unsigned)(numerator/denominator);
#endif
            if (middle>w.high) middle=w.high;
            stack[top++]=(struct Work){child[far],outside[far],w.node,near ? 1 : -1,middle,w.high};
            stack[top++]=(struct Work){child[near],outside[near],w.face,w.sign,w.low,middle};
        }
    }
    return 0;
}
/* Alpha/masked/invisible structural faces cannot prove opaque occlusion.
 * Cache conservative plane hazards; map replacement explicitly invalidates. */
static unsigned char occlusion_checked[4096],occlusion_unsafe[4096];
static const ScenePlane *occlusion_planes;
static const SceneFace *occlusion_faces;
static const uint8_t *occlusion_flags;
static unsigned occlusion_triangle_count,occlusion_plane_count;
/* Most surfaces are opaque. Index exceptions once so the first proof for
 * each plane does not scan every primitive. Overflow uses the full scan. */
enum { MAX_HAZARDS=1024 };
static uint16_t hazard_ids[MAX_HAZARDS];
static unsigned hazard_count;
static const SceneFace *facing_faces;
static int32_t facing_origin[3];
void scene_occlusion_reset(void){occlusion_planes=NULL;facing_faces=NULL;}
static int opaque_plane(const Scene *s,unsigned id) {
    if(!s->faces || !s->flags || id>=32768)return 0;
    if(occlusion_planes!=s->planes || occlusion_faces!=s->faces || occlusion_flags!=s->flags || occlusion_triangle_count!=s->triangle_count || occlusion_plane_count!=s->plane_count){
        memset(occlusion_checked,0,sizeof(occlusion_checked));memset(occlusion_unsafe,0,sizeof(occlusion_unsafe));
        hazard_count=0;
        for(unsigned t=0;t<s->triangle_count;t++)if(s->flags[t]&14){
            if(hazard_count==MAX_HAZARDS || t>UINT16_MAX){hazard_count=MAX_HAZARDS+1;break;}
            hazard_ids[hazard_count++]=(uint16_t)t;
        }
        occlusion_planes=s->planes;occlusion_faces=s->faces;occlusion_flags=s->flags;occlusion_triangle_count=s->triangle_count;occlusion_plane_count=s->plane_count;
    }
    unsigned byte=id/8,bit=1u<<(id%8);
    if(occlusion_checked[byte]&bit)return !(occlusion_unsafe[byte]&bit);
    occlusion_checked[byte]|=(unsigned char)bit;const ScenePlane *p=&s->planes[id];
    unsigned count=hazard_count>MAX_HAZARDS?s->triangle_count:hazard_count;
    for(unsigned i=0;i<count;i++){
        unsigned t=hazard_count>MAX_HAZARDS?i:hazard_ids[i];
        if(!(s->flags[t]&14))continue;
        const SceneFace *f=scene_face(s,t);
        for(int sign=-1;sign<=1;sign+=2){
            if(abs(p->distance-sign*f->distance)>16)continue;
            int match=1;for(int j=0;j<3;j++)if(abs(p->normal[j]-sign*f->normal[j])>32)match=0;
            if(match){occlusion_unsafe[byte]|=(unsigned char)bit;return 0;}
        }
    }
    return 1;
}
/* A solid leaf is the intersection of its root-to-leaf half spaces.
 * Its shadow from an external eye is convex. If all eight AABB corners have
 * a strict segment intersection with this SAME cell, every point of the box
 * is occluded. Shrinking by four model units excludes numerical boundary hits. */
int scene_box_occluded(const Scene *s,const int32_t eye[3],const int32_t center[3],const int32_t extent[3]) {
    for(int j=0;j<3;j++)if(extent[j]<0)return 0;
    SceneHit hit;
    if(!s->plane_count || !scene_open(s,eye,0) || !scene_trace(s,eye,center,&hit) || hit.fraction>=65528)return 0;
    int32_t point[3];for(int j=0;j<3;j++)point[j]=hit.position[j]-hit.normal[j]*2/16384;
    uint16_t ids[128];int8_t signs[128];unsigned count=0;int node=0,outside=s->root_outside;
    while(node>=0) {
        if((unsigned)node>=s->plane_count || count>=128)return 0;
        const ScenePlane *p=&s->planes[node];int64_t d=-(int64_t)p->distance*16384;
        for(int j=0;j<3;j++)d+=(int64_t)p->normal[j]*point[j];
        int side=d>0;ids[count]=(uint16_t)node;signs[count++]=(int8_t)(side ? -1 : 1);
        outside=side ? outside || p->csg : outside && !p->csg;node=side ? p->front : p->back;
    }
    if(outside)return 0;
    for(unsigned i=0;i<count;i++)if(!opaque_plane(s,ids[i]))return 0;
    int64_t start[128];
    for(unsigned i=0;i<count;i++) {
        const ScenePlane *p=&s->planes[ids[i]];int64_t a=-(int64_t)p->distance*16384;
        for(int j=0;j<3;j++)a+=(int64_t)p->normal[j]*eye[j];
        start[i]=a*signs[i]+65536;
    }
    for(unsigned corner=0;corner<8;corner++) {
        unsigned enter=0,exit=65536;
        for(unsigned i=0;i<count;i++) {
            const ScenePlane *p=&s->planes[ids[i]];int64_t b=-(int64_t)p->distance*16384,a=start[i];
            for(int j=0;j<3;j++)b+=(int64_t)p->normal[j]*(center[j]+(corner&(1u<<j) ? extent[j] : -extent[j]));
            b=b*signs[i]+65536;
            if(a>0 && b>0)return 0;
            if(a>0){unsigned t=(unsigned)(a*65536/(a-b))+1;if(t>enter)enter=t;}
            else if(b>0){int64_t t=(-a)*65536/(b-a)-1;if(t<0)return 0;if((unsigned)t<exit)exit=(unsigned)t;}
            if(enter+8>=exit)return 0;
        }
        if(enter>=65528 || enter+8>=exit)return 0;
    }
    return 1;
}
void scene_tick(const Scene *s, SceneCamera *c, int forward, int strafe, int vertical, int turn, int look) {
    if (c->paused) return;
    c->yaw=(c->yaw-turn)&32767; /* Right input increases UE yaw. */
    c->pitch+=look;
    if (c->pitch>8192) c->pitch=8192;
    if (c->pitch< -8192) c->pitch=-8192;
    if (!forward && !strafe && !vertical) return;
    int32_t f[3],r[3],u[3];
    scene_axes(c,f,r,u);
    int32_t delta[3];
    int directions=!!forward+!!strafe+!!vertical;
    int step=directions>1 ? s->step*(directions==2 ? 181 : 148)/256 : s->step;
    for (int j=0;j<3;j++) delta[j]=(f[j]*forward+r[j]*strafe)*step/4096;
    delta[1]+=vertical*step;
    /* Axis separation allows wall sliding. Steps stay smaller than the radius. */
    for (int j=0;j<3;j++) {
        int32_t candidate[3];
        memcpy(candidate,c->position,sizeof(candidate));
        candidate[j]+=delta[j];
        if (scene_open(s,candidate,s->radius)) c->position[j]=candidate[j];
    }
}
typedef struct { int32_t normal[3], distance; } ClipPlane;
static int vertical_slope=701;
int scene_vertical_tangent(void) { return vertical_slope*4096/1000; }
void scene_set_view_height(unsigned height) { vertical_slope=(701*(int)height+191)/192; }
/* ARM946E-S has CLZ. Descendants need only the planes still intersecting
 * their parent, usually zero or one. Never pass a zero mask to CLZ. */
static inline int32_t support(const int16_t low[3],const int16_t high[3],const int32_t n[3]) {
    return n[0]*(n[0]>=0?high[0]:low[0]) +
           n[1]*(n[1]>=0?high[1]:low[1]) +
           n[2]*(n[2]>=0?high[2]:low[2]);
}
static inline int in_frustum(const int16_t low[3],const int16_t high[3],const ClipPlane clip[6],unsigned mask) {
    while(mask) {
        unsigned i=31u-__builtin_clz(mask);
        const ClipPlane *p=clip+i;
        if(support(low,high,p->normal)<p->distance)return 0;
        mask^=1u<<i;
    }
    return 1;
}
static inline int classify_box(const SceneTree *box,const ClipPlane clip[6],unsigned mask) {
    unsigned remaining=mask;
    while(remaining) {
        unsigned i=31u-__builtin_clz(remaining);
        const ClipPlane *p=clip+i;
        if(support(box->low,box->high,p->normal)<p->distance)return -1;
        if(support(box->high,box->low,p->normal)>=p->distance)mask^=1u<<i;
        remaining^=1u<<i;
    }
    return (int)mask;
}
static int proximity(const SceneTree *n, const int32_t p[3]) {
    int distance=0;
    for (int j=0;j<3;j++) distance+=p[j]<n->low[j] ? n->low[j]-p[j] : p[j]>n->high[j] ? p[j]-n->high[j] : 0;
    return distance;
}
/* Conservative screen-rectangle propagation through original zone portals.
 * Rectangles overestimate the clipped polygons. No wall/door occlusion is
 * assumed; uncertain near-plane cases expand to the whole viewport. */
typedef struct {int x0,y0,x1,y1;} PortalRect;
enum { PORTAL_HIDDEN, PORTAL_CLIPPED, PORTAL_FULL };
typedef struct {int32_t normal[4][3];int visibility;} PortalClip;
static PortalClip model_portal_clips[64];
static const Scene *model_scene;
static SceneCamera model_camera;
static uint64_t model_visible_zones;
static SCENE_HOT uint64_t scene_portal_rects_seeded(const Scene *s,const SceneCamera *c,PortalRect rects[64],uint64_t seeds) {
    for(unsigned i=0;i<64;i++)rects[i]=(PortalRect){-240,-180,240,180};
    if(!s->plane_zones || !s->triangle_zones || !s->tree_zones || !s->portals ||
       !s->portal_count || s->portal_count>256 || !s->plane_count || s->zone_count>64)return UINT64_MAX;
    int node=0,zone=0;unsigned work=0;
    while(node>=0 && (unsigned)node<s->plane_count && ++work<=s->plane_count) {
        const ScenePlane *p=&s->planes[node];int64_t d=-(int64_t)p->distance*16384;
        for(int j=0;j<3;j++)d+=(int64_t)p->normal[j]*c->position[j];
        int side=d>0;zone=s->plane_zones[node][side];node=side ? p->front : p->back;
    }
    if(!seeds && (!zone || zone>=64 || node>=0))return UINT64_MAX;
    typedef PortalRect Rect;
    typedef struct {Rect rect;int visible,tested;} Projection;
    Projection projected[256];
    for(unsigned i=0;i<s->portal_count;i++)projected[i].tested=0;
    unsigned known[64]={0};
    if(!seeds)seeds=UINT64_C(1)<<zone;
    for(unsigned z=1;z<64;z++)if(seeds&(UINT64_C(1)<<z))known[z]=1;
    int32_t f[3],r[3],u[3];scene_axes(c,f,r,u);
    /* Zone zero is unassigned/editor geometry: retain it conservatively. */
    uint64_t mask=seeds|1;
    for(unsigned pass=0;pass<128;pass++) {
        int changed=0;
        for(unsigned i=0;i<s->portal_count;i++) {
            const ScenePortal *portal=&s->portals[i];
            if(!known[portal->zones[0]] && !known[portal->zones[1]])continue;
            if(!projected[i].tested) {
                const ScenePortal *p=&s->portals[i];
                int depth[3],side[3],height[3],low=INT32_MAX,high=INT32_MIN;
                Rect box={INT32_MAX,INT32_MAX,INT32_MIN,INT32_MIN};
                for(int a=0;a<3;a++) {
                    depth[a]=side[a]=height[a]=0;
                    for(int j=0;j<3;j++) {
                        int d=p->points[a*3+j]-c->position[j];
                        depth[a]+=f[j]*d;side[a]+=r[j]*d;height[a]+=u[j]*d;
                    }
                    if(depth[a]<low)low=depth[a];
                    if(depth[a]>high)high=depth[a];
                }
                projected[i].visible=0;projected[i].tested=1;
                if(high< -8192 || low>s->far_clip*4096)continue;
                if(low<=s->near_clip*4096)box=(Rect){-240,-180,240,180};
                else for(int a=0;a<3;a++) {
#ifdef __NDS__
                    int x=div64((int64_t)side[a]*256,depth[a]);
                    int y=div64((int64_t)height[a]*256,depth[a]);
#else
                    int x=(int)((int64_t)side[a]*256/depth[a]),y=(int)((int64_t)height[a]*256/depth[a]);
#endif
                    if(x-2<box.x0)box.x0=x-2;
                    if(x+2>box.x1)box.x1=x+2;
                    if(y-2<box.y0)box.y0=y-2;
                    if(y+2>box.y1)box.y1=y+2;
                }
                if(box.x1< -240 || box.x0>240 || box.y1< -180 || box.y0>180)continue;
                projected[i].rect=box;projected[i].visible=1;
            }
            if(!projected[i].visible)continue;
            for(int direction=0;direction<2;direction++) {
                unsigned from=s->portals[i].zones[direction],to=s->portals[i].zones[1-direction];
                if(!from || !to || !known[from])continue;
                Rect a=rects[from],b=projected[i].rect;
                Rect clip={a.x0>b.x0 ? a.x0 : b.x0,a.y0>b.y0 ? a.y0 : b.y0,a.x1<b.x1 ? a.x1 : b.x1,a.y1<b.y1 ? a.y1 : b.y1};
                if(clip.x0>clip.x1 || clip.y0>clip.y1)continue;
                if(!known[to]){rects[to]=clip;known[to]=1;mask|=UINT64_C(1)<<to;changed=1;}
                else {
                    Rect *out=&rects[to];
                    if(clip.x0<out->x0){out->x0=clip.x0;changed=1;}
                    if(clip.y0<out->y0){out->y0=clip.y0;changed=1;}
                    if(clip.x1>out->x1){out->x1=clip.x1;changed=1;}
                    if(clip.y1>out->y1){out->y1=clip.y1;changed=1;}
                }
            }
        }
        if(!changed)return mask;
    }
    return UINT64_MAX;
}
static uint64_t scene_portal_rects(const Scene *s,const SceneCamera *c,PortalRect rects[64]) {return scene_portal_rects_seeded(s,c,rects,0);}
uint64_t scene_reflection_zones(const Scene *s,const SceneCamera *c,uint64_t seeds) {
    if(!seeds)return UINT64_MAX;
    PortalRect rects[64];return scene_portal_rects_seeded(s,c,rects,seeds);
}
uint64_t scene_visible_zones(const Scene *s,const SceneCamera *c) {
    PortalRect rects[64];return scene_portal_rects(s,c,rects);
}
static SCENE_HOT int portal_box(const SceneBounds *box,const SceneCamera *c,const PortalClip clips[64],const uint8_t zones[2],uint64_t visible) {
    if(!zones[0] || !zones[1] || visible==UINT64_MAX)return 1;
    if(clips[zones[0]].visibility==PORTAL_FULL || clips[zones[1]].visibility==PORTAL_FULL)return 1;
    for(int side=0;side<2;side++) {
        if(side && zones[0]==zones[1])break;
        const PortalClip *clip=&clips[zones[side]];
        if(clip->visibility==PORTAL_HIDDEN)continue;
        int outside=0;
        for(int p=0;p<4;p++) {
            int64_t support=0;
            for(int j=0;j<3;j++) {
                int normal=clip->normal[p][j];
                support+=(int64_t)normal*((normal>=0 ? box->high[j] : box->low[j])-c->position[j]);
            }
            if(support<0){outside=1;break;}
        }
        if(!outside)return 1;
    }
    return 0;
}
uint64_t scene_box_zones(const Scene *s,const int32_t center[3],const int32_t extent[3]) {
    if(!s->plane_zones || !s->plane_count)return UINT64_MAX;
    struct Work {int node;unsigned zone;} stack[128]={{0,0}};
    unsigned top=1,work=0;uint64_t mask=0;
    while(top) {
        struct Work w=stack[--top];
        if(w.node<0){if(!w.zone || w.zone>=64)return UINT64_MAX;mask|=UINT64_C(1)<<w.zone;continue;}
        if((unsigned)w.node>=s->plane_count || ++work>s->plane_count*2 || top+2>128)return UINT64_MAX;
        const ScenePlane *p=&s->planes[w.node];int64_t distance=-(int64_t)p->distance*16384,spread=0;
        for(int j=0;j<3;j++){distance+=(int64_t)p->normal[j]*center[j];spread+=(int64_t)abs(p->normal[j])*extent[j];}
        if(distance<=spread)stack[top++]=(struct Work){p->back,s->plane_zones[w.node][0]};
        if(distance>=-spread)stack[top++]=(struct Work){p->front,s->plane_zones[w.node][1]};
    }
    return mask ? mask : UINT64_MAX;
}
int scene_model_visible(const Scene *s,const SceneCamera *c,const int32_t center[3],const int32_t extent[3],uint64_t zones) {
    if(model_scene!=s || c->yaw!=model_camera.yaw || c->pitch!=model_camera.pitch ||
       memcmp(c->position,model_camera.position,sizeof(c->position)) || (zones&1) || model_visible_zones==UINT64_MAX)return 1;
    SceneBounds box;
    for(int j=0;j<3;j++) {
        int low=center[j]-extent[j],high=center[j]+extent[j];
        if(low< -32768 || high>32767 || extent[j]<0)return 1;
        box.low[j]=(int16_t)low;box.high[j]=(int16_t)high;
    }
    uint64_t shared=zones&model_visible_zones;
    for(unsigned z=1;shared>>1;z++,shared>>=1)if(shared&2) {
        uint8_t pair[2]={(uint8_t)z,(uint8_t)z};
        if(portal_box(&box,c,model_portal_clips,pair,model_visible_zones))return 1;
    }
    return 0;
}
#include "world_occlusion.h"
SceneStats scene_visible(const Scene *s,const SceneCamera *c,uint16_t out[SCENE_DRAW_LIMIT]){
    return scene_occluded(s,c,out,NULL,NULL);
}
/* Legacy scenes without exported bounds take this cold path. */
static __attribute__((noinline)) void compute_face_bounds(const Scene *s,unsigned i,
                                                          unsigned flags,SceneBounds *b){
    const int16_t *p=s->triangles[i];
    int16_t q[5];
    if(flags&16)scene_fourth(s,i,q);
    for(int j=0;j<3;j++){
        int lo=p[j],hi=p[j];
        for(int k=1;k<3+!!(flags&16);k++){
            int v=k==3?q[j]:p[k*3+j];
            if(v<lo)lo=v;
            if(v>hi)hi=v;
        }
        b->low[j]=lo;b->high[j]=hi;
    }
}
/* A map plane may be shared by dozens of BSP fragments. One entry
 * contains the full plane index plus one, and its facing result.
 * Collisions require another dot product, never an approximate test. */
#ifdef __NDS__
static DTCM_DATA uint32_t plane_facing[256];
#else
static uint32_t plane_facing[256];
#endif
static inline int facing_eye(const Scene *s,unsigned key,const int32_t eye[3]){
    unsigned slot=key&255;
    uint32_t entry=plane_facing[slot];
    if((entry>>1)==key+1)return entry&1;
    const SceneFace *face=s->faces+key;
    int32_t d=face->normal[0]*eye[0]+face->normal[1]*eye[1]+face->normal[2]*eye[2]-face->distance*16384;
    unsigned visible=d>=-16384;
    /* The eye stays within 16 units of the anchor. Any two points in
     * that box differ by at most 32 per axis. Cache only decisions that
     * cannot flip anywhere in it, including on the -1 unit tolerance. */
    int reach=32*(abs(face->normal[0])+abs(face->normal[1])+abs(face->normal[2]));
    if(d>=reach-16384 || d< -reach-16384)
        plane_facing[slot]=((key+1)<<1)|visible;
    return visible;
}
/* One aligned load instead of chasing flags, zone pairs, face indices
 * and normals across the ARM9 data cache. Low 16 bits hold a signed
 * axial distance or the exact face key for the general plane test.
 * Directions 1..6 select signed eye components. Zero is two-sided. */
int scene_pack_culling(const Scene *s,uint32_t *records){
    if(!records || !s->faces || !s->flags || !s->triangle_zones ||
       !s->bounds || s->triangle_count>65535)return 0;
    for(unsigned i=0;i<s->triangle_count;i++){
        unsigned flags=s->flags[i],key=s->face_indices?s->face_indices[i]:i;
        const SceneFace *face=s->faces+key;
        if(key>=65535)return 0;
        unsigned dir=0;
        if(flags&2){records[i]=UINT32_MAX;continue;}
        if(!(flags&1)){
            dir=7;
            for(unsigned k=0;k<3;k++){
                if(abs(face->normal[k])!=16384 || face->normal[(k+1)%3] ||
                   face->normal[(k+2)%3])continue;
                dir=1+2*k+(face->normal[k]<0);
                key=(uint16_t)face->distance;
                break;
            }
        }
        records[i]=key|(dir<<16)|((flags&16)<<15)|
            ((uint32_t)s->triangle_zones[i][0]<<20)|((uint32_t)s->triangle_zones[i][1]<<26);
    }
    return 1;
}
SceneStats scene_occluded(const Scene *s,const SceneCamera *c,uint16_t out[SCENE_DRAW_LIMIT],
                          const uint8_t *protected_bits,const uint8_t *alpha){
    return scene_occluded_packed(s,c,out,protected_bits,alpha,NULL);
}
/* A locally near-first tree walk can visit a distant branch before the
 * wall right beside the eye. Only on overflow, rank the complete candidate
 * set. Bitsets keep IDs in mesh order within a band for strip submission. */
enum { RANK_IDS=16384, RANK_WORDS=RANK_IDS/32, RANK_BANDS=6 };
static uint32_t ranked[RANK_BANDS][RANK_WORDS];
static inline void rank_face(const Scene *s,const int32_t eye[3],const uint8_t *sampled,unsigned id){
    unsigned d=scene_box_distance(s->bounds+id,eye);
    unsigned band=0;
    if(d>=SCENE_NEAR_BAND/2){
        band=1;
        if(!sampled || !(sampled[id>>3]&(1u<<(id&7)))){
            band+=d/SCENE_NEAR_BAND;
            if(band>2 && scene_prominent(s->bounds+id,d))band=2;
            if(band>=RANK_BANDS)band=RANK_BANDS-1;
        }
    }
    ranked[band][id>>5]|=0x80000000u>>(id&31);
}

#ifdef __NDS__
__attribute__((target("arm")))
#endif
static __attribute__((noinline)) void resolve_budget(const Scene *s,const SceneCamera *c,
        const uint8_t *sampled,uint16_t *out,SceneStats *stats,unsigned limit,unsigned vertex_limit,
        const unsigned *walls,unsigned wall_count){
    for(unsigned i=0;i<stats->drawn;i++)rank_face(s,c->position,sampled,out[i]);
    stats->omitted+=stats->drawn;
    stats->omitted_source_triangles+=stats->source_triangles;
    stats->drawn=stats->vertices=stats->source_triangles=0;
    /* Occlusion proofs remain valid only if these rectangles are drawn.
     * Each was accepted within the initial budget and costs one quad. */
    for(unsigned i=0;i<wall_count;i++){
        unsigned id=walls[i],mask=0x80000000u>>(id&31);
        for(unsigned b=0;b<RANK_BANDS;b++)ranked[b][id>>5]&=~mask;
        out[stats->drawn++]=(uint16_t)id;
        stats->vertices+=4;
    }
    unsigned words=(s->triangle_count+31)>>5;
    stats->protected_count=wall_count;
    for(unsigned b=0;b<RANK_BANDS;b++){
        for(unsigned j=0;j<words;j++){
            unsigned bits=ranked[b][j];
            while(bits){
                unsigned bit=__builtin_clz(bits),id=32*j+bit;
                bits^=0x80000000u>>bit;
                unsigned n=3+!!(s->flags[id]&16);
                if(stats->drawn>=limit || stats->vertices+3>vertex_limit)goto full;
                if(stats->vertices+n>vertex_limit)continue;
                out[stats->drawn++]=(uint16_t)id;
                stats->vertices+=n;
                if(b<2)stats->protected_count++;
            }
        }
    }
full:
    stats->source_triangles=stats->vertices-2*stats->drawn;
    stats->omitted-=stats->drawn;
    stats->omitted_source_triangles-=stats->source_triangles;
}

SCENE_HOT SceneStats scene_occluded_packed(const Scene *s,const SceneCamera *c,uint16_t out[SCENE_DRAW_LIMIT],
                                    const uint8_t *protected_bits,const uint8_t *alpha,const uint32_t *records){
    if(!RENDER_CPU_CULL)records=NULL;
    WorldOcclusion oc={0};
    unsigned walls_used[WORLD_WALLS];
    int rankable=s->bounds && s->flags && s->triangle_count<=RANK_IDS;
    if(!facing_faces || facing_faces!=s->faces ||
       abs(c->position[0]-facing_origin[0])>16 ||
       abs(c->position[1]-facing_origin[1])>16 ||
       abs(c->position[2]-facing_origin[2])>16){
        memset(plane_facing,0,sizeof(plane_facing));
        memcpy(facing_origin,c->position,sizeof(facing_origin));
        facing_faces=s->faces;
    }
    int enabled=RENDER_CPU_CULL && alpha && s->bounds && s->flags && s->materials;
    model_scene=NULL;
    SceneStats stats={0};
    PortalRect rects[64];uint64_t zones=RENDER_CPU_CULL ? scene_portal_rects(s,c,rects) : UINT64_MAX;
    stats.zones=zones;
    if (!s->tree_count) return stats;
    int32_t f[3],r[3],u[3];
    scene_axes(c,f,r,u);
    PortalClip *portal_clips=model_portal_clips;
    model_scene=s;model_camera=*c;model_visible_zones=zones;
    for(unsigned z=0;z<64;z++) {
        if(!(zones&(UINT64_C(1)<<z))){portal_clips[z].visibility=PORTAL_HIDDEN;continue;}
        if(zones==UINT64_MAX){portal_clips[z].visibility=PORTAL_FULL;continue;}
        const PortalRect *q=&rects[z];PortalClip *p=&portal_clips[z];
        if(q->x0<=-240 && q->y0<=-180 && q->x1>=240 && q->y1>=180){
            p->visibility=PORTAL_FULL;continue;
        }
        p->visibility=PORTAL_CLIPPED;
        for(int j=0;j<3;j++){p->normal[0][j]=r[j]*256-f[j]*q->x0;p->normal[1][j]=f[j]*q->x1-r[j]*256;p->normal[2][j]=u[j]*256-f[j]*q->y0;p->normal[3][j]=f[j]*q->y1-u[j]*256;}
    }
    uint8_t zone_state[64];
    for(unsigned z=0;z<64;z++)zone_state[z]=(uint8_t)portal_clips[z].visibility;
    int32_t axial[7]={0};
    for(unsigned k=0;k<3;k++){
        axial[1+2*k]=1+c->position[k];
        axial[2+2*k]=1-c->position[k];
    }
    ClipPlane clip[6]={0};
    for (int j=0;j<3;j++) {
        /* 70 degree vertical FOV, 4:3 aspect. Conservative integer rounding. */
        clip[0].normal[j]=f[j]*934/1000+r[j];
        clip[1].normal[j]=f[j]*934/1000-r[j];
        clip[2].normal[j]=f[j]*vertical_slope/1000+u[j];
        clip[3].normal[j]=f[j]*vertical_slope/1000-u[j];
        clip[4].normal[j]=f[j]; clip[5].normal[j]=-f[j];
    }
    for (int i=0;i<6;i++) for (int j=0;j<3;j++) clip[i].distance+=clip[i].normal[j]*c->position[j];
    clip[4].distance+=s->near_clip*4096;
    clip[5].distance-=s->far_clip*4096;
    const unsigned limit=s->draw_limit && s->draw_limit<SCENE_DRAW_LIMIT ? s->draw_limit : SCENE_DRAW_LIMIT;
    const unsigned vertex_limit=s->draw_vertex_limit && s->draw_vertex_limit<SCENE_VERTEX_LIMIT ? s->draw_vertex_limit : SCENE_VERTEX_LIMIT;
    struct Work { uint16_t index; uint8_t mask,walls; } stack[64]={{0,63,15}};
    unsigned top=1,active=0;
    while (top) {
        struct Work work=stack[--top];
        unsigned index=work.index;
        if (index>=s->tree_count || ++stats.visited>s->tree_count) break;
        if(RENDER_CPU_CULL && s->node_mask && !(s->node_mask[index>>3]&(1u<<(index&7))))continue;
        const SceneTree *n=&s->tree[index];
        if(RENDER_CPU_CULL && s->tree_zones && !(s->tree_zones[index]&zones))continue;
        int mask=RENDER_CPU_CULL ? classify_box(n,clip,work.mask) : 0;
        if (mask<0) continue;
        unsigned walls=work.walls;
        unsigned pending=walls&active;
        while(pending){
            unsigned j=31u-__builtin_clz(pending);
            pending^=1u<<j;
            int result=shadow_box(&oc.wall[j],c->position,n->low,n->high);
            if(result>0)goto hidden_node;
            if(result<0)walls&=~(1u<<j);
        }
        if (!n->count) {
            unsigned near=n->first,far=n->right;
            if (near>=s->tree_count || far>=s->tree_count || top+2>64) break;
            if (proximity(&s->tree[near],c->position)>proximity(&s->tree[far],c->position)) {
                unsigned tmp=near; near=far; far=tmp;
            }
            stack[top++]=(struct Work){(uint16_t)far,(uint8_t)mask,(uint8_t)walls};
            stack[top++]=(struct Work){(uint16_t)near,(uint8_t)mask,(uint8_t)walls};
        } else {
            for (unsigned i=n->first;i<(unsigned)n->first+n->count && i<s->triangle_count;i++) {
                unsigned flags;
                int clipped=0;
                if(records){
                    uint32_t word=records[i];
                    if(word==UINT32_MAX)continue;
                    unsigned state=zone_state[(word>>20)&63]|zone_state[word>>26];
                    if(!state)continue;
                    clipped=state==PORTAL_CLIPPED;
                    unsigned dir=(word>>16)&7;
                    if(dir==7){
                        if(!facing_eye(s,word&65535,c->position))continue;
                    }else if(dir && axial[dir]<(int16_t)word)continue;
                    flags=(word>>15)&16;
                }else{
                    if(RENDER_CPU_CULL && s->triangle_zones){
                        const uint8_t *pair=s->triangle_zones[i];
                        unsigned state=zone_state[pair[0]]|zone_state[pair[1]];
                        if(!state)continue;
                        clipped=state==PORTAL_CLIPPED;
                    }
                    flags=s->flags?s->flags[i]:0;
                    if(flags&2)continue;
                    if(RENDER_CPU_CULL && s->faces && !(flags&1) &&
                       !facing_eye(s,s->face_indices?s->face_indices[i]:i,c->position))continue;
                }
                if (mask) {
                    const SceneBounds *bounds=s->bounds ? &s->bounds[i] : NULL;
                    SceneBounds fallback;
                    if(!bounds){
                        compute_face_bounds(s,i,flags,&fallback);
                        bounds=&fallback;
                    }
                    if(!in_frustum(bounds->low,bounds->high,clip,(unsigned)mask))continue;
                }
                if(clipped && s->bounds && !portal_box(&s->bounds[i],c,portal_clips,s->triangle_zones[i],zones))continue;
                pending=walls&active;
                if(pending){
                    const SceneBounds *b=s->bounds+i;
                    do{
                        unsigned j=31u-__builtin_clz(pending);
                        if(shadow_inside(&oc.wall[j],c->position,b))goto hidden_face;
                        pending^=1u<<j;
                    }while(pending);
                }
                unsigned vertices=flags&16 ? 4 : 3;
                if (stats.drawn<limit && stats.vertices+vertices<=vertex_limit) {
                    /* R49 never trims below 500. With a grid the stable
                     * priority partition also keeps every protected face. */
                    if(enabled && oc.count<WORLD_WALLS && stats.drawn<500 && (flags&16) &&
                       (!protected_bits || (protected_bits[i>>3]&(1u<<(i&7)))) &&
                       !alpha[s->materials[i]]){
                        walls_used[oc.count]=i;
                        add_wall(&oc,s,c,i,f);
                        active=(1u<<oc.count)-1;
                    }
                    out[stats.drawn++]=(uint16_t)i;
                    stats.vertices+=vertices;
                    stats.source_triangles+=vertices-2;
                }
                else {
                    if(rankable){
                        if(!stats.omitted)memset(ranked,0,sizeof(ranked));
                        rank_face(s,c->position,protected_bits,i);
                    }
                    stats.omitted++;stats.omitted_source_triangles+=vertices-2;
                }
                hidden_face: ;
            }
        }
        hidden_node: ;
    }
    if(stats.omitted && rankable)
        resolve_budget(s,c,protected_bits,out,&stats,limit,vertex_limit,walls_used,oc.count);
    return stats;
}
