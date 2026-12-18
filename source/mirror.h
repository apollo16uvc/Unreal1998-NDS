#ifndef MIRROR_H
#define MIRROR_H
#include "scene.h"
#define SCENE_MIRROR 64
#define MIRROR_WIDTH 64
#define MIRROR_HEIGHT 64
#define MIRROR_PIXELS (MIRROR_WIDTH*MIRROR_HEIGHT)
#define MIRROR_CLIP_VERTICES 12
#define MIRROR_RESERVE_POLYS 48
#define MIRROR_RESERVE_VERTICES 160
typedef struct {int32_t p[3],uv[2];} MirrorVertex;
typedef struct {const uint8_t *pixels;const uint16_t *palette;unsigned size,flags,alpha;} MirrorMaterial;
typedef struct {int16_t x,y,z,u,v;} MirrorScreenVertex;
typedef struct {uint32_t depth;uint16_t color,base;} MirrorPixel;
typedef struct {
    SceneCamera camera,reflected;
    int32_t f[3],r[3],u[3];
    int height,near_clip,far_clip,active;
    int occlusion_enabled;
    int left,right,bottom,top;
    uint64_t zones;
    uint64_t visible_zones,plane_zones[8];
    int plane_height[8];unsigned plane_count;
    unsigned surfaces,source_polygons,raster_triangles,shaded_pixels,tested_pixels;
    uint16_t pixels[MIRROR_PIXELS];
    MirrorPixel tiles[MIRROR_PIXELS];
    uint8_t mask[MIRROR_PIXELS];
    int16_t row_min[MIRROR_HEIGHT],row_max[MIRROR_HEIGHT];
    uint32_t tile_depth[(MIRROR_WIDTH/8)*(MIRROR_HEIGHT/8)];
    uint8_t tile_dirty[(MIRROR_WIDTH/8)*(MIRROR_HEIGHT/8)];
} Mirror;
/* Authored horizontal PF_Mirrored surfaces; one reflected child view, no recursion. */
int mirror_begin(Mirror *m,const Scene *s,const SceneCamera *camera,const uint16_t *visible,unsigned count,const uint8_t *texels,const uint16_t *palettes,unsigned texture_size);
int mirror_surface(const Mirror *m,const Scene *s,unsigned primitive);
int mirror_project(const Mirror *m,const Scene *s,unsigned primitive,MirrorScreenVertex out[MIRROR_CLIP_VERTICES]);
int mirror_bounds(const Mirror *m,const SceneBounds *bounds);
int mirror_occluded(Mirror *m,const SceneBounds *bounds);
void mirror_polygon(Mirror *m,const MirrorVertex *vertices,unsigned count,const MirrorMaterial *material,uint16_t tint);
void mirror_world(Mirror *m,const Scene *s,const uint8_t *texels,const uint16_t *palettes,unsigned size,const uint8_t *const *frames);
void mirror_world_layer(Mirror *m,const Scene *s,const uint8_t *texels,const uint16_t *palettes,unsigned size,const uint8_t *const *frames,int alpha);
void mirror_finish(Mirror *m);
#endif
