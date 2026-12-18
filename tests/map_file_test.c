#include "map_file.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
    const char *files[]={"build/campaign/vortex/Vortex2.uds","build/campaign/nyleve/NyLeve.uds"};
    for (int i=0;i<2;i++) {
        MapFile map;
        if (!map_file_load(&map,files[i])) { printf("SKIP absent packed map: %s\n",files[i]);continue; }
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
        size_t index_offset=(const unsigned char *)packed.scene.face_indices-(unsigned char *)packed.allocation;
        uint16_t *index=(uint16_t *)((unsigned char *)packed.allocation+index_offset);
        uint16_t saved=index[0];index[0]=UINT16_MAX;
        MapFile invalid;
        assert(!map_file_parse(&invalid,packed.allocation,packed.bytes));
        index[0]=saved;
        assert(map_file_discard_textures(&packed));
        for (unsigned j=0;j<dense.scene.triangle_count;j++)
            assert(!memcmp(scene_face(&dense.scene,j),scene_face(&packed.scene,j),sizeof(SceneFace)));
        for (unsigned j=0;j<dense.scene.hull_plane_count;j++)
            assert(!memcmp(scene_hull_plane(&dense.scene,j),scene_hull_plane(&packed.scene,j),sizeof(SceneHullPlane)));
        map_file_unload(&dense);
        map_file_unload(&packed);
    }
    puts("PASS indexed face and collision planes match dense maps after relocation");
    MapFile resident;assert(map_file_load_resident(&resident,files[0]));
    void *arena=resident.allocation;size_t arena_capacity=resident.capacity;
    for(int i=0;i<8;i++){
        if(i)assert(map_file_reload_resident(&resident,files[i%2]));
        assert(resident.allocation==arena && resident.capacity==arena_capacity);
        assert(resident.texture_upload && resident.texels && resident.palettes);
        MapFile reference;assert(map_file_load(&reference,files[i%2]));
#define SAME(field,n) do{if((n)>0)assert(!memcmp(resident.field,reference.field,(n)));}while(0)
        size_t triangles=reference.scene.triangle_count,planes=reference.scene.plane_count,nodes=reference.scene.tree_count;
        SAME(scene.triangles,triangles*18);SAME(scene.colors,triangles*2);SAME(scene.uv,triangles*12);SAME(scene.materials,triangles);SAME(scene.flags,triangles);
        SAME(scene.tree,nodes*18);SAME(scene.planes,planes*14);SAME(scene.faces,triangles*8);SAME(scene.bounds,triangles*12);
        SAME(scene.triangle_zones,triangles*2);SAME(scene.plane_zones,planes*2);SAME(scene.tree_zones,nodes*8);
        SAME(scene.portals,(size_t)reference.scene.portal_count*20);SAME(scene.hulls,(size_t)reference.scene.hull_count*20);SAME(scene.hull_planes,(size_t)reference.scene.hull_plane_count*12);SAME(scene.plane_hulls,planes*2);
        SAME(scene.quads,(size_t)reference.scene.quad_count*12);SAME(scene.pan_entries,(size_t)reference.scene.pan_count*4);
        SAME(actors,(size_t)reference.actor_count*84);SAME(strings,reference.string_bytes);SAME(movers,(size_t)reference.mover_count*176);SAME(mover_triangles,(size_t)reference.mover_triangle_count*34);
        SAME(texels,(size_t)reference.materials*reference.texture_size*reference.texture_size);SAME(palettes,(size_t)reference.materials*512);
#undef SAME
        map_file_unload(&reference);
        FILE *serialized=fopen(files[i%2],"rb");assert(serialized);assert(!fseek(serialized,0,SEEK_END));assert(resident.bytes+resident.texture_upload_bytes==(size_t)ftell(serialized));fclose(serialized);
        size_t released=resident.texture_upload_bytes;
        assert(map_file_discard_textures(&resident)==released);
        assert(!resident.texture_upload && !resident.texels && !resident.palettes);
        assert(resident.capacity==arena_capacity && scene_open(&resident.scene,resident.scene.spawn,resident.scene.radius));
        SceneCamera camera;scene_reset(&resident.scene,&camera);uint16_t selected[SCENE_DRAW_LIMIT];
        assert(scene_visible(&resident.scene,&camera,selected).drawn);
    }
    map_file_unload(&resident);
    puts("PASS stable resident arena across eight Vortex/NyLeve loads: upload scratch released, geometry/collision retained");
}
