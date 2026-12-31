#ifndef SCENE_H
#define SCENE_H
#include <stdint.h>

#ifndef SCENE_DRAW_LIMIT
#define SCENE_DRAW_LIMIT 2048
#endif
#ifndef SCENE_VERTEX_LIMIT
#define SCENE_VERTEX_LIMIT 6144
#endif
#if SCENE_DRAW_LIMIT > 2048 || SCENE_VERTEX_LIMIT > 6144
#error Geometry budget exceeds Nintendo DS polygon or vertex RAM
#endif
/* Geometry uses a shared Q12 model coordinate space. Plane normals are Q14. */
typedef struct {
    int16_t low[3], high[3];
    uint16_t first, count, right;
} SceneTree;
typedef struct {
    int16_t normal[3], distance, back, front;
    uint8_t csg;
} ScenePlane;
typedef struct { int16_t normal[3], distance; } SceneFace;
typedef struct { int16_t low[3],high[3]; } SceneBounds;
typedef struct {uint16_t primitive;int16_t point[3],uv[2];} SceneQuad;
typedef struct {uint16_t primitive;int16_t speed;} ScenePan;
typedef struct { int16_t points[9];uint8_t zones[2]; } ScenePortal;
typedef struct { uint32_t first;uint16_t count,padding;SceneBounds bounds; } SceneHull;
typedef struct {int16_t normal[3],padding;int32_t distance;} SceneHullPlane;
typedef struct {
    const short (*triangles)[9];
    const uint16_t *colors;
    const SceneTree *tree;
    const ScenePlane *planes;
    const short (*uv)[6];
    const uint8_t *materials, *flags;
    const int16_t *pan_speeds; /* Legacy dense map compatibility. */
    const ScenePan *pan_entries;
    unsigned pan_count;
    const SceneFace *faces;
    const SceneBounds *bounds;
    unsigned triangle_count, tree_count, plane_count;
    unsigned draw_limit; /* Zero selects the compile-time maximum. */
    const uint8_t (*triangle_zones)[2],(*plane_zones)[2];
    const uint64_t *tree_zones;
    const ScenePortal *portals;
    unsigned zone_count,portal_count;
    const SceneHull *hulls;
    const SceneHullPlane *hull_planes;
    const uint16_t *plane_hulls;
    unsigned hull_count,hull_plane_count;
    int32_t spawn[3];
    int yaw, pitch, root_outside, step, radius, near_clip, far_clip, view_scale;
    unsigned draw_vertex_limit;
    const SceneQuad *quads;
    unsigned quad_count;
    const uint8_t *node_mask; /* optional cell visibility, indexed by tree node */
    const uint16_t *face_indices, *hull_plane_indices;
} Scene;
static inline const SceneFace *scene_face(const Scene *s, unsigned primitive) {
    return &s->faces[s->face_indices ? s->face_indices[primitive] : primitive];
}
static inline const SceneHullPlane *scene_hull_plane(const Scene *s, unsigned slot) {
    return &s->hull_planes[s->hull_plane_indices ? s->hull_plane_indices[slot] : slot];
}
static inline int scene_pan_speed(const Scene *s,unsigned primitive) {
    if(s->pan_speeds)return s->pan_speeds[primitive];
    unsigned lo=0,hi=s->pan_count;
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(s->pan_entries[mid].primitive<primitive)lo=mid+1;else hi=mid;}
    return lo<s->pan_count && s->pan_entries[lo].primitive==primitive?s->pan_entries[lo].speed:0;
}
/* Most planar quads need no extra vertex storage. Non-parallelograms retain
 * the exact fourth position/UV in a sorted sparse table. */
static inline void scene_fourth(const Scene *s,unsigned index,int16_t out[5]) {
    if(s->flags[index]&32) {
        unsigned low=0,high=s->quad_count;
        while(low<high){unsigned middle=(low+high)/2;if(s->quads[middle].primitive<index)low=middle+1;else high=middle;}
        if(low<s->quad_count && s->quads[low].primitive==index) {
            for(int j=0;j<3;j++)out[j]=s->quads[low].point[j];
            for(int j=0;j<2;j++)out[3+j]=s->quads[low].uv[j];
            return;
        }
    }
    for(int j=0;j<3;j++)out[j]=(int16_t)(s->triangles[index][j]-s->triangles[index][3+j]+s->triangles[index][6+j]);
    for(int j=0;j<2;j++)out[3+j]=s->uv ? (int16_t)(s->uv[index][j]-s->uv[index][2+j]+s->uv[index][4+j]) : 0;
}
typedef struct { int32_t position[3]; int yaw, pitch, paused; } SceneCamera;
/* Distance to the closest point of the box, so large floors crossing
 * the eye take precedence even when their centres are far away. */
static inline unsigned scene_box_distance(const SceneBounds *b,const int32_t eye[3]){
    unsigned distance=0;
    for(int k=0;k<3;k++){
        int d=b->low[k]-eye[k],e=eye[k]-b->high[k];
        distance+=d>0?d:e>0?e:0;
    }
    return distance;
}
enum { SCENE_NEAR_BAND=1024 };
/* Screen footprint proxy using the existing box distance. Long roofs
 * and cliff faces can cover many pixels even beyond the near bands. */
static inline int scene_prominent(const SceneBounds *b,unsigned distance){
    unsigned span=0;
    for(int k=0;k<3;k++)span+=b->high[k]-b->low[k];
    return span*4>=distance;
}
typedef struct {
    unsigned drawn,omitted,visited,vertices,source_triangles,omitted_source_triangles;
    uint64_t zones;
    unsigned protected_count; /* Prefix retained when models borrow world slots. */
} SceneStats;
typedef struct { int32_t position[3],normal[3]; unsigned fraction; } SceneHit;

void scene_reset(const Scene *s, SceneCamera *camera);
void scene_axes(const SceneCamera *camera, int32_t forward[3], int32_t right[3], int32_t up[3]);
int scene_open(const Scene *s, const int32_t position[3], int radius);
int scene_box_open(const Scene *s,const int32_t position[3],const int32_t extent[3]);
void scene_tick(const Scene *s, SceneCamera *camera, int forward, int strafe, int vertical, int turn, int look);
int scene_vertical_tangent(void);
void scene_set_view_height(unsigned height);
/* Optional immutable, per-map culling records. The caller owns storage
 * for triangle_count words and must rebuild after geometry changes. */
int scene_pack_culling(const Scene *s,uint32_t *records);
SceneStats scene_occluded_packed(const Scene *s,const SceneCamera *camera,uint16_t out[SCENE_DRAW_LIMIT],
                          const uint8_t *protected_bits,const uint8_t *alpha,const uint32_t *records);
SceneStats scene_occluded(const Scene *s,const SceneCamera *camera,uint16_t out[SCENE_DRAW_LIMIT],
                          const uint8_t *protected_bits,const uint8_t *alpha);
SceneStats scene_visible(const Scene *s, const SceneCamera *camera, uint16_t out[SCENE_DRAW_LIMIT]);
uint64_t scene_visible_zones(const Scene *s,const SceneCamera *camera);
/* Reflected child views inherit the source surface's zones, even when their
 * virtual eye lies inside solid BSP. Does not change main-view model context. */
uint64_t scene_reflection_zones(const Scene *s,const SceneCamera *camera,uint64_t seeds);
uint64_t scene_box_zones(const Scene *s,const int32_t center[3],const int32_t extent[3]);
/* Conservative portal-window test using the most recent scene_visible camera.
 * Unknown/stale contexts retain the model. Extents must enclose all poses. */
int scene_model_visible(const Scene *s,const SceneCamera *camera,const int32_t center[3],const int32_t extent[3],uint64_t zones);
/* All box corners must lie in the convex shadow of ONE solid BSP leaf cell.
 * This is not a heuristic using unrelated ray hits. Ambiguous cases retain. */
void scene_occlusion_reset(void);
int scene_box_occluded(const Scene *s,const int32_t camera[3],const int32_t center[3],const int32_t extent[3]);
int scene_trace(const Scene *s, const int32_t start[3], const int32_t end[3], SceneHit *hit);
#endif
