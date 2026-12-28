#ifndef NYLEVE_FX_H
#define NYLEVE_FX_H
/* Preload the eight phases once. Each animation has a shared palette.
 * Never read from the cartridge during texture selection. */
static const uint8_t ny_fx_material[]={50,58,59,60,69,86};
enum { NY_FX_COUNT=sizeof(ny_fx_material),NY_PHASES=8 };
/* The model bank is idle during texture upload. Stage all static tiles,
 * palettes and first frames there. A failed animation allocation can only
 * freeze that effect, never expose the map's placeholder textures. */
static uint8_t *map_scratch(void);
typedef struct { uint16_t palette[256]; uint8_t pixels[4096]; } NyFirst;
static unsigned char ny_fx_slot[GAME_TEXTURE_COUNT];
typedef struct { uint8_t pixels[2048]; uint16_t palette[16]; } NyTile;
typedef struct { NyFirst first[NY_FX_COUNT]; NyTile tiles[91]; } NyArt;
static uint8_t *ny_stream[NY_FX_COUNT];
static unsigned ny_stride(unsigned i){
    unsigned m=ny_fx_material[i];
    return (m==50 || m==59)?2048:4096;
}
static void ny_free_streams(void){
    for(unsigned i=0;i<NY_FX_COUNT;i++){free(ny_stream[i]);ny_stream[i]=NULL;}
}
static NyArt *ny_fx_read(void){
    if(!current_map)return NULL;
    NyArt *art=(NyArt *)map_scratch();
    if(!art)return NULL;
    FILE *f=fopen("nitro:/maps/nyleve.fx","rb");
    if(!f)return NULL;
    for(unsigned i=0;i<NY_FX_COUNT;i++){
        NyFirst *first=art->first+i;
        if(fread(first,sizeof(*first),1,f)!=1)goto fail;
        unsigned stride=ny_stride(i);
        uint8_t *frames=ny_stream[i]=malloc(NY_PHASES*stride);
        if(!frames){
            if(fseek(f,(NY_PHASES-1)*4096,SEEK_CUR))goto fail;
            continue;
        }
        memcpy(frames,first->pixels,stride);
        for(unsigned j=1;j<NY_PHASES;j++){
            if(fread(frames+j*stride,stride,1,f)!=1)goto fail;
            // The on-disk frames are padded even for packed 4-bit art.
            if(stride<4096 && fseek(f,4096-stride,SEEK_CUR))goto fail;
        }
        DC_FlushRange(frames,NY_PHASES*stride);
    }
    if(fread(art->tiles,sizeof(art->tiles),1,f)!=1)goto fail;
    fclose(f);
    for(unsigned i=0;i<NY_FX_COUNT;i++)ny_fx_slot[ny_fx_material[i]]=i+1;
    /* The original importer used a 256-square placeholder for four
     * procedural materials. Restore the authored UV scale, including
     * sparse fourth vertices, before any render caches see them. */
    Scene *s=&loaded_map.scene;
    for(unsigned i=0;i<s->triangle_count+s->quad_count;i++){
        int quad=i>=s->triangle_count;
        const SceneQuad *q=quad?s->quads+(i-s->triangle_count):NULL;
        unsigned material=s->materials[quad?q->primitive:i];

        int16_t *uv=(int16_t *)(quad?q->uv:s->uv[i]);
        int u=material==69?16:material==60?8:(material==58||material==59)?4:2;
        int v=material==69?8:(material>=58 && material<=60)?4:2;
        for(int j=0;j<(quad?2:6);j+=2){uv[j]*=u;uv[j+1]*=v;}
    }
    return art;
fail:
    fclose(f);
    ny_free_streams();
    return NULL;
}
/* Keep one VRAM slot per material. Service at most two frames per
 * VBlank, starting after the last material serviced. The four fast
 * textures change every four ticks and two slow ones every six. */
static volatile unsigned ny_frames;
static uintptr_t ny_dest[NY_FX_COUNT];
static uint8_t ny_phase[NY_FX_COUNT],ny_cursor;
static int frame_upload(uintptr_t dst,const uint8_t *src,unsigned bytes){
        unsigned bank=(dst-(uintptr_t)VRAM_A)>>17;
        if(bank>=4 || dst+bytes>(uintptr_t)VRAM_D+131072)return 0;
        volatile uint8_t *reg=&VRAM_A_CR+bank;
        unsigned cross=(dst&131071)+bytes>131072;
        uint8_t a=reg[0],b=cross?reg[1]:0;
        if((a&7)!=3 || (cross && (b&7)!=3))return 0;
        reg[0]=VRAM_ENABLE;
        if(cross)reg[1]=VRAM_ENABLE;
        dmaCopyWords(3,src,(void *)dst,bytes);
        reg[0]=a;
        if(cross)reg[1]=b;
        return 1;
}
static void ny_animate(void){
    if(!ny_frames)return;
    for(unsigned j=0,left=2;j<NY_FX_COUNT && left && REG_VCOUNT<201;j++){
        unsigned i=ny_cursor,m=ny_fx_material[i];
        ny_cursor=(i+1)%NY_FX_COUNT;
        unsigned phase=(campaign.ticks/((m==50 || m==86)?6:4))&7;
        if(!ny_stream[i] || !ny_dest[i] || phase==ny_phase[i])continue;
        uintptr_t dst=ny_dest[i];
        unsigned bytes=ny_stride(i);
        if(!frame_upload(dst,ny_stream[i]+phase*bytes,bytes))continue;
        ny_phase[i]=phase;
        left--;
    }
}
static void ny_fx_upload(NyArt *art){
    if(!art)return;
    for(unsigned i=0;i<NY_FX_COUNT;i++){
        ny_phase[i]=0;
        ny_dest[i]=(uintptr_t)glGetTexturePointer(game_texture_ids[ny_fx_material[i]]);
    }
    ny_cursor=0;
    ny_frames=1;
}
static void ny_fx_release(void){
    ny_frames=0;
    ny_free_streams();
    memset(ny_fx_slot,0,sizeof(ny_fx_slot));
}
#endif
