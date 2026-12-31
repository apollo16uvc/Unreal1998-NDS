#include "campaign.h"
#include "dispersion.h"
#include "menu_state.h"
#include "flash_lighting.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Campaign c;
static MapFile m;
static Player p;
static Combat b;
static SceneCamera view;

static void start(unsigned slot){
    if(c.map)campaign_release(&c);
    assert(campaign_init(&c,&m,0));
    campaign_start_skill(&c,1,7);
    for(unsigned i=0;i<m.actor_count;i++)c.states[i].enabled=(i==slot);
    p=(Player){.scale=m.unit_scale_q16,.health=100,.eye=23*m.unit_scale_q16};
    b=(Combat){.owned=3,.weapon=1,.ammo={50,20}};
    view=(SceneCamera){0};
    for(int j=0;j<3;j++)p.position[j]=m.actors[slot].position[j]*65536;
    player_camera(&p,&view);
}
static void advance(int count){
    while(count--)campaign_tick(&c,&p,&b,&view);
}
static void reload(void){
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *s=save_read(0);assert(s);
    c.survival=(Survival){0};b=(Combat){0};
    assert(save_restore(s,&c,&p,&b,&view));free(s);
}
static void weapons(void){
    start(777);advance(1);assert(c.states[777].used && b.ammo[1]==70);
    reload();assert(b.ammo[1]==70);
    start(777);b.ammo[1]=180;advance(1);assert(c.states[777].used && b.ammo[1]==200);
    start(777);b.ammo[1]=200;advance(1);assert(!c.states[777].used);
    start(515);b.ammo[1]=192;advance(1);assert(b.ammo[1]==200);
    start(511);b.owned=1;b.weapon=0;advance(1);assert(b.ammo[1]==40 && b.weapon==1);
    b.legacy_shells=50;reload();assert(b.ammo[1]==90 && !b.legacy_shells);
    reload();assert(b.ammo[1]==90);
    int end[3]={0},shots=0;
    for(int t=0;t<400 && shots<20;t++){
        if(campaign_weapon_tick(&c,&b,&m.scene,&view,0,1,0)!=1)continue;
        assert(memcmp(end,b.end,sizeof(end)));
        memcpy(end,b.end,sizeof(end));
        shots++;assert(b.shot_alt==(unsigned)(shots<6?4+5*shots:34));
    }
    assert(shots==20 && b.ammo[1]==70);
    for(int t=0;t<240 && b.mag_state!=MAG_SWAY;t++)automag_tick(&b,0,0,0);
    assert(!b.mag_clip);
    assert(campaign_weapon_tick(&c,&b,&m.scene,&view,1,0,0)==1 && !b.shot_alt);
    assert(b.end[0]==b.origin[0] && b.end[1]==b.origin[1]);
    puts("PASS ShellBox0, Clip, AutoMag, 200 cap, old ammo migration, 20 alternate rays and primary reset");
}
static void armor(void){
    start(547);c.armor_absorption=80;p.armor=100;advance(1);
    assert(p.armor==200 && c.states[547].used);
    campaign_damage(&c,&p,50);
    assert(p.health==99 && p.armor==151 && c.survival.vest==55 && c.survival.kevlar==96);
    reload();campaign_damage(&c,&p,100);
    assert(p.health==90 && p.armor==60 && !c.survival.vest && c.armor_absorption==80);
    start(547);advance(1);assert(p.armor==100);
    ((ActorDef *)m.actors)[547].type=ACTOR_KEVLAR;c.states[547].used=0;advance(1);
    assert(p.armor==200 && c.armor_absorption==90);
    c.states[547].used=0;advance(1);assert(!c.states[547].used);
    campaign_damage(&c,&p,50);advance(1);assert(p.armor==155);
    ((ActorDef *)m.actors)[547].type=ACTOR_ARMOR;
    puts("PASS armour in both orders, priority, refill, spillover and saved charges");
}
static void lamp(void){
    start(661);c.items.amount[ITEM_FLASHLIGHT]=800;
    campaign_toggle_item(&c,ITEM_FLASHLIGHT);
    advance(60);assert(c.items.amount[ITEM_FLASHLIGHT]==790);
    view.paused=1;advance(60);assert(c.items.amount[ITEM_FLASHLIGHT]==790);view.paused=0;
    int32_t at[3];view.pitch=-5000;
    assert(campaign_beam(&c,&view,at)==250);
    FlashLighting l={0};flash_reset(&l,&m);
    flash_tick(&l,&c,UINT64_MAX,&b,&view);assert(l.count && l.lights[0].moving==2);
    unsigned bright=flash_model(&l,&m.scene,at,0);assert(bright);
    c.items.amount[ITEM_FLASHLIGHT]=100;
    assert(campaign_beam(&c,&view,at)==70);
    flash_tick(&l,&c,UINT64_MAX,&b,&view);assert(flash_model(&l,&m.scene,at,0)<bright);
    flash_reset(&l,NULL);
    advance(600);assert(!c.items.amount[ITEM_FLASHLIGHT] && !c.items.active && !campaign_beam(&c,&view,at));
    puts("PASS surface lighting, brightness, charge, pause and battery exhaustion");
}
static void pool(void){
    start(459);assert(c.emitter==834);
    c.states[c.emitter-1].enabled=1;
    advance(1);assert(c.in_water && c.survival.submerged);
    advance(18);int bubbles=0;
    for(int j=0;j<32;j++)bubbles+=c.effects[j].kind==FX_BUBBLE && c.effects[j].life;
    printf("Emitter %u, bubbles %d\n",c.emitter-1,bubbles);assert(bubbles);
    int old=p.position[1];view.pitch=-4096;
    for(int j=0;j<8;j++)player_tick(&p,&m.scene,&view,1,0,0,0,0);
    assert(p.position[1]<old);
    old=p.position[1];for(int j=0;j<24;j++)player_tick(&p,&m.scene,&view,0,0,1,0,0);
    assert(p.position[1]>old);
    start(459);p.armor=100;c.armor_absorption=90;
    advance(1199);assert(p.health==100 && c.survival.air_ticks==1);
    reload();advance(1);assert(p.health==95 && p.armor==100);
    advance(120);assert(p.health==90);
    p.position[1]+=500*65536;advance(1);assert(!c.survival.submerged);
    start(459);c.items.amount[ITEM_SCUBA]=1200;
    advance(1200);assert(c.items.amount[ITEM_SCUBA]==1000 && p.health==100);
    c.items.amount[ITEM_SCUBA]=1;
    advance(6);assert(!c.items.active && c.survival.air_ticks==900);
    advance(900);assert(p.health==95);
    start(459);advance(60);
    player_tick(&p,&m.scene,&view,0,0,0,0,0);
    assert(p.velocity[1]<0 && p.velocity[1]>-p.scale/60);
    puts("PASS swim, rise, buoyancy, drowning, breathing, SCUBA, bubbles and underwater restore");
}
static void falls(void){
    start(547);
    campaign_landing(&c,&p,1099);assert(p.health==100);
    campaign_landing(&c,&p,1100);assert(p.health==93);
    p.health=100;campaign_landing(&c,&p,1200);assert(p.health==78);
    p.health=100;p.armor=100;c.armor_absorption=90;campaign_landing(&c,&p,1200);
    assert(p.health==97 && p.armor==81);
    campaign_landing(&c,&p,2001);assert(!p.health);
    advance(1);assert(c.dead);campaign_death_view(&c,&p,&view,0,0);
    assert(view.pitch==-4768);
    int yaw=view.yaw;
    for(int i=1;i<60;i++)campaign_death_view(&c,&p,&view,400,0);
    assert(view.yaw==yaw);
    campaign_death_view(&c,&p,&view,400,0);assert(view.yaw!=yaw);
    assert(!save_game(0,1,&c,&p,&b,&view));
    MenuSettings settings=MENU_DEFAULTS;
    MenuState menu={.page=RECOVERY,.playing=2};
    refresh_slots(&menu);
    assert(menu_act(&menu,&settings,0)==MENU_RETRY);
    menu_move(&menu,1);assert(menu_act(&menu,&settings,0)==MENU_LOAD);
    assert(menu_back(&menu)==MENU_RESUME);
    campaign_release(&c);map_file_unload(&m);
    ScenePlane plane={.normal={0,16384,0},.back=-1,.front=-1,.csg=1};
    m=(MapFile){.unit_scale_q16=65536,.scene={.planes=&plane,.plane_count=1,.spawn={0,3100,0}}};
    assert(player_reset(&p,&m.scene,65536) && campaign_init(&c,&m,0));
    for(int i=0;i<200 && !p.grounded;i++){
        player_tick(&p,&m.scene,&view,0,0,0,0,0);
        advance(1);
    }
    assert(p.grounded && c.dead && !p.health);
    puts("PASS fall thresholds, 1200 impact, armour, lethal physical fall, death camera and recovery menu");
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));nyleve_prepare(&m);
    weapons();armor();lamp();pool();falls();
}
