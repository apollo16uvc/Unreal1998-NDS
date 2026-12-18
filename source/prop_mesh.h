#ifndef PROP_MESH_H
#define PROP_MESH_H
#include <stdint.h>
typedef struct {
    unsigned vertices,polygons,frames,idle_frames,run_frames,radius;
    const short (*positions)[3];
    const uint16_t (*triangles)[3];
    const short (*uv)[6];
    const uint8_t *materials,*flags;
} PropMesh;
typedef struct {unsigned actor,mesh;} PropInstance;
typedef struct {unsigned mode,rate;int roll_rate,rotation[3];} PropAnimation;
typedef struct {
    unsigned polygons;
    const uint16_t (*triangles)[3];
    const uint8_t (*uv)[6];
    const uint8_t *materials,*flags;
} PropLOD;
typedef struct {const unsigned char *pixels;const unsigned short *palette;unsigned alpha;} DebrisTexture;
#endif
