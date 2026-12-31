#include "campaign.h"
#include "dispersion.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* Use public game entry points to exercise optional feedback the full route
 * cannot guarantee: firing into a body, throwing a flare, crossing water. */
static void feedback_test(void) {
    static const char names[]="MaleBodyTwo\0Flare\0WaterZone";
    ActorDef actors[]={
        {.flags=2,.position={130,0,0},.radius=30,.height=40},
        {.flags=2,.radius=13,.height=8,.data={12}},
        {.flags=2,.position={0,-120,0},.data={18}},
        {.type=ACTOR_KEVLAR,.flags=2,.radius=20,.height=20,.data={100}}
    };
    ScenePlane plane={.normal={0,16384,0},.front=-1,.back=-1};
    uint8_t zones[][2]={{2,1}};
    MapFile m={.unit_scale_q16=65536,.actors=actors,.actor_count=4,
        .strings=names,.string_bytes=sizeof(names),
        .scene={.planes=&plane,.plane_count=1,.plane_zones=zones,.root_outside=1}};
    Campaign c;assert(campaign_init(&c,&m,0));assert(c.water_zones==(1u<<2));
    Player p={.scale=65536,.health=100,.position={0,65536,0}};
    Combat b={.owned=1,.ammo={50,0}};SceneCamera camera={.yaw=8192};
    campaign_tick(&c,&p,&b,&camera);
    assert(c.items.amount[ITEM_FLARE]==1 && c.pickup_sound==6 && c.states[3].used);
    p.position[1]=-2*65536;
    campaign_tick(&c,&p,&b,&camera);
    assert(c.cue_count && c.cues[c.cue_count-1].kind==CUE_WATER_IN);
    assert(c.effects[0].kind==FX_RING && abs(c.effects[0].position[1])<=1);
    p.position[1]=65536;campaign_tick(&c,&p,&b,&camera);
    assert(c.cues[c.cue_count-1].kind==CUE_WATER_OUT);
    for(int shot=0;shot<3;shot++) {
        c.projectiles[0]=(CampaignProjectile){.position={0,65536,0},.velocity={150*65536,0,0},.life=360,.damage=15};
        campaign_tick(&c,&p,&b,&camera);
        unsigned end=c.cue_count;
        if(shot==2){assert(end && c.cues[end-1].kind==CUE_GIB);end--;}
        assert(end && c.cues[end-1].kind==CUE_IMPACT);
        assert(c.cues[end-1].point[0]>=99 && c.cues[end-1].point[0]<=101);
    }
    assert(c.states[0].used);
    unsigned chunks=0;
    for(unsigned i=0;i<32;i++)chunks+=c.debris[i].kind==3;
    assert(chunks==4);
    campaign_throw_flare(&c,&p,&camera);assert(!c.items.amount[ITEM_FLARE] && c.cues[c.cue_count-1].kind==CUE_FLARE);
    unsigned slot=0;while(slot<32 && c.debris[slot].kind!=5)slot++;
    assert(slot<32 && c.debris[slot].velocity[0]>0);c.debris[slot].life=1;
    campaign_tick(&c,&p,&b,&camera);
    assert(!c.debris[slot].life && c.cues[c.cue_count-1].kind==CUE_FLARE_END);
    campaign_release(&c);
}
static void execution_and_translator_test(void) {
    const char names[]="MaleBodyThree";
    ActorDef actors[]={
        {.type=ACTOR_EXPLOSION,.flags=2,.tag=7,.data={100*256,256}},
        {.flags=2,.radius=77,.position={37,0,0}},
        {.flags=2|ACTOR_HIDDEN,.radius=77,.position={37,0,0}},
        {.flags=2,.radius=77,.position={700,0,0}},
        {.type=ACTOR_TRANSLATOR,.flags=2,.position={400,0,0},.radius=60,.height=50}
    };
    MapFile m={.unit_scale_q16=65536,.actors=actors,.actor_count=5,.scene={.root_outside=1},
               .strings=names,.string_bytes=sizeof(names)};
    Campaign c;Combat b={0};SceneCamera eye={0};
    Player p={.scale=65536,.health=100,.position={400*65536,0,0}};
    assert(campaign_init(&c,&m,0));assert(!c.states[4].used);
    campaign_event(&c,7,0);campaign_tick(&c,&p,&b,&eye);
    assert(c.has_translator && c.states[4].used && !c.states[1].used);
    campaign_tick(&c,&p,&b,&eye);
    assert(c.states[1].used && !c.states[2].used && !c.states[3].used);
    unsigned parts=0;
    for(unsigned i=0;i<32;i++)if(c.debris[i].kind==3 && c.debris[i].life){
        assert(c.debris[i].owner==1);parts++;
    }
    assert(parts==4);campaign_release(&c);
    assert(campaign_init(&c,&m,1));assert(c.has_translator && c.states[4].used);
    campaign_release(&c);
}
static void consumable_amounts_test(void) {
    static const char names[]="Flashlight\0SCUBAGear\0ToxinSuit";
    ActorDef actors[3]={
        {.flags=2,.radius=20,.height=20,.data={0}},
        {.flags=2,.radius=20,.height=20,.data={11}},
        {.flags=2,.radius=20,.height=20,.data={21}}
    };
    MapFile m={.unit_scale_q16=65536,.actors=actors,.actor_count=3,
               .strings=names,.string_bytes=sizeof(names)};
    Campaign c;assert(campaign_init(&c,&m,0));
    Player p={.scale=65536,.health=100};Combat b={0};SceneCamera camera={0};
    campaign_tick(&c,&p,&b,&camera);
    assert(c.items.amount[ITEM_FLASHLIGHT]==800 && c.items.amount[ITEM_SCUBA]==1200);
    assert(c.items.amount[ITEM_TOXIN]==50);
    campaign_damage(&c,&p,10);assert(c.items.amount[ITEM_TOXIN]==45 && p.health==95);
    campaign_toggle_item(&c,ITEM_FLASHLIGHT);campaign_toggle_item(&c,ITEM_SCUBA);
    for(unsigned t=0;t<60;t++)campaign_tick(&c,&p,&b,&camera);
    assert(c.items.amount[ITEM_FLASHLIGHT]==790 && c.items.amount[ITEM_SCUBA]==1190);
    camera.paused=1;
    for(unsigned t=0;t<12;t++)campaign_tick(&c,&p,&b,&camera);
    assert(c.items.amount[ITEM_FLASHLIGHT]==790);
    camera.paused=0;
    campaign_toggle_item(&c,ITEM_FLASHLIGHT);c.items.amount[ITEM_SCUBA]=1;
    for(unsigned t=0;t<6;t++)campaign_tick(&c,&p,&b,&camera);
    assert(c.items.amount[ITEM_FLASHLIGHT]==790 && c.items.amount[ITEM_SCUBA]==0 && !c.items.active);
    campaign_release(&c);
}
int main(void) {
    consumable_amounts_test();
    execution_and_translator_test();
    feedback_test();
    ActorDef actors[5]={
        {.type=ACTOR_SPECIAL_EVENT,.flags=2,.tag=21,.data={0,2,1,42}},
        {.type=ACTOR_DISPATCHER,.flags=2,.tag=22,.data={21}},
        {.type=ACTOR_EARTHQUAKE,.flags=2,.tag=23,.data={400,60,1000,1}},
        {.type=ACTOR_BLOCK_ALL,.flags=2,.position={100,0,0},.radius=20,.height=20,.data={1}},
        {.type=ACTOR_SPECIAL_EVENT,.flags=2,.tag=24,.data={0,0,3,42}}
    };
    MapFile map={.scene={.root_outside=1,.far_clip=1000},.unit_scale_q16=65536,.actors=actors,.actor_count=5,.strings="",.string_bytes=1};
    Campaign c;assert(campaign_init(&c,&map,0));Player p={.scale=65536,.health=12,.grounded=1};Combat b;combat_campaign_reset(&b);SceneCamera camera={.yaw=8192};
    campaign_event(&c,21,0);campaign_tick(&c,&p,&b,&camera);assert(p.health==10);
    campaign_event(&c,22,0);campaign_tick(&c,&p,&b,&camera);assert(p.health==10); /* Dispatcher is Other, not the player. */
    campaign_event(&c,24,0);campaign_tick(&c,&p,&b,&camera);assert(c.sound_count && c.sounds[c.sound_count-1].sample==42);
    campaign_event(&c,23,0);campaign_tick(&c,&p,&b,&camera);assert(c.shake_ticks==60);
    /* A quake timer must check the current radius, including after leaving it. */
    p.position[0]=2000*65536;p.grounded=1;p.velocity[1]=0;
    for(int tick=0;tick<30;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(p.grounded && p.velocity[1]==0);
    p.position[0]=0;
    unsigned ticks=c.ticks;camera.paused=1;campaign_tick(&c,&p,&b,&camera);assert(c.ticks==ticks && c.shake_ticks==30);camera.paused=0;
    int32_t at[3]={70,0,0},extent[3]={17,39,17};assert(!campaign_open(&c,at,extent));at[0]=60;assert(campaign_open(&c,at,extent));
    c.armor_absorption=80;p.armor=100;campaign_damage(&c,&p,10);assert(p.health==8 && p.armor==92);
    campaign_release(&c);

    ActorDef npc={.type=ACTOR_SKAARJ,.flags=2,.position={130,0,0},.radius=35,.height=46,.data={210}};
    map.actors=&npc;map.actor_count=1;assert(campaign_init(&c,&map,0));p=(Player){.scale=65536,.health=100};b=(Combat){.owned=1,.ammo={50,0}};camera=(SceneCamera){.yaw=8192};
    assert(campaign_weapon_tick(&c,&b,&map.scene,&camera,1,0,0)==1);campaign_shot(&c,&b,15);
    assert(c.projectiles[0].life==360 && c.states[0].health==210 && !b.impact_life);
    for(int tick=0;tick<6;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].health==195 && !c.projectiles[0].life && c.impact_sound);
    b=(Combat){.owned=1,.ammo={50,0}};
    int event=campaign_weapon_tick(&c,&b,&map.scene,&camera,0,1,0);assert(event==3 && b.ammo[0]==49);
    for(int tick=1;tick<120;tick++)event=campaign_weapon_tick(&c,&b,&map.scene,&camera,0,1,0);
    assert(event==1 && c.next_charged && c.next_damage>=27 && c.next_damage<=29 && b.ammo[0]==43);
    campaign_shot(&c,&b,15);for(int tick=0;tick<6;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].health<180 && p.health<100);
    b.ammo[0]=0;c.recharge=66;for(int tick=0;tick<66;tick++)campaign_tick(&c,&p,&b,&camera);assert(b.ammo[0]==1);
    campaign_release(&c);

    ActorDef alarm[2]={
        {.type=ACTOR_SKAARJ,.flags=2,.position={50,0,0},.radius=35,.height=46,.data={210,0,0,1000,17,440,8192}},
        {.type=ACTOR_ALARM,.flags=2,.tag=17,.position={200,0,0},.data={0,1}}
    };
    map.actors=alarm;map.actor_count=2;assert(campaign_init(&c,&map,0));p=(Player){.scale=65536,.health=100};combat_campaign_reset(&b);
    for(int tick=0;tick<60;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].used && c.states[0].position[0]>150);campaign_release(&c);
    ActorDef glass[2]={
        {.type=ACTOR_GLASS,.flags=2,.tag=31,.event=32,.data={[11]=42}},
        {.type=ACTOR_SPECIAL_EVENT,.flags=2,.tag=32,.data={0,0,3,43}}
    };
    map.actors=glass;map.actor_count=2;assert(campaign_init(&c,&map,0));
    p=(Player){.scale=65536,.health=100};campaign_event(&c,31,0);
    campaign_tick(&c,&p,&b,&camera);campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].used && p.health==100 && c.sound_count==2);
    assert(c.sounds[0].sample==43 && c.sounds[1].sample==42);
    for(int i=0;i<32;i++)assert(!c.effects[i].life);
    campaign_release(&c);
    ActorDef factory[2]={
        {.type=ACTOR_FACTORY,.flags=2,.tag=41,.data={1,1,1,60,0,1}},
        {.type=ACTOR_SPAWNPOINT,.flags=2,.tag=41,.position={0,100,100}}
    };
    map.actors=factory;map.actor_count=2;
    const ScenePlane floor={.normal={0,16384,0},.back=-1,.front=-1,.csg=1};
    map.scene=(Scene){.root_outside=1,.planes=&floor,.plane_count=1};
    assert(campaign_init(&c,&map,0));p=(Player){.scale=65536,.health=100};
    campaign_event(&c,41,0);
    for(int tick=0;tick<120;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.spawned_gibs==1 && c.debris[0].kind==1 && c.debris[0].position[1]<100*65536);
    assert(c.debris[0].bounces && !c.unhandled_events);
    campaign_release(&c);
    glass[0].data[5]=12;glass[0].data[6]=192;glass[0].data[7]=1;
    map.actors=glass;map.actor_count=2;assert(campaign_init(&c,&map,0));
    campaign_event(&c,31,0);campaign_tick(&c,&p,&b,&camera);campaign_tick(&c,&p,&b,&camera);
    assert(c.spawned_glass==12 && c.debris[0].mesh>=1 && c.debris[0].mesh<=11 && c.debris[0].texture==1);
    assert(p.health==100);campaign_release(&c);
    ActorDef powerup={.type=ACTOR_WEAPON_POWERUP,.flags=2,.radius=12,.height=20};
    map.actors=&powerup;map.actor_count=1;map.scene=(Scene){.root_outside=1};
    assert(campaign_init(&c,&map,0));p=(Player){.scale=65536,.health=100};combat_campaign_reset(&b);
    campaign_tick(&c,&p,&b,&camera);assert(!c.states[0].used && b.power_level==0);
    b.owned=1;b.ammo[0]=1;
    for(unsigned stage=1;stage<=4;stage++){
        c.states[0].used=0;campaign_tick(&c,&p,&b,&camera);
        assert(c.states[0].used && b.power_level==stage && b.ammo[0]==50+10*stage && b.disp_state==DISP_UPGRADE);
        unsigned ticks=b.anim_ticks;camera.paused=1;
        assert(!campaign_weapon_tick(&c,&b,&map.scene,&camera,1,1,0) && b.anim_ticks==ticks);camera.paused=0;
    }
    c.states[0].used=0;b.ammo[0]=1;campaign_tick(&c,&p,&b,&camera);assert(b.power_level==4 && b.ammo[0]==90);
    powerup.type=ACTOR_DISPERSION;powerup.data[0]=50;c.states[0].used=0;b.ammo[0]=80;
    campaign_tick(&c,&p,&b,&camera);assert(b.power_level==4 && b.ammo[0]==90 && c.states[0].used);
    campaign_release(&c);
    ActorDef chair={.type=ACTOR_CHAIR,.flags=2,.tag=99,.data={13},.position={130,0,0},.radius=22,.height=22};
    map.actors=&chair;map.actor_count=1;p=(Player){.scale=65536,.health=100};camera=(SceneCamera){.yaw=8192};
    assert(campaign_init(&c,&map,0));campaign_event(&c,99,1);campaign_tick(&c,&p,&b,&camera);assert(!c.states[0].phase);
    campaign_event(&c,99,0);campaign_tick(&c,&p,&b,&camera);assert(c.states[0].phase==1);unsigned started=c.states[0].timer;
    campaign_event(&c,99,0);campaign_tick(&c,&p,&b,&camera);assert(c.states[0].timer==started);campaign_release(&c);
    assert(campaign_init(&c,&map,0));p.position[0]=130*65536;campaign_tick(&c,&p,&b,&camera);assert(c.states[0].phase==1 && c.sound_count==1 && c.sounds[0].sample==13);campaign_release(&c);
    assert(campaign_init(&c,&map,0));p.position[0]=0;b=(Combat){.owned=1,.ammo={50,0}};
    assert(campaign_weapon_tick(&c,&b,&map.scene,&camera,1,0,0)==1);campaign_shot(&c,&b,15);
    for(int tick=0;tick<6;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].phase==1 && !c.states[0].used);campaign_release(&c);
    ActorDef blocked[3]={alarm[0],alarm[1],{.type=ACTOR_BLOCK_MONSTERS,.flags=2,.position={100,0,0},.radius=10,.height=100}};
    map.actors=blocked;map.actor_count=3;assert(campaign_init(&c,&map,0));p=(Player){.scale=65536,.health=100};
    for(int tick=0;tick<60;tick++)campaign_tick(&c,&p,&b,&camera);
    assert(c.states[0].position[0]==50 && !c.states[0].used);
    int32_t monster_wall[3]={100,0,0},small_extent[3]={1,1,1};assert(campaign_open(&c,monster_wall,small_extent));campaign_release(&c);
    puts("PASS: original event instigator, sounds, earthquakes/pause, blockers, armor, traveling bolts, charge/recharge, Skaarj alarm destruction");
}
