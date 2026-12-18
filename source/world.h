#ifndef WORLD_H
#define WORLD_H

#define MAP_SIZE 12
#define BEACONS 3
typedef struct { float x, z; } Point;
typedef struct {
    float x, z, yaw, pitch;
    unsigned collected;
    int won, paused;
} World;
extern const char level[MAP_SIZE][MAP_SIZE + 1];
extern const Point beacons[BEACONS];
void world_reset(World *w);
int world_solid(int x, int z);
void world_tick(World *w, float forward, float strafe, float turn, float look);
#endif
