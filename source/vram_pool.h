#ifndef VRAM_POOL_H
#define VRAM_POOL_H
#include <nds.h>
enum {VRAM_POOL_MAP,VRAM_POOL_MODEL,VRAM_POOL_EFFECT};
extern unsigned texture_vram_bytes,palette_vram_bytes;
extern unsigned vram_texture_live[4],vram_palette_live[3];
extern unsigned vram_texture_spills,vram_palette_spills,vram_registry_failures,vram_address_errors;
extern unsigned vram_palette_shared_bytes,vram_palette_shared_count;
void vram_pool_select(unsigned pool);
void vram_pool_reset_map(void);
void vram_pool_mip_bank(unsigned bytes);
int vram_pool_bind(int target,int name);
int vram_pool_delete(int n,int *names);
int vram_pool_texture(GL_TEXTURE_TYPE_ENUM format,int width,int height,int params,const void *pixels,const void *palette);
int vram_pool_palette(int colors,const void *palette);
#endif
