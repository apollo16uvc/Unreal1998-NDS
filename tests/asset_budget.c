#include "scene.h"
#if __has_include("hud_assets.h")
#define HAVE_UNREAL_HUD 1
#include "unreal_hud.h"
#include "hud_touch_map.h"
#endif
#include "asset_config.h"
#include "weapon_mesh.h"
#include "bsp_data.h"
#include "textures.h"
#include "weapons.h"
#if __has_include("dispersion_assets.h")
#include "dispersion_assets.h"
#define CHECK_DISPERSION 1
#endif
#if __has_include("vortex_props.h")
#include "vortex_props.h"
#define CHECK_PROPS 1
#endif
#if __has_include("vortex_effects.h")
#include "vortex_effects.h"
#define CHECK_EFFECTS 1
#endif
#if __has_include("vortex_debris.h")
#include "vortex_debris.h"
#define CHECK_DEBRIS 1
#endif
#if __has_include("procedural_textures.h")
#include "procedural_textures.h"
#define CHECK_PROCEDURAL 1
#endif
#if __has_include("surface_detail_assets.h")
#include "surface_detail_assets.h"
#define CHECK_SURFACE_DETAIL 1
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    assert(sizeof(weapon_0_pixels)==ASSET_TEXTURE_TEXELS && sizeof(weapon_1_pixels)==ASSET_TEXTURE_TEXELS);
    assert(sizeof(game_texture_pixels[0])==ASSET_TEXTURE_TEXELS);
    unsigned polygons=0,texture_bytes=sizeof(game_texture_pixels)+16*16,palette_bytes=8*2;
#if __has_include("hud_assets.h")
    uint16_t full[32*24],empty[32*24];
    unsigned hit_pixels[HUD_WEAPONS+HUD_ITEMS]={0};
    hud_touch_map(empty,0,-1,0,0,0);
    hud_touch_map(full,(1u<<HUD_WEAPONS)-1,0,(1u<<HUD_ITEMS)-1,1,1);
    for(int y=0;y<192;y++)for(int x=0;x<256;x++){
        int slot=hud_touch_slot(x,y);
        assert(hud_view_tab(x,y)==(x>=224 && y>=168));
        assert(!hud_view_tab(x,y) || slot==-1);
        unsigned i=(y/8)*32+x/8;
        if(slot<0){assert(empty[i]==full[i]);continue;}
        hit_pixels[slot]++;
        assert(hud_touch_slot(x/8*8,y/8*8)==slot);
        unsigned tile=(full[i]&1023)-TILE_OFFSET;
        assert(tile<(TOUCH_TILE_BYTES+TOUCH_MAG_BYTES)/64);
    }
    for(unsigned i=0;i<HUD_WEAPONS+HUD_ITEMS;i++){
        assert(hit_pixels[i]==HUD_SLOT_WIDTH*HUD_SLOT_HEIGHT);
        /* Physical cell for each campaign slot, in gameplay ID order. */
        static const unsigned cells[]={0,1,2,18,8,9,10,11,16,17,
                                       3,4,5,6,7,12,13,14,15,19,20,21,22};
        int x=(cells[i]%8)*HUD_SLOT_WIDTH;
        int y=HUD_SLOT_Y+(cells[i]/8)*HUD_SLOT_HEIGHT;
        unsigned center=((y+12)/8)*32+(x+12)/8;
        assert(hud_touch_slot(x+12,y+12)==(int)i);
        assert(full[center]!=empty[center] && (full[center]&1023)==TILE_OFFSET+touch_buttons[12*i+5]);
    }
    assert(STATUS_WORK_BYTES==(3*20+32)*64);
    assert(sizeof(status_large)==10*16*32 && sizeof(status_warning)==sizeof(status_large));
    for(unsigned i=0;i<sizeof(status_rack);i++)assert(status_rack[i]);
    FILE *status=fopen("build/nitrofs/textures/hud.bin","rb");assert(status);
    for(unsigned i=0;i<STATUS_BYTES;i++){
        int pixel=fgetc(status);assert(pixel!=EOF);
        if(i>=64 && i<64*STATUS_RETICLE)assert(pixel!=0);
    }
    assert(fgetc(status)==EOF);fclose(status);
    FILE *mag_icon=fopen("build/nitrofs/textures/mag-hud.bin","rb");assert(mag_icon);
    for(unsigned i=0;i<STATUS_MAG_BYTES;i++)assert(fgetc(mag_icon)>0);
    assert(fgetc(mag_icon)==EOF);fclose(mag_icon);
    assert(STATUS_BYTES+STATUS_MAG_BYTES+STATUS_WORK_BYTES<=14*1024 && TOUCH_TILE_BYTES+TOUCH_MAG_BYTES<=20*1024);
    for(unsigned cap=50;cap<=200;cap+=10){
        assert(unreal_ammo_height(0,cap)==0 && unreal_ammo_height(cap,cap)==16);
        for(unsigned n=1;n<cap;n++)assert(unreal_ammo_height(n,cap)==16*n/cap);
    }
#endif
    for(unsigned i=0;i<GAME_TEXTURE_COUNT;i++)palette_bytes+=game_texture_alpha[i] ? 16 : 512;
    for (unsigned i=0;i<2;i++) {
        texture_bytes+=ASSET_TEXTURE_TEXELS;
        palette_bytes+=256*2;
        if (weapon_meshes[i].polygons>polygons) polygons=weapon_meshes[i].polygons;
        for (unsigned t=0;t<weapon_meshes[i].polygons;t++) for (int j=0;j<3;j++)
            assert(weapon_meshes[i].triangles[t][j]<weapon_meshes[i].vertices);
    }
#ifdef CHECK_PROPS
    FILE *poses=fopen("build/nitrofs/textures/poses.bin","rb");assert(poses);
    short pose[PROP_CLIP_VERTICES][3];
    for(unsigned i=0;i<sizeof(prop_meshes)/sizeof(*prop_meshes);i++){
        const PropMesh *m=&prop_meshes[i];
        if(prop_clip_offsets[i]<0)continue;
        assert(!fseek(poses,prop_clip_offsets[i],SEEK_SET));
        for(unsigned f=0;f<m->frames;f++){
            assert(fread(pose,6,m->vertices,poses)==m->vertices);
            assert(!memcmp(pose,m->positions+f*m->vertices,6*m->vertices));
        }
    }
    fclose(poses);
    texture_bytes+=PROP_ANIMATED_COUNT*7*ASSET_TEXTURE_TEXELS;
    texture_bytes+=sizeof(prop_pixels);palette_bytes+=sizeof(prop_palettes);
    FILE *props_stream=fopen("build/nitrofs/textures/props.bin","rb");assert(props_stream);
    unsigned char props_upload[ASSET_TEXTURE_TEXELS];
    for(unsigned i=0;i<PROP_TEXTURE_COUNT;i++){assert(fread(props_upload,1,sizeof(props_upload),props_stream)==sizeof(props_upload));assert(!memcmp(props_upload,prop_pixels[i],sizeof(props_upload)));}
    assert(fgetc(props_stream)==EOF);fclose(props_stream);
    for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++) {
        const PropMesh *m=&prop_meshes[prop_instances[i].mesh];
        assert(prop_full_detail[prop_instances[i].mesh]); /* Original-model policy. */
        for(unsigned l=0;l<3;l++) {
            const PropLOD *g=&prop_lods[prop_instances[i].mesh][l];
            assert(g->polygons<=m->polygons);
            for(unsigned t=0;t<g->polygons;t++)for(unsigned v=0;v<3;v++)assert(g->triangles[t][v]<m->vertices);
            assert(g->polygons==m->polygons);
        }
        for(unsigned t=0;t<m->polygons;t++) {
            assert(m->materials[t]<PROP_TEXTURE_COUNT);
            for(int j=0;j<3;j++)assert(m->triangles[t][j]<m->vertices);
        }
    }
#endif
#ifdef CHECK_EFFECTS
    texture_bytes+=sizeof(explosion_pixels)+sizeof(blue_pixels)+sizeof(smoke_pixels)+sizeof(smoke_alt_pixels)+sizeof(blast_alt_pixels);
    FILE *fx_stream=fopen("build/nitrofs/textures/effects.bin","rb");assert(fx_stream);
    const unsigned char *fx_sources[]={&explosion_pixels[0][0],&blue_pixels[0][0],&smoke_pixels[0][0],&smoke_alt_pixels[0][0],&blast_alt_pixels[0][0]};
    const unsigned counts[]={EXPLOSION_FRAMES,BLUE_FRAMES,SMOKE_FRAMES,SMOKE_ALT_FRAMES,BLAST_ALT_FRAMES};
    unsigned char fx_upload[ASSET_TEXTURE_TEXELS];
    for(unsigned i=0;i<sizeof(counts)/sizeof(*counts);i++)for(unsigned f=0;f<counts[i];f++){
        assert(fread(fx_upload,1,sizeof(fx_upload),fx_stream)==sizeof(fx_upload));
        assert(!memcmp(fx_upload,fx_sources[i]+f*sizeof(fx_upload),sizeof(fx_upload)));
    }
    assert(fgetc(fx_stream)==EOF);fclose(fx_stream);
    palette_bytes+=sizeof(explosion_palette)+sizeof(blue_palette)+sizeof(smoke_palette)+sizeof(smoke_alt_palette)+sizeof(blast_alt_palette);
#endif
#ifdef CHECK_DISPERSION
    assert(DISP_BOLT_POLYGONS==20 && DISP_POWER_POLYGONS==154);
    assert(weapon_meshes[0].polygons==292 && weapon_meshes[0].vertices==195);
    assert(weapon_meshes[1].polygons==351 && DISP_FRAMES==141);
    texture_bytes+=10*2*ASSET_TEXTURE_TEXELS+3*8*ASSET_TEXTURE_TEXELS+sizeof(disp_power_pixels)+sizeof(disp_power_glow);
    palette_bytes+=10*16+3*16+sizeof(disp_power_palette)+sizeof(disp_power_glow_palette);
    for(unsigned t=0;t<DISP_BOLT_POLYGONS;t++)for(unsigned v=0;v<3;v++)assert(disp_bolt_triangles[t][v]<sizeof(disp_bolt_points)/sizeof(disp_bolt_points[0]));
    assert(weapon_meshes[0].vertices==DISP_VERTICES);
    FILE *mag=fopen("build/nitrofs/weapons/automag.bin","rb");assert(mag);
    unsigned meta[4];assert(fread(meta,4,4,mag)==4 && meta[0]==0x50575344 && meta[1]==1);
    assert(meta[2]==weapon_meshes[1].vertices && meta[3]==190);
    assert(!fseek(mag,0,SEEK_END) && ftell(mag)==16+MAG_VERTICES*MAG_FRAMES*6);fclose(mag);
    for(unsigned t=0;t<DISP_POWER_POLYGONS;t++)for(unsigned v=0;v<3;v++)assert(disp_power_triangles[t][v]<DISP_POWER_VERTICES);
    FILE *stream=fopen("build/nitrofs/weapons/dispersion.bin","rb");assert(stream);
    unsigned header[4];assert(fread(header,sizeof(unsigned),4,stream)==4);
    assert(header[0]==0x50575344 && header[1]==1 && header[2]==DISP_VERTICES && header[3]==DISP_FRAMES);
    assert(!fseek(stream,0,SEEK_END) && ftell(stream)==16+DISP_VERTICES*DISP_FRAMES*6);fclose(stream);
#endif
#ifdef CHECK_DEBRIS
    assert(debris_meshes[0].polygons==60);
    texture_bytes+=DEBRIS_TEXTURE_COUNT*ASSET_TEXTURE_TEXELS;
    for(unsigned i=0;i<DEBRIS_TEXTURE_COUNT;i++)palette_bytes+=debris_textures[i].alpha ? 16 : 512;
    polygons+=96; /* Separate bounded debris reservation. */
#endif
#ifdef CHECK_PROCEDURAL
    for(unsigned i=0;i<PROCEDURAL_TEXTURE_COUNT;i++)if(procedural_textures[i].map==0){
        assert(procedural_textures[i].frames<=16);
        assert(procedural_textures[i].material<GAME_TEXTURE_COUNT);
        texture_bytes+=(procedural_textures[i].frames-1)*ASSET_TEXTURE_TEXELS;
    }
#endif
#ifdef CHECK_SURFACE_DETAIL
    texture_bytes+=DETAIL_TEXTURES*1024; /* All crops share existing palettes. */
    FILE *detail_stream=fopen("build/nitrofs/textures/surface-detail.bin","rb");assert(detail_stream);
    assert(!fseek(detail_stream,0,SEEK_END) && ftell(detail_stream)==DETAIL_TEXTURES*1024);fclose(detail_stream);
    assert(sizeof(detail_weapon_patch)/sizeof(detail_weapon_patch[0])==weapon_meshes[0].polygons);
    for(unsigned i=0;i<weapon_meshes[0].polygons;i++){
        int patch=detail_weapon_patch[i];assert(patch<DETAIL_TEXTURES);
        assert(detail_weapon_order[i]<weapon_meshes[0].polygons);
        for(int v=0;v<6;v++)assert(detail_weapon_uv[i][v]>=0 && detail_weapon_uv[i][v]<=512);
    }
    for(unsigned i=0;i<DETAIL_WORLD_COUNT;i++){
        const SurfaceDetail *d=&detail_world[i];assert(d->patch<DETAIL_DOOR_TEXTURES);
        assert(d->primitive<bsp_scene.triangle_count);
        assert(surface_detail_find(detail_world,DETAIL_WORLD_COUNT,d->primitive)==d);
        if(i)assert(detail_world[i-1].primitive<d->primitive);
    }
    assert(!surface_detail_find(detail_world,DETAIL_WORLD_COUNT,65535));
#endif
    /* Conservative allowance for a separate 16x16 floor variant of every
     * material; runtime audits verify the exact shared-material allocation. */
    texture_bytes+=GAME_TEXTURE_COUNT*16*16;
    assert(texture_bytes<=TEXTURE_VRAM_CAPACITY && palette_bytes<=PALETTE_VRAM_CAPACITY);
    /* Inclusive RAM capacities. The renderer subtracts the weapon, effects
     * and debris reservations from these counts each frame. */
    assert(SCENE_DRAW_LIMIT > 0 && SCENE_DRAW_LIMIT <= 2048);
    assert(SCENE_VERTEX_LIMIT > 0 && SCENE_VERTEX_LIMIT <= 6144);
    for (unsigned i=0;i<bsp_scene.triangle_count;i++) {
        assert(bsp_scene.materials[i]<GAME_TEXTURE_COUNT);
        assert(!!game_texture_alpha[bsp_scene.materials[i]]==!!(bsp_scene.flags[i]&8));
        assert(bsp_scene.bounds);
        for (int j=0;j<3;j++) {
            int low=bsp_scene.triangles[i][j],high=low;
            for (int k=3;k<9;k+=3) {
                int value=bsp_scene.triangles[i][j+k];
                if (value<low) low=value;
                if (value>high) high=value;
            }
            assert(bsp_scene.bounds[i].low[j]==low && bsp_scene.bounds[i].high[j]==high);
        }
    }
    printf("PASS asset budgets: texture upper bound %u/%u, palette %u/%u, max input polygons %u, vertices %u\n",
           texture_bytes,TEXTURE_VRAM_CAPACITY,palette_bytes,PALETTE_VRAM_CAPACITY,SCENE_DRAW_LIMIT,SCENE_VERTEX_LIMIT);
}
