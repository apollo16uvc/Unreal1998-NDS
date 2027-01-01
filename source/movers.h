#ifndef MOVERS_H
#define MOVERS_H
#include "map_file.h"
#include "player.h"
/* State numbers mirror the supported Mover.uc states, not package name IDs. */
enum { MOVER_TIMED=1,MOVER_CONTROL,MOVER_TOGGLE,MOVER_BUMP,MOVER_STAND };
typedef struct {
    int position[3],rotation[3],start_position[3],start_rotation[3];
    unsigned key,target,elapsed,wait,active,direction,locked,contacts,bumped,events;
    SceneBounds bounds;
} MoverState;
typedef struct {
    const MapFile *map;
    MoverState *states;
    int16_t (*triangles)[9];
} Movers;
int movers_init(Movers *m,const MapFile *map);
void movers_rebuild(Movers *m);
void movers_release(Movers *m);
void movers_trigger(Movers *m,unsigned actor,int untrigger);
void movers_tick(Movers *m,Player *p);
/* Clearance probes for AI, physics and spawn placement never signal a bump. */
int movers_clear(Movers *m,const int32_t point[3],const int32_t extent[3]);
int movers_open(void *context,const int32_t point[3],const int32_t extent[3]);
int movers_trace(const Movers *m,const int32_t start[3],const int32_t end[3],SceneHit *hit,unsigned *actor);
unsigned movers_revision(void);
int movers_block_sight(const Movers *m,const int32_t start[3],const int32_t end[3]);
int movers_trace_opaque(const Movers *m,const int32_t start[3],const int32_t end[3],SceneHit *hit,unsigned *actor);
/* Triangle/AABB separating-axis test, also used by collision regression tests. */
int mover_triangle_box(const int16_t triangle[9],const int32_t point[3],const int32_t extent[3]);
#endif
