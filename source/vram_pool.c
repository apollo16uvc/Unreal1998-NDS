#include "vram_pool.h"
#include <string.h>
#include <stdint.h>
#define RESOURCE_LIMIT 512
#define PALETTE_LIMIT 128
typedef struct {int name;unsigned tex,pal;} Resource;
typedef struct {const void *source;int name;unsigned colors,pool;} Palette;
static Resource resources[RESOURCE_LIMIT];
static Palette palettes[PALETTE_LIMIT];
static unsigned selected_pool;
static unsigned shared_bytes[3],shared_counts[3];
static int bound_name;
unsigned texture_vram_bytes,palette_vram_bytes;
unsigned vram_texture_live[4],vram_palette_live[3];
unsigned vram_texture_spills,vram_palette_spills,vram_registry_failures,vram_address_errors;
unsigned vram_palette_shared_bytes,vram_palette_shared_count;
static uint16_t *const banks[]={VRAM_A,VRAM_B,VRAM_C,VRAM_D,VRAM_E,VRAM_F,VRAM_G};
static Resource *resource(int name,int create) {
    Resource *empty=NULL;
    for(unsigned i=0;i<RESOURCE_LIMIT;i++){
        if(resources[i].name==name)return &resources[i];
        if(!resources[i].name && !empty)empty=&resources[i];
    }
    if(create && empty){empty->name=name;return empty;}
    if(create)vram_registry_failures++;
    return NULL;
}
static void account(void *pointer,unsigned bytes,int palette,int add) {
    uintptr_t p=(uintptr_t)pointer;
    unsigned remaining=bytes,first=palette?4:0,last=palette?7:4;
    for(unsigned i=first;i<last;i++){
        uintptr_t base=(uintptr_t)banks[i],end=base+(i<4?131072:i==4?65536:16384);
        uintptr_t lo=p>base?p:base,hi=p+bytes<end?p+bytes:end;
        if(hi>lo){unsigned n=(unsigned)(hi-lo);unsigned *used=palette?&vram_palette_live[i-4]:&vram_texture_live[i];if(add)*used+=n;else *used-=n;remaining-=n;}
    }
    if(remaining)vram_address_errors++;
}
void vram_pool_select(unsigned pool) {
    selected_pool=pool;
    unsigned texture_mask=pool==VRAM_POOL_MAP?3:pool==VRAM_POOL_MODEL?4:8;
    unsigned palette_mask=pool==VRAM_POOL_MAP?16:pool==VRAM_POOL_MODEL?32:64;
#ifdef HAVE_UNREAL_HUD
    if(pool==VRAM_POOL_EFFECT)palette_mask=16; /* E, shared with map palettes; G holds the HUD. */
#endif
    for(unsigned i=0;i<7;i++){
        if((texture_mask|palette_mask)&(1u<<i))glUnlockVRAMBank(banks[i]);else glLockVRAMBank(banks[i]);
    }
}
/* Use small holes before consuming a larger free bank. Live totals are
 * estimates of contiguous capacity. The normal texture upload retries
 * across all banks when a selected bank is fragmented. */
void vram_pool_mip_bank(unsigned bytes) {
    unsigned best=4,smallest=131073;
    for(unsigned i=0;i<4;i++){
        unsigned available=131072-vram_texture_live[i];
        if(available>=bytes && available<smallest){
            best=i;
            smallest=available;
        }
    }
    for(unsigned i=0;i<4;i++){
        if(best==4 || i==best)glUnlockVRAMBank(banks[i]);
        else glLockVRAMBank(banks[i]);
    }
}
void vram_pool_reset_map(void) {
    vram_palette_shared_bytes-=shared_bytes[VRAM_POOL_MAP];vram_palette_shared_count-=shared_counts[VRAM_POOL_MAP];
    shared_bytes[VRAM_POOL_MAP]=shared_counts[VRAM_POOL_MAP]=0;
    /* Map source pointers are valid only until upload storage is discarded. */
    for(unsigned i=0;i<PALETTE_LIMIT;i++)if(palettes[i].pool==VRAM_POOL_MAP)palettes[i]=(Palette){0};
}
int vram_pool_bind(int target,int name){bound_name=name;return glBindTexture(target,name);}
int vram_pool_texture(GL_TEXTURE_TYPE_ENUM format,int width,int height,int params,const void *pixels,const void *palette) {
    Resource *r=resource(bound_name,1);if(!r)return 0;
    int ok=glTexImageNtr2D(format,width,height,params,pixels,palette);
    if(!ok){for(unsigned i=0;i<4;i++)glUnlockVRAMBank(banks[i]);ok=glTexImageNtr2D(format,width,height,params,pixels,palette);vram_pool_select(selected_pool);if(ok)vram_texture_spills++;}
    if(ok){unsigned bytes=(unsigned)width*(unsigned)height*(format==GL_RGBA?2:1);if(format==GL_RGB16)bytes/=2;else if(format==GL_RGB4)bytes/=4;r->tex=bytes;texture_vram_bytes+=bytes;account(glGetTexturePointer(bound_name),bytes,0,1);}
    return ok;
}
int vram_pool_palette(int colors,const void *source) {
    Resource *r=resource(bound_name,1);if(!r)return 0;
    for(unsigned i=0;i<PALETTE_LIMIT;i++){
        Palette *p=&palettes[i];
        if(p->name && p->pool==selected_pool && p->colors==(unsigned)colors && !memcmp(source,p->source,(size_t)colors*2)){
            if(glAssignColorTable(0,p->name)){vram_palette_shared_count++;vram_palette_shared_bytes+=(unsigned)colors*2;shared_counts[selected_pool]++;shared_bytes[selected_pool]+=(unsigned)colors*2;return 1;}
        }
    }
    int ok=glColorTableNtr(colors,source);
    if(!ok){glUnlockVRAMBank(VRAM_E);glUnlockVRAMBank(VRAM_F);if((VRAM_G_CR&7)==3)glUnlockVRAMBank(VRAM_G);ok=glColorTableNtr(colors,source);vram_pool_select(selected_pool);if(ok)vram_palette_spills++;}
    if(ok){unsigned bytes=(unsigned)colors*2;r->pal=bytes;palette_vram_bytes+=bytes;account(glGetColorTablePointer(bound_name),bytes,1,1);
        for(unsigned i=0;i<PALETTE_LIMIT;i++)if(!palettes[i].name){palettes[i]=(Palette){source,bound_name,(unsigned)colors,selected_pool};break;}
    }
    return ok;
}
int vram_pool_delete(int n,int *names) {
    for(int k=0;k<n;k++){
        Resource *r=resource(names[k],0);if(!r)continue;
        if(r->tex){account(glGetTexturePointer(r->name),r->tex,0,0);texture_vram_bytes-=r->tex;}
        int successor=0;
        if(r->pal){
            void *address=glGetColorTablePointer(r->name);
            for(unsigned i=0;i<RESOURCE_LIMIT;i++)if(resources[i].name && &resources[i]!=r && !resources[i].pal && glGetColorTablePointer(resources[i].name)==address){resources[i].pal=r->pal;successor=resources[i].name;break;}
            if(!successor){account(address,r->pal,1,0);palette_vram_bytes-=r->pal;}
        }
        for(unsigned i=0;i<PALETTE_LIMIT;i++)if(palettes[i].name==r->name)palettes[i]=(Palette){0};
        *r=(Resource){0};
    }
    return glDeleteTextures(n,names);
}
