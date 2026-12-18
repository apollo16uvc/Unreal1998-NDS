#ifndef MAP_FILE_H
#define MAP_FILE_H
#include "scene.h"
#include <stddef.h>
#include "actor_def.h"
typedef struct {
    void *allocation;
    size_t bytes;
    Scene scene;
    const unsigned char *texels;
    const unsigned short *palettes;
    unsigned materials;
    int unit_scale_q16;
    const ActorDef *actors;
    const char *strings;
    unsigned actor_count,string_bytes;
    const MoverDef *movers;
    const MoverTriangle *mover_triangles;
    unsigned mover_count,mover_triangle_count;
    size_t capacity; /* Reusable map allocation; bytes is the current payload. */
    unsigned texture_size;
    size_t texture_discarded_bytes;
    void *texture_upload;size_t texture_upload_bytes;
} MapFile;
int map_file_load(MapFile *map,const char *path);
/* Keeps only runtime chunks in a reusable arena; GPU upload data is separate. */
int map_file_load_resident(MapFile *map,const char *path);
int map_file_reload_resident(MapFile *map,const char *path);
/* Requires a loaded or zero-initialized map. On failure only its allocation remains valid. */
int map_file_reload(MapFile *map,const char *path);
int map_file_parse(MapFile *map,void *data,size_t bytes);
/* Call after GPU upload and before creating actors/cached Scene copies.
 * Runtime storage is no longer a serialized UDS file afterwards. */
size_t map_file_discard_textures(MapFile *map);
void map_file_unload(MapFile *map);
#endif
