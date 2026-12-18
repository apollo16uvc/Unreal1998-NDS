#ifndef MUSIC_FADE_H
#define MUSIC_FADE_H

/* Unreal's EMusicTransition values and section sentinel. */
enum { MUSIC_NONE, MUSIC_INSTANT, MUSIC_SEGUE, MUSIC_FADE, MUSIC_FAST, MUSIC_SLOW };
enum { MUSIC_SILENCE=255, MUSIC_FULL=300, MUSIC_WAIT=-1 };

typedef struct {
    unsigned level, step, target, last_vblank;
} MusicFade;

static inline void music_reset(MusicFade *fade, unsigned now) {
    *fade=(MusicFade){MUSIC_FULL,0,0,now};
}

static inline int music_finish(MusicFade *fade) {
    fade->step=0;
    fade->level=fade->target==MUSIC_SILENCE ? 0 : MUSIC_FULL;
    return (int)fade->target;
}

/* Galaxy fades the outgoing music by 1, 3 or 0.2 full scales per second.
 * With 300 volume units at ~60 Hz these are exact integer increments.
 * A new event replaces the destination without restoring the old volume. */
static inline int music_request(MusicFade *fade, unsigned section, unsigned transition, unsigned now) {
    if(transition==MUSIC_NONE)return MUSIC_WAIT;
    fade->target=section;
    fade->last_vblank=now;
    fade->step=transition==MUSIC_FADE ? 5 : transition==MUSIC_FAST ? 15 :
               transition==MUSIC_SLOW ? 1 : 0;
    return fade->step && fade->level ? MUSIC_WAIT : music_finish(fade);
}

static inline int music_advance(MusicFade *fade, unsigned now, int paused) {
    unsigned elapsed=now-fade->last_vblank;
    fade->last_vblank=now;
    if(paused || !fade->step || !elapsed)return MUSIC_WAIT;
    if(elapsed>=MUSIC_FULL || elapsed*fade->step>=fade->level)return music_finish(fade);
    fade->level-=elapsed*fade->step;
    return MUSIC_WAIT;
}
#endif
