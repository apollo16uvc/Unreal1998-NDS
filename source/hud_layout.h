#ifndef HUD_LAYOUT_H
#define HUD_LAYOUT_H
#include "item_amounts.h"
enum {
    HUD_WEAPONS = 10, HUD_ITEMS = ITEM_COUNT, HUD_SLOT_WIDTH = 32, HUD_SLOT_HEIGHT = 24,
    HUD_SLOT_Y = 120,
    HUD_TAB_X = 256-HUD_SLOT_WIDTH, HUD_TAB_Y = 192-HUD_SLOT_HEIGHT,
    HUD_TRANSLATOR_SLOT = HUD_WEAPONS, HUD_FLARE_SLOT
};
/* Shared by the visible hardware tab and the blank inventory return cell. */
static inline int hud_view_tab(int x,int y) {
    return x>=HUD_TAB_X && x<256 && y>=HUD_TAB_Y && y<192;
}
/* Cells contain gameplay slot IDs, independent of their touch-screen position.
 * Both hit testing and the background tile map use this layout. */
static inline int hud_touch_slot(int x,int y) {
    static const int8_t slots[3][8]={
        {0, 1, 2, HUD_TRANSLATOR_SLOT, HUD_FLARE_SLOT, HUD_WEAPONS+ITEM_FLASHLIGHT,
         HUD_WEAPONS+ITEM_SEARCHLIGHT, HUD_WEAPONS+ITEM_BOOTS},
        {4, 5, 6, 7, HUD_WEAPONS+ITEM_SCUBA, HUD_WEAPONS+ITEM_SEEDS,
         HUD_WEAPONS+ITEM_INVISIBILITY, HUD_WEAPONS+ITEM_DAMPENER},
        {8, 9, 3, HUD_WEAPONS+ITEM_AMPLIFIER, HUD_WEAPONS+ITEM_FORCEFIELD,
         HUD_WEAPONS+ITEM_VOICEBOX, HUD_WEAPONS+ITEM_TOXIN, -1}
    };
    if((unsigned)x>=256 || y<HUD_SLOT_Y || y>=192)return -1;
    return slots[(y-HUD_SLOT_Y)/HUD_SLOT_HEIGHT][x/HUD_SLOT_WIDTH];
}
#endif
