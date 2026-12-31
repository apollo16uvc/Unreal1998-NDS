#ifndef VORTEX64_H
#define VORTEX64_H
#include "../prebuilt/doors64.h"
#include "procedural_textures.h"
/* The upload tracker compares palette addresses until the map changes. */
static uint16_t vx_pal[100+25+DOOR_PAGES][16] __attribute__((aligned(4)));
static uint8_t vx_tile[4096] __attribute__((aligned(4)));
enum { VX_STREAMS=PROCEDURAL_TEXTURE_COUNT+2 };
typedef struct {
    uintptr_t dst;
    unsigned bytes,rate,count,phase;
    uint8_t *volatile pixels;
} VxStream;
static VxStream vx_stream[VX_STREAMS];
static unsigned vx_cursor;
/* Map-exclusive storage. Keep the nine animation streams contiguous so
 * NyLeve can reuse the same space without a large allocation on travel. */
enum { VX_FRAME_BYTES = 294912, MAP_SCRATCH_BYTES = 304*1024 };
static uint8_t *map_scratch(void);
static unsigned vx_used;
static void vx_tick(void){
    /* NyLeve already uploads up to two world frames per VBlank. Its
     * only live shared stream is the flare. Keep the three-copy cap. */
    for(unsigned n=0,left=current_map?1:3;n<VX_STREAMS && left && REG_VCOUNT<201;n++){
        VxStream *s=&vx_stream[vx_cursor];
        vx_cursor=(vx_cursor+1)%VX_STREAMS;
        const uint8_t *pixels=s->pixels;
        if(!pixels)continue;
        unsigned phase=(campaign.ticks*s->rate/60)%s->count;
        if(phase==s->phase)continue;
        if(!frame_upload(s->dst,pixels+s->bytes*phase,s->bytes))continue;
        s->phase=phase;
        --left;
    }
}
static void vx_release(void){
    for(unsigned n=0;n<PROCEDURAL_TEXTURE_COUNT;n++){

        vx_stream[n].pixels=NULL;

    }
}
/* All entries are palette followed by one or more tightly packed frames. */
static int vx_read(FILE *f,unsigned index,int id,int alpha,int slot,unsigned count,unsigned rate,int flags){
    unsigned bytes=alpha?4096:2048;
    if(!f || index>=sizeof(vx_pal)/sizeof(*vx_pal) || fread(vx_pal[index],32,1,f)!=1)return 0;
    if(!id)return !fseek(f,bytes*count,SEEK_CUR);
    uint8_t *data=vx_tile;
    if(slot>=0 && current_map){
        /* NyLeve's models occupy map_scratch. Keep the shared prop frames
         * separate until props_release unpublishes them from VBlank. */
        data=malloc(bytes*count);
        if(!data)return 0;
    }else if(slot>=0){
        uint8_t *base=map_scratch();
        if(!base || bytes*count>VX_FRAME_BYTES-vx_used)return 0;
        data=base+vx_used;
        vx_used+=bytes*count;
    }
    glBindTexture(0,id);
    if(fread(data,bytes,count,f)!=count ||
       !tracked_texture(alpha?GL_RGB8_A5:GL_RGB16,64,64,flags|TEXGEN_TEXCOORD,data,NULL) ||
       !tracked_palette(alpha?8:16,vx_pal[index])){
        if(slot>=0 && current_map)free(data);
        return 0;
    }
    if(slot>=0){
        VxStream *s=vx_stream+slot;
        s->dst=(uintptr_t)glGetTexturePointer(id);
        s->bytes=bytes;s->rate=rate;s->count=count;s->phase=0;
        DC_FlushRange(data,bytes*count);
        s->pixels=data;
    }
    return 1;
}
static void vx_world(void){
    vx_used=0;
    FILE *f=fopen("nitro:/textures/vortex64.bin","rb");
    Scene *s=&loaded_map.scene;
    /* The BSP uses 32-texel coordinates, including sparse fourth corners. */
    for(unsigned i=0;i<s->triangle_count;i++){
        short *uv=(short *)s->uv[i];
        for(unsigned j=0;j<6;j++)uv[j]*=2;
    }
    for(unsigned i=0;i<s->quad_count;i++){
        short *uv=(short *)s->quads[i].uv;
        uv[0]*=2;uv[1]*=2;
    }
    for(unsigned i=0;i<uploaded_texture_count;i++){
        int slot=-1;
        unsigned frames=1,rate=0;
        for(unsigned p=0;p<PROCEDURAL_TEXTURE_COUNT;p++){
            const ProceduralTexture *d=procedural_textures+p;
            if(d->material==i){slot=p;frames=d->frames;rate=d->rate;break;}
        }
        int id=world_texture_usage[i]?game_texture_ids[i]:0;
        if(!vx_read(f,i,id,alpha_material[i],slot,frames,rate,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T)){
            textures_ready=0;break;
        }
        world_texture_sizes[i]=id?64:0;
    }
    if(f)fclose(f);
}
#endif
