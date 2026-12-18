#include "ambient.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    AmbientLayer layers[AMBIENT_LIMIT];
    unsigned n=0;
    for(unsigned i=1;i<=8;i++)
        ambient_insert(layers,&n,(AmbientLayer){i,i,64,i*10});
    assert(n==8 && layers[0].actor==8 && layers[7].actor==1);
    ambient_insert(layers,&n,(AmbientLayer){9,1,64,76});
    assert(n==8 && layers[1].actor==9 && layers[2].actor==7);
    ambient_insert(layers,&n,(AmbientLayer){10,1,64,3});
    assert(n==8 && layers[1].actor==9);
    ambient_insert(layers,&n,(AmbientLayer){11,1,80,74});
    assert(n==8 && layers[2].actor==11 && layers[7].actor==3);
    ambient_insert(layers,&n,(AmbientLayer){12,11,64,30});
    assert(n==8 && layers[7].actor==3);
    for(unsigned i=1;i<n;i++)assert(layers[i].score<=layers[i-1].score);
    puts("PASS: eight ambient layers, shared voices, different pitches, stable ties and replacement");
}
