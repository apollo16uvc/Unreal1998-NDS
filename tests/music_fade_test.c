#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "music_fade.h"

static void check_duration(unsigned type, unsigned ticks) {
    MusicFade f;
    music_reset(&f, 0);
    assert(music_request(&f, MUSIC_SILENCE, type, 12)==MUSIC_WAIT);
    for(unsigned i=1;i<ticks;i++){
        assert(music_advance(&f, 12+i, 0)==MUSIC_WAIT);
        assert(f.level==MUSIC_FULL-i*(MUSIC_FULL/ticks));
    }
    assert(music_advance(&f, 12+ticks, 0)==MUSIC_SILENCE);
    assert(!f.level && !f.step);
    assert(music_advance(&f, 13+ticks, 0)==MUSIC_WAIT);
    assert(music_request(&f, 2, type, 20+ticks)==2 && f.level==MUSIC_FULL);
}

int main(void) {
    check_duration(MUSIC_FADE,60);
    check_duration(MUSIC_SLOW,300);
    check_duration(MUSIC_FAST,20);
    MusicFade f;
    music_reset(&f, 0);
    assert(music_request(&f, 1, MUSIC_NONE, 20)==MUSIC_WAIT && !f.step);
    assert(music_request(&f, 2, MUSIC_FADE, UINT_MAX-9)==MUSIC_WAIT);
    assert(music_advance(&f, 0, 0)==MUSIC_WAIT && f.level==250);
    assert(music_advance(&f, 200, 1)==MUSIC_WAIT && f.level==250);
    assert(music_advance(&f, 240, 0)==MUSIC_WAIT && f.level==50);
    assert(music_advance(&f, 252, 0)==2 && f.level==MUSIC_FULL);
    assert(music_request(&f, MUSIC_SILENCE, MUSIC_SLOW, 253)==MUSIC_WAIT);
    assert(music_advance(&f, 541, 0)==MUSIC_WAIT && f.level==12);
    assert(music_request(&f, 1, MUSIC_INSTANT, 542)==1 && f.level==MUSIC_FULL);
    assert(music_advance(&f, 580, 0)==MUSIC_WAIT && f.level==MUSIC_FULL);
    assert(music_request(&f, 0, MUSIC_FADE, 600)==MUSIC_WAIT);
    assert(music_advance(&f, 610, 0)==MUSIC_WAIT && f.level==250);
    assert(music_request(&f, MUSIC_SILENCE, MUSIC_FAST, 610)==MUSIC_WAIT && f.level==250);
    assert(music_advance(&f, 627, 0)==MUSIC_SILENCE);
    music_reset(&f, 628);
    assert(!f.step && !f.target && f.level==MUSIC_FULL);
    puts("Music fade timing and event changes passed");
}
