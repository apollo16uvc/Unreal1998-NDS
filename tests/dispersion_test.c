#include "dispersion.h"
#include <assert.h>
#include <stdio.h>
static void finish(Combat *b){for(unsigned n=0;b->disp_state!=DISP_IDLE;n++){assert(n<300);dispersion_tick(b,0,0,0);}}
int main(void){
    Combat b={.owned=3,.ammo={50,200}};unsigned a,c,m;
    dispersion_select(&b);dispersion_pose(&b,&a,&c,&m);assert(a==0 && !m);
    for(int t=0;t<39;t++)assert(!dispersion_tick(&b,1,0,0));
    assert(dispersion_tick(&b,0,0,0)==0 && b.disp_state==DISP_IDLE);
    dispersion_pose(&b,&a,&c,&m);assert(a==14 && c==15);
    for(int t=0;t<37;t++)dispersion_tick(&b,0,0,0);
    dispersion_pose(&b,&a,&c,&m);assert(a==14 && m>1900 && m<2200);
    const unsigned damages[]={15,25,40,55,75},costs[]={1,3,5,6,7};
    for(unsigned stage=0;stage<5;stage++){
        assert(b.power_level==stage && dispersion_max_ammo(&b)==50+10*stage);
        b.ammo[0]=dispersion_max_ammo(&b);unsigned initial=b.ammo[0];
        assert(dispersion_tick(&b,1,0,0)==1);
        assert(b.shot_damage==damages[stage] && b.shot_tier==stage && !b.shot_alt && b.ammo[0]==initial-costs[stage]);
        finish(&b);b.ammo[0]=10;assert(dispersion_tick(&b,1,0,0)==1 && b.shot_damage==15 && b.ammo[0]==9);finish(&b);
        b.ammo[0]=dispersion_max_ammo(&b);
        assert(dispersion_tick(&b,0,1,0)==3);
        unsigned cap=120+36*stage;int event=0;
        for(unsigned tick=1;tick<cap;tick++)event=dispersion_tick(&b,0,1,0);
        assert(event==1 && b.shot_alt && !b.shot_tier);
        assert(b.shot_damage==(unsigned)(15*(.5+cap*.01)*1.1));
        assert(b.ammo[0]==50+10*stage-1-(cap-1)/19);
        /* Holding secondary may begin the next charge after the firing animation. */
        for(unsigned n=0;n<40 && b.disp_state!=DISP_CHARGE;n++)dispersion_tick(&b,0,1,0);
        assert(b.disp_state==DISP_CHARGE);assert(dispersion_tick(&b,0,0,0)==1 && b.shot_damage<15);finish(&b);
        if(stage<4){dispersion_upgrade(&b);assert(b.disp_state==DISP_UPGRADE && b.ammo[0]==60+10*stage);finish(&b);dispersion_pose(&b,&a,&c,&m);assert(a==44+stage*30);}
    }
    unsigned serial=b.pose_serial;dispersion_upgrade(&b);assert(b.power_level==4 && b.ammo[0]==90 && b.pose_serial==serial);
    assert(dispersion_tick(&b,0,1,0)==3);assert(!dispersion_tick(&b,0,1,1) && b.disp_state==DISP_LOWER && !b.charge_ticks);
    for(unsigned n=0;n<20 && !b.weapon;n++)dispersion_tick(&b,0,0,0);
    assert(b.weapon==1 && b.power_level==4);
    b=(Combat){.owned=1,.ammo={1,0},.anim_count=2,.anim_rate=120};
    assert(dispersion_tick(&b,0,1,0)==3 && !b.ammo[0]);
    for(unsigned n=0;n<18;n++)assert(!dispersion_tick(&b,0,1,0));
    assert(dispersion_tick(&b,0,1,0)==1 && b.shot_alt); /* Failed 0.3-second drain, not premature discharge. */
    b=(Combat){.owned=3,.weapon=1,.ammo={50,200}};
    automag_select(&b);
    assert(b.anim_start==105 && b.anim_count==30);
    while(b.mag_state==MAG_SELECT)assert(!automag_tick(&b,0,0,0));
    assert(b.mag_state==MAG_SWAY && b.anim_start==50);
    unsigned seen=0;
    for(int t=0;t<3600;t++){
        automag_tick(&b,0,0,0);
        if(b.mag_state==MAG_TWIDDLE){assert(b.anim_count==25);seen++;break;}
    }
    assert(seen && automag_tick(&b,1,0,0)==1 && b.mag_state==MAG_SHOOT);
    for(int t=0;t<1800 && b.mag_state!=MAG_EJECT;t++)automag_tick(&b,1,0,0);
    assert(b.mag_state==MAG_EJECT && b.shots==20 && b.ammo[1]==180);
    while(b.mag_state!=MAG_SWAY)automag_tick(&b,0,0,0);
    assert(b.mag_clip==0);
    automag_tick(&b,0,1,0);assert(b.mag_state==MAG_ALT_TURN);
    while(b.mag_state!=MAG_ALT_SHOT)automag_tick(&b,0,1,0);
    assert(b.shots==21 && b.ammo[1]==179);
    automag_tick(&b,0,0,1);assert(b.mag_state==MAG_DOWN);
    while(b.weapon)automag_tick(&b,0,0,0);
    assert(b.disp_state==DISP_SELECT);
    puts("PASS AutoMag: select, random twiddle, interrupt, recoil, reload, alternate stance and holster");
    puts("PASS Dispersion: retail select/idle timing, five upgrade forms, ammo costs, low-ammo fallback, held/released secondary, automatic discharge and lowering");
}
