#include "map_file.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Indexed maps store only unique planes. Counts describe logical slots. */
static void compare_planes(const Scene *a, const Scene *b) {
    assert(a->triangle_count == b->triangle_count);
    assert(a->hull_plane_count == b->hull_plane_count);
    for (unsigned j=0; j<a->triangle_count; j++)
        assert(!memcmp(scene_face(a,j), scene_face(b,j), sizeof(SceneFace)));
    for (unsigned j=0; j<a->hull_plane_count; j++)
        assert(!memcmp(scene_hull_plane(a,j), scene_hull_plane(b,j), sizeof(SceneHullPlane)));
}

static void resident_reloads(const char *files[], int indexed);

int main(void) {
    const char *files[]={"build/test-maps/vortex.uds","build/test-maps/nyleve.uds"};
    for (int i=0;i<2;i++) {
        MapFile map;
        assert(map_file_load(&map,files[i]));
        unsigned original=map.scene.triangle_count;
        for(unsigned j=0;j<map.scene.triangle_count;j++)original+=!!(map.scene.flags[j]&16);
        assert(original==(i ? 15869u : 21848u));
        assert(scene_open(&map.scene,map.scene.spawn,map.scene.radius));
        SceneCamera camera;scene_reset(&map.scene,&camera);
        uint16_t selected[SCENE_DRAW_LIMIT];
        SceneStats visible=scene_visible(&map.scene,&camera,selected);
        assert(visible.drawn && visible.drawn<=SCENE_DRAW_LIMIT);
        size_t size=map.bytes;
        unsigned char *copy=malloc(size);assert(copy);memcpy(copy,map.allocation,size);
        MapFile invalid;
        for (size_t j=0;j<128;j++) {
            unsigned char original=copy[j];copy[j]^=255;
            int valid=map_file_parse(&invalid,copy,size);
            if (j<16) assert(!valid);
            copy[j]=original;
        }
        assert(!map_file_parse(&invalid,copy,size-1));
        assert(!map_file_parse(&invalid,copy,64));
        if(map.scene.quad_count) {
            size_t quad_offset=(const unsigned char *)map.scene.quads-(const unsigned char *)map.allocation;
            unsigned char original_index[2];memcpy(original_index,copy+quad_offset,2);
            copy[quad_offset]=copy[quad_offset+1]=255;
            assert(!map_file_parse(&invalid,copy,size));
            memcpy(copy+quad_offset,original_index,2);
        }
        /* A directory may not alias a different chunk's storage. */
        unsigned char offset[4];memcpy(offset,copy+128+16+4,4);
        memcpy(copy+128+16+4,copy+128+4,4);
        assert(!map_file_parse(&invalid,copy,size));
        memcpy(copy+128+16+4,offset,4);
        free(copy);
        printf("PASS packed %s: %zu bytes, %u triangles visible at spawn\n",files[i],map.bytes,visible.drawn);
        if(i==0) {
            void *allocation=map.allocation;size_t capacity=map.capacity;
            for(int j=0;j<4;j++) {
                assert(map_file_reload(&map,files[(j+1)%2]));
                assert(map.allocation==allocation && map.capacity==capacity && map.bytes<=capacity);
                unsigned restored=map.scene.triangle_count;
                for(unsigned k=0;k<map.scene.triangle_count;k++)restored+=!!(map.scene.flags[k]&16);
                assert(restored==((j+1)%2 ? 15869u : 21848u));
            }
            puts("PASS four reloads reuse the Vortex allocation without fragmentation");
        }
        size_t prior=map.bytes,texture_bytes=(size_t)map.materials*(map.texture_size*map.texture_size+512);
        unsigned before_actor=map.actor_count,before_movers=map.mover_count;
        SceneCamera before_camera;scene_reset(&map.scene,&before_camera);
        SceneStats before_visible=scene_visible(&map.scene,&before_camera,selected);
        assert(map_file_discard_textures(&map)==texture_bytes);
        assert(map.bytes==prior-texture_bytes && map.capacity==map.bytes && !map.texels && !map.palettes);
        assert(map.actor_count==before_actor && map.mover_count==before_movers);
        assert(!map_file_discard_textures(&map));
        scene_occlusion_reset();SceneStats compact_visible=scene_visible(&map.scene,&before_camera,selected);
        assert(compact_visible.drawn==before_visible.drawn && compact_visible.vertices==before_visible.vertices);
        assert(scene_open(&map.scene,map.scene.spawn,map.scene.radius));
        for(int reload=0;reload<4;reload++){
            assert(map_file_reload(&map,files[reload%2]));
            assert(map.actor_count && map.mover_count && map.texels && map.palettes);
            assert(map_file_discard_textures(&map)>0);
            assert(map.scene.quad_count && scene_open(&map.scene,map.scene.spawn,map.scene.radius));
        }
        puts("PASS map upload data released: pointer relocation, stable rendering/collision, idempotence and four compacted reloads");
        map_file_unload(&map);
        assert(!map.allocation && !map.bytes);
    }
    const char *packed_files[]={"build/nitrofs/maps/vortex.uds","build/nitrofs/maps/nyleve.uds"};
    for (unsigned i=0;i<2;i++) {
        MapFile dense,packed;
        assert(map_file_load(&dense,files[i]));
        assert(map_file_load(&packed,packed_files[i]));
        assert(packed.scene.face_indices && packed.scene.hull_plane_indices);
        assert(!dense.scene.face_indices && !dense.scene.hull_plane_indices);
        compare_planes(&dense.scene, &packed.scene);
        const uint16_t *tables[]={packed.scene.face_indices,packed.scene.hull_plane_indices};
        for (unsigned j=0;j<2;j++) {
            size_t offset=(const unsigned char *)tables[j]-(unsigned char *)packed.allocation;
            uint16_t *index=(uint16_t *)((unsigned char *)packed.allocation+offset);
            uint16_t saved=index[0];index[0]=UINT16_MAX;
            MapFile invalid;
            assert(!map_file_parse(&invalid,packed.allocation,packed.bytes));
            index[0]=saved;
        }
        assert(map_file_discard_textures(&packed));
        compare_planes(&dense.scene, &packed.scene);
        map_file_unload(&dense);
        map_file_unload(&packed);
    }
    puts("PASS indexed face and collision planes match dense maps after relocation");
    resident_reloads(files, 0);
    resident_reloads(packed_files, 1);
}

static void resident_reloads(const char *files[], int indexed) {
    MapFile resident;assert(map_file_load_resident(&resident,files[0]));
    void *arena=resident.allocation;size_t arena_capacity=resident.capacity;
    for(int i=0;i<8;i++){
        if(i)assert(map_file_reload_resident(&resident,files[i%2]));
        assert(resident.allocation==arena && resident.capacity==arena_capacity);
        assert(resident.texture_upload && resident.texels && resident.palettes);
        MapFile reference;assert(map_file_load(&reference,files[i%2]));
        assert(!!resident.scene.face_indices==indexed);
        assert(!!resident.scene.hull_plane_indices==indexed);
        compare_planes(&resident.scene, &reference.scene);
#define SAME(field,count) do { \
    size_t bytes=(size_t)(count)*sizeof(*reference.field); \
    if(bytes)assert(!memcmp(resident.field,reference.field,bytes)); \
} while(0)
        unsigned triangles=reference.scene.triangle_count,planes=reference.scene.plane_count;
        unsigned nodes=reference.scene.tree_count;
        assert(planes==resident.scene.plane_count && nodes==resident.scene.tree_count);
        SAME(scene.triangles,triangles);SAME(scene.colors,triangles);SAME(scene.uv,triangles);
        SAME(scene.materials,triangles);SAME(scene.flags,triangles);
        SAME(scene.tree,nodes);SAME(scene.planes,planes);SAME(scene.bounds,triangles);
        SAME(scene.triangle_zones,triangles);SAME(scene.plane_zones,planes);SAME(scene.tree_zones,nodes);
#define TABLE(field,count) do { \
    assert(reference.count==resident.count); \
    SAME(field,reference.count); \
} while(0)
        TABLE(scene.portals,scene.portal_count);TABLE(scene.hulls,scene.hull_count);
        SAME(scene.plane_hulls,planes);
        TABLE(scene.quads,scene.quad_count);TABLE(scene.pan_entries,scene.pan_count);
        TABLE(actors,actor_count);TABLE(strings,string_bytes);
        TABLE(movers,mover_count);TABLE(mover_triangles,mover_triangle_count);
        assert(resident.materials==reference.materials && resident.texture_size==reference.texture_size);
        SAME(texels,reference.materials*reference.texture_size*reference.texture_size);
        SAME(palettes,reference.materials*256);
#undef TABLE
#undef SAME

        FILE *serialized=fopen(files[i%2],"rb");assert(serialized);assert(!fseek(serialized,0,SEEK_END));assert(resident.bytes+resident.texture_upload_bytes==(size_t)ftell(serialized));fclose(serialized);
        size_t released=resident.texture_upload_bytes;
        assert(map_file_discard_textures(&resident)==released);
        compare_planes(&resident.scene, &reference.scene);
        map_file_unload(&reference);
        assert(!resident.texture_upload && !resident.texels && !resident.palettes);
        assert(resident.capacity==arena_capacity && scene_open(&resident.scene,resident.scene.spawn,resident.scene.radius));
        SceneCamera camera;scene_reset(&resident.scene,&camera);uint16_t selected[SCENE_DRAW_LIMIT];
        assert(scene_visible(&resident.scene,&camera,selected).drawn);
    }
    map_file_unload(&resident);
    printf("PASS eight alternating %s resident loads with stable arena and texture discard\n", indexed?"indexed":"dense");
}
