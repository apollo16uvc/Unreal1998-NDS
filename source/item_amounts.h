#ifndef ITEM_AMOUNTS_H
#define ITEM_AMOUNTS_H
#include <stdint.h>
enum {
    ITEM_TRANSLATOR, ITEM_FLARE, ITEM_FLASHLIGHT, ITEM_SEARCHLIGHT, ITEM_BOOTS,
    ITEM_SCUBA, ITEM_SEEDS, ITEM_INVISIBILITY, ITEM_DAMPENER, ITEM_AMPLIFIER,
    ITEM_FORCEFIELD, ITEM_VOICEBOX, ITEM_TOXIN, ITEM_COUNT
};
typedef struct {
    uint16_t amount[ITEM_COUNT];
    uint16_t active;
} ItemAmounts;
/* PC default Charge values. Flares and seeds are unbounded stacks. Their
 * meter uses three pixels per copy up to ten; the numeric display carries the exact count. */
static inline unsigned item_capacity(unsigned item) {
    static const uint16_t capacity[ITEM_COUNT]={0,0,800,20000,3,1200,0,100,200,1000,130,100,50};
    return capacity[item];
}
static inline unsigned item_meter(unsigned item,unsigned amount) {
    if(item==ITEM_TRANSLATOR || !amount)return 0;
    unsigned cap=item_capacity(item);
    if(!cap)return amount<10?amount*3:30;
    if(amount>=cap)return 30;
    unsigned width=amount*30/cap;
    return width?width:1;
}
#endif
