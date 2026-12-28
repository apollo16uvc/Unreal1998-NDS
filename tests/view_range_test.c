#include "menu_state.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void){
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
    for(int r=0;r<RANGE_COUNT;r++){
        menu_act(&menu,&v,1);
        assert(v.distance==r && settings_write(&v));
        MenuSettings loaded=MENU_DEFAULTS;
        assert(storage_init(&loaded) && loaded.distance==r);
        for(int scene=0;scene<3;scene++){
            unsigned base=scene==0?9600:27000;
            unsigned n=scene==0?15:scene==1?3:64;
            unsigned step=scene==1?1:1024u>>range_shift(r);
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
    puts("PASS draw distance menu, storage and fog ramps");
}
