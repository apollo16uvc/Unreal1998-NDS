#ifndef PLAYER_H
#define PLAYER_H
#include "scene.h"
/* Original Human defaults: radius 17, half-height 39, eye 23; UnrealIPlayer
 * speed 400, acceleration 2048; Pawn jump 325; ZoneInfo gravity -950. */
typedef struct {
    int32_t position[3],velocity[3]; /* Q16 model units, and units per 60Hz tick */
    int scale,grounded,health,armor;
    int32_t eye;
    unsigned jumps,landings,steps;
    int (*dynamic_open)(void *context,const int32_t point[3],const int32_t extent[3]);
    void *dynamic_context;
    struct { int32_t point[3];int open; } collision_cache[8];
    unsigned cache_count,cache_next;
    int hop_axis; /* Axis + 1 while rising against a climbable lip. */
    int swimming,landing_speed;
} Player;
int player_reset(Player *p,const Scene *scene,int unit_scale_q16);
void player_tick(Player *p,const Scene *scene,SceneCamera *camera,int forward,int strafe,int jump,int turn,int look);
void player_camera(const Player *p,SceneCamera *camera);
#endif
