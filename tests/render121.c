#include "render_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    BlendEntry q[BLEND_CAP];
    for(unsigned i=0;i<BLEND_CAP;i++)
        blend_insert(q,i,(BlendEntry){(int)(i%11)-3,i,i%2?UINT16_MAX:4});
    for(unsigned i=1;i<BLEND_CAP;i++){
        assert(q[i-1].depth>=q[i].depth);
        if(q[i-1].depth==q[i].depth)assert(q[i-1].index<q[i].index);
    }
    assert(ny_cutout(16<<4) && ny_cutout(26<<4) && ny_cutout(13<<4));
    assert(ny_cutout((30<<4)|4) && !ny_cutout(30<<4));
    unsigned fade=0;
    for(unsigned i=0;i<20;i++)fade=lens_step(fade,1,1,20);
    assert(fade==20 && lens_gain(fade,20)==256);
    assert(lens_step(fade,0,100,20)==15);
    assert(lens_step(fade,0,0,20)==fade);
    for(unsigned i=0;i<20;i++){
        unsigned next=lens_step(fade,0,1,20);
        assert(lens_gain(next,20)<lens_gain(fade,20));
        fade=next;
    }
    assert(fade==0 && lens_gain(fade,20)==0);
    puts("PASS stable transparency order, cutout skins and lens fade");
}
