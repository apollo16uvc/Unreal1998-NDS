#include "horizon.h"
#include "atmosphere.h"
#include "menu_state.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void water_ramps(void){
    Atmosphere a={0};
    air_update(&a,100,1,0);
    unsigned daylight=a.rgb;
    air_update(&a,106,0,0);
    assert(a.day==12 && a.rgb!=daylight);
    air_update(&a,112,1,0);
    assert(a.rgb==daylight);
    air_update(&a,116,0,1);
    assert(a.wet==4 && a.day==AIR_TICKS);
    air_update(&a,118,1,0);
    assert(a.wet==2);
    air_update(&a,140,0,1);
    assert(a.wet==DIVE_TICKS);
    air_update(&a,152,1,0);
    assert(!a.wet && a.rgb==daylight);
    for(unsigned r=0;r<RANGE_COUNT;r++){
        unsigned far=campaign_range(27000,r),bias=4*(8192*3/(far-3));
        for(unsigned t=0;t<=DIVE_TICKS;t++){
            unsigned step=1024u>>valley_shift(t,r);
            unsigned last=0;
            for(unsigned i=0;i<32;i++){
                unsigned dry=range_density(r,3,r==RANGE_UNLIMITED?27000:far,bias,step,i);
                unsigned wet=water_density(3,bias,step,i);
                unsigned d=air_mix(dry,wet,t,DIVE_TICKS);
                assert(d>=last && d<=127 && (i || !d));
                last=d;
            }
            if(t==DIVE_TICKS)assert(last==126);
        }
    }
    puts("PASS cave transition, dive reversal and all water ramps");
}

int main(void){
    water_ramps();
    assert(getenv("UDS_TEST_DIR"));
    MenuState menu;
    MenuSettings v=MENU_DEFAULTS;
    assert(storage_init(&v));
    assert(v.distance==RANGE_FAR);
    menu_open(&menu,0);
    menu.page=VIDEO;
    menu.selected[VIDEO]=2;
    assert(menu_row(&menu)->action==DISTANCE);
    menu_act(&menu,&v,1);
    assert(v.distance==RANGE_UNLIMITED);
    menu_touch(&menu,&v,150,menu_touch_y(&menu)+2*menu_pitch(&menu)+8);
    assert(v.distance==RANGE_SHORT);
    menu_act(&menu,&v,-1);
    assert(v.distance==RANGE_UNLIMITED);
    unsigned char strip[HORIZON_BYTES];
    horizon_pixels(strip);
    assert(strip[0]==7 && strip[HORIZON_BYTES-1]==255);
    for(unsigned i=1;i<HORIZON_BYTES;i++){
        assert(strip[i]>=strip[i-1] && (strip[i]&7)==7);
        if(i%8)assert(strip[i]==strip[i-1]);
    }
    unsigned previous_mid=128;
    for(int r=0;r<RANGE_COUNT;r++){
        // Synthetic projection with exact 1/4 and 1/2 distances.
        unsigned quarter=range_density(r,16,8192,0,64,27);
        unsigned mid=range_density(r,16,8192,0,64,29);
        assert(range_density(r,16,8192,0,64,15)==0);
        assert(quarter>0 && mid>quarter && mid>30 && mid<previous_mid);
        previous_mid=mid;
        menu_act(&menu,&v,1);
        assert(v.distance==r && settings_write(&v));
        MenuSettings loaded=MENU_DEFAULTS;
        assert(storage_init(&loaded) && loaded.distance==r);
        for(int scene=0;scene<3;scene++){
            unsigned base=scene==0?9600:27000;
            unsigned n=scene==0?15:scene==1?3:64;
            unsigned step=1024u>>(scene==1?valley_shift(0,r):range_shift(r));
            unsigned far=campaign_range(base,r);
            unsigned bias=4*(8192*n/(far-n));
            unsigned horizon=r==RANGE_UNLIMITED?base:far;
            if(scene==2){
                int k=castle_step(r);
                horizon=k?128*4096/k:46000;
                bias=k*4;
            }
            unsigned prev=0;
            for(unsigned i=0;i<32;i++){
                unsigned d=range_density(r,n,horizon,bias,step,i);
                assert(d>=prev && d<=127);
                if(!i)assert(d==0);
                prev=d;
            }
            assert(prev>0);
        }
    }
    assert(campaign_range(27000,RANGE_UNLIMITED)>113512);
    assert(castle_step(RANGE_UNLIMITED)==0);
    puts("PASS draw distance menu, storage, fog ramps and horizon opacity");
}
