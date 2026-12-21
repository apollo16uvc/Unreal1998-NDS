#ifndef UNREAL_HUD_H
#define UNREAL_HUD_H
#include "hud_layout.h"
enum {HUD_VIEW_HEIGHT=160};
static inline unsigned unreal_ammo_height(unsigned amount,unsigned capacity) {
    if(!capacity)return 0;
    return amount>=capacity?16:16*amount/capacity;
}
int unreal_hud_init(unsigned short *staged,const unsigned short *palette);
unsigned unreal_status_vram(void);
unsigned unreal_touch_vram(void);
int unreal_mag_hud(int enabled);
void unreal_status_draw(int health,int armor,int kevlar,int weapon,unsigned owned,
                        const unsigned ammo[2],unsigned pistol_capacity);
void unreal_touch_draw(int visible,unsigned owned,int weapon,int translator,const ItemAmounts *items);
#endif
