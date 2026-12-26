#include "movers.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void setup(MapFile *map,MoverDef *def,MoverTriangle mesh[2],int mode) {
    *def=(MoverDef){.count=2,.key_count=2,.mode=(uint16_t)mode,.move_ticks=10,.stay_ticks=5,.flags=6};
    def->keys[1].position[1]=100;
    mesh[0]=(MoverTriangle){.points={-100,-100,0,100,-100,0,100,100,0}};
    mesh[1]=(MoverTriangle){.points={-100,-100,0,100,100,0,-100,100,0}};
    *map=(MapFile){.scene={.root_outside=1},.movers=def,.mover_triangles=mesh,.mover_count=1,.mover_triangle_count=2};
}
int main(void) {
    int16_t t[9]={0,0,0,100,0,0,0,100,0};int32_t point[3]={10,10,0},extent[3]={2,2,2};
    assert(mover_triangle_box(t,point,extent));point[0]=90;point[1]=90;assert(!mover_triangle_box(t,point,extent));
    point[0]=10;point[1]=10;point[2]=2;assert(!mover_triangle_box(t,point,extent));
    MapFile map;MoverDef def;MoverTriangle mesh[2];Movers m;Player p={.scale=65536,.health=100};
    p.position[1]=40*65536;
    setup(&map,&def,mesh,MOVER_TIMED);assert(movers_init(&m,&map));
    int32_t box[3]={17,39,17},at[3]={0,38,0};assert(!movers_open(&m,at,box));at[1]=40;assert(movers_open(&m,at,box));
    int32_t from[3]={0,30,0},to[3]={0,-30,0};SceneHit hit;unsigned actor=99;
    assert(movers_trace(&m,from,to,&hit,&actor) && actor==0);
    assert(movers_block_sight(&m,from,to));
    mesh[0].flags=mesh[1].flags=8;
    assert(!movers_block_sight(&m,from,to));
    mesh[0].flags=mesh[1].flags=0;
    assert(hit.position[1]==0 && hit.fraction==32768 && hit.normal[1]>16000);
    /* Start outside the candidate volume, then restore the same brush
     * inside it without changing the player. A cache hit must still bump. */
    unsigned old_revision=movers_revision();
    m.states[0].position[1]=800;movers_rebuild(&m);
    assert(old_revision!=movers_revision());
    at[1]=38;
    assert(movers_open(&m,at,box) && !movers_block_sight(&m,from,to));
    m.states[0].position[1]=0;movers_rebuild(&m);
    assert(!movers_open(&m,at,box));
    m.states[0].bumped=0;
    assert(!movers_open(&m,at,box) && m.states[0].bumped);
    from[0]=300;to[0]=300;assert(!movers_trace(&m,from,to,&hit,&actor));
    p.position[0]=300*65536;
    movers_trigger(&m,0,0);
    for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    assert(m.states[0].key==1 && m.states[0].position[1]==100 && (m.states[0].events&1));
    for(int tick=0;tick<15;tick++)movers_tick(&m,&p);
    assert(!m.states[0].key && !m.states[0].active && !m.states[0].position[1]);movers_release(&m);
    setup(&map,&def,mesh,MOVER_CONTROL);assert(movers_init(&m,&map));
    movers_trigger(&m,0,0);movers_trigger(&m,0,0);
    for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    movers_trigger(&m,0,1);assert(!m.states[0].active);
    movers_trigger(&m,0,1);assert(m.states[0].active && !m.states[0].direction);
    for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    assert(!m.states[0].key);movers_release(&m);
    setup(&map,&def,mesh,MOVER_TOGGLE);def.flags|=8;assert(movers_init(&m,&map));
    movers_trigger(&m,0,0);
    for(int tick=0;tick<3;tick++)movers_tick(&m,&p);
    assert(abs(m.states[0].position[1]-30)<=1); /* Q16 interpolation quantizes to model units. */
    movers_trigger(&m,0,0);
    for(int tick=0;tick<3;tick++)movers_tick(&m,&p);
    assert(!m.states[0].active && !m.states[0].key && !m.states[0].position[1]);
    movers_trigger(&m,0,0);for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    assert(m.states[0].key==1 && !m.states[0].locked);
    movers_trigger(&m,0,0);for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    assert(!m.states[0].key);movers_release(&m);
    setup(&map,&def,mesh,MOVER_STAND);assert(movers_init(&m,&map));
    p.position[0]=0;p.position[1]=40*65536;p.grounded=1;
    for(int tick=0;tick<10;tick++)movers_tick(&m,&p);
    assert(m.states[0].key==1 && p.position[1]==140*65536);movers_release(&m);
    setup(&map,&def,mesh,MOVER_TOGGLE);def.keys[0].rotation[1]=8192;
    assert(movers_init(&m,&map));
    /* Literal ABrush::BuildCoords yaw: local UE(100,-100,0) -> UE(100,100,0) -> DS(100,0,-100). */
    assert(m.triangles[0][3]==100 && m.triangles[0][4]==0 && m.triangles[0][5]==-100);movers_release(&m);
    def.keys[0].rotation[1]=-8192; /* Mover54 wall switch */
    assert(movers_init(&m,&map));
    assert(m.triangles[0][3]==-100 && m.triangles[0][4]==0 && m.triangles[0][5]==100);movers_release(&m);
    puts("PASS: triangle collision, timed doors, trigger reference counts, lift carrying and original brush rotation");
}
