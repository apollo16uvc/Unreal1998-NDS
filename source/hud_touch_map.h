#ifndef HUD_TOUCH_MAP_H
#define HUD_TOUCH_MAP_H
#include <stdint.h>
#include "hud_layout.h"
#include "hud_assets.h"

/* In bank H the console font uses 0..8 KiB, the maps 8..12 KiB, and
 * the 8-bit colour inventory tiles 12..32 KiB. */
enum { TILE_OFFSET=192 };
static inline void hud_touch_map(uint16_t *map,unsigned owned,int weapon,unsigned items,
                                 unsigned flares,int mag_art) {
    for(unsigned y=0;y<24;y++)for(unsigned x=0;x<32;x++){
        unsigned tile=touch_map[y*32+x];
        int slot=hud_touch_slot(x*8,y*8);
        if(slot>=0){
            int item=slot>=HUD_WEAPONS;
            unsigned local_x=x%(HUD_SLOT_WIDTH/8),local_y=(y-HUD_SLOT_Y/8)%(HUD_SLOT_HEIGHT/8);
            unsigned bit=1u<<(item?slot-HUD_WEAPONS:slot);
            if(((item?items:owned)&bit) && (slot!=1 || mag_art)){
                tile=touch_buttons[slot*12+local_y*4+local_x];
                if(!item && slot==weapon && !local_x && local_y==2)tile=TOUCH_SELECTED;
                if(slot==HUD_FLARE_SLOT && !local_y){
                    if(local_x==3)tile=touch_digits[flares%10];
                    if(local_x==2 && flares>=10)tile=touch_digits[flares/10];
                }
            }
        }
        map[y*32+x]=TILE_OFFSET+tile;
    }
}
#endif
