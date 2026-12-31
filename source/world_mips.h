#ifndef WORLD_MIPS_H
#define WORLD_MIPS_H
#include "mip_level.h"

enum { MIP_LIMIT=24, MIP_BYTES=512+128, MIP_RECORD=32+MIP_BYTES };
typedef struct { int names[2]; unsigned material; } WorldMip;
static WorldMip mip_tiles[MIP_LIMIT];
static uint8_t mip_slot[GAME_TEXTURE_COUNT]; /* one-based */
static uint16_t *mip_faces; /* low 14 bits = match distance, high two = last level */
static unsigned mip_stats[5] __attribute__((aligned(32))); /* chains, bytes, faces at 64/32/16 */

static void mip_release(void){
    for(unsigned i=0;i<mip_stats[0];i++)glDeleteTextures(2,mip_tiles[i].names);
    memset(mip_slot,0,sizeof(mip_slot));
    memset(mip_stats,0,sizeof(mip_stats));
    free(mip_faces);
    mip_faces=NULL;
}

static int mip_upload(FILE *file,unsigned material){
    static uint16_t palette[MIP_LIMIT][16] __attribute__((aligned(4)));
    uint32_t pixels[MIP_BYTES/4];
    unsigned index=mip_stats[0],record=material+(current_map?100:0);
    WorldMip *tile=mip_tiles+index;
    if(fseek(file,record*MIP_RECORD,SEEK_SET) ||
       fread(palette[index],32,1,file)!=1 || fread(pixels,sizeof(pixels),1,file)!=1 ||
       !glGenTextures(2,tile->names))return 0;
    for(unsigned level=0;level<2;level++){
        unsigned side=32>>level;
        vram_pool_mip_bank(side*side/2);
        glBindTexture(0,tile->names[level]);
        if(!tracked_texture(GL_RGB16,side,side,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD,
                            pixels+level*128,NULL) ||
           !(level?glAssignColorTable(0,tile->names[0]):tracked_palette(16,palette[index]))){
            glDeleteTextures(2,tile->names);
            return 0;
        }
    }
    for(unsigned i=0;i<2;i++)remember_binding(tile->names[i]);
    tile->material=material;
    mip_slot[material]=index+1;
    mip_stats[0]++;
    mip_stats[1]+=MIP_BYTES;
    return 1;
}

/* Allocate only after required models, effects, and base tiles. Keep a
 * contiguous 64x64 gap for lazy weapon loading, even on a fragmented map.
 * A missing pack or any allocation failure leaves complete base textures. */
static void mip_load(void){
    const Scene *s=&bsp_scene;
    if(!textures_ready || !s->bounds || !s->uv)return;
    FILE *file=fopen("nitro:/textures/mips.bin","rb");
    if(!file)return;
    mip_faces=calloc(s->triangle_count,sizeof(*mip_faces));
    if(!mip_faces){fclose(file);return;}
    unsigned score[GAME_TEXTURE_COUNT]={0};
    for(unsigned i=0;i<s->triangle_count;i++){
        unsigned m=s->materials[i];
        if((s->flags[i]&(2|4|8)) || alpha_material[m] || world_pan_materials[m] ||
           world_texture_sizes[m]!=64)continue;
        if(current_map){
            if(m>=91 || ny_fx_slot[m])continue;
        }else{
            if(m>=100 || detail_door_material[m])continue;
        }
        unsigned distance=mip_distance(s->triangles[i],s->uv[i]);
        if(!distance)continue;
        mip_faces[i]=distance;
        /* Prefer common materials and broad walls/terrain over trim. */
        const SceneBounds *b=s->bounds+i;
        unsigned span=0;
        for(int k=0;k<3;k++)span+=b->high[k]-b->low[k];
        score[m]+=1+(span>>8);
    }
    if(!current_map)for(unsigned j=0;j<PROCEDURAL_TEXTURE_COUNT;j++)
        score[procedural_textures[j].material]=0;

    int reserved=0;
    if(!weapon_texture_ids[1]){
        vram_pool_select(VRAM_POOL_MODEL);
        if(!glGenTextures(1,&reserved))goto done;
        glBindTexture(0,reserved);
        if(!tracked_texture(GL_RGB256,64,64,0,NULL,NULL))goto done;
    }
    vram_pool_select(VRAM_POOL_MAP);
    while(mip_stats[0]<MIP_LIMIT && texture_vram_bytes+MIP_BYTES+1024<=512*1024){
        unsigned best=0;
        for(unsigned m=1;m<GAME_TEXTURE_COUNT;m++)if(score[m]>score[best])best=m;
        if(!score[best] || !mip_upload(file,best))break;
        score[best]=0;
    }
done:
    glBindTexture(0,0);
    if(reserved)glDeleteTextures(1,&reserved);
    vram_pool_select(VRAM_POOL_MAP);
    fclose(file);
    if(!mip_stats[0])mip_release();
}

/* The last buckets contain opaque geometry only, sorted first by
 * resolution. One texture-matrix change per tier scales all packed UVs,
 * including strips and sparse fourth corners. */
static void mip_matrix(unsigned level){
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    if(level)glScalef32(4096>>level,4096>>level,4096);
    glMatrixMode(GL_MODELVIEW);
}
#endif
