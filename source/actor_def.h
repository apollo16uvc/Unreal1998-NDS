#ifndef ACTOR_DEF_H
#define ACTOR_DEF_H
#include <stdint.h>
enum { ACTOR_HIDDEN=4 };
enum {
    ACTOR_TELEPORTER=1,ACTOR_TRIGGER,ACTOR_TRANSLATOR_EVENT,ACTOR_MOVER,ACTOR_DISPATCHER,ACTOR_SPECIAL_EVENT,
    ACTOR_EARTHQUAKE,ACTOR_EXPLOSION,ACTOR_MUSIC,ACTOR_DYNAMIC_SOUND,ACTOR_AMBIENT,ACTOR_BLOCK_ALL,ACTOR_ALARM,ACTOR_FACTORY,ACTOR_GLASS,ACTOR_SMOKE,ACTOR_TRIGGER_LIGHT,ACTOR_SPAWNPOINT,
    ACTOR_HEALTH=20,ACTOR_BANDAGES,ACTOR_SUPERHEALTH,ACTOR_CLIP,ACTOR_AUTOMAG,ACTOR_DISPERSION,
    ACTOR_ARMOR,ACTOR_KEVLAR,ACTOR_TRANSLATOR,ACTOR_FRUIT,ACTOR_WEAPON_POWERUP,ACTOR_CHAIR,ACTOR_BLOCK_MONSTERS,
    ACTOR_SKAARJ=50,ACTOR_BRUTE,ACTOR_TENTACLE,ACTOR_MANTA,ACTOR_NALI
};
typedef struct {
    uint16_t type,flags,tag,event;
    int16_t position[3];
    uint16_t radius,height,export_index;
    int32_t data[16];
} ActorDef;
typedef struct { int16_t position[3],padding;int32_t rotation[3]; } MoverKey;
typedef struct {
    uint16_t actor,first,count,key_count,mode,move_ticks,stay_ticks,flags;
    MoverKey keys[8];
} MoverDef;
typedef struct { int16_t points[9],uv[6];uint16_t color;uint8_t material,flags; } MoverTriangle;
#endif
