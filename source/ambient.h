#ifndef AMBIENT_H
#define AMBIENT_H
/* One voice per sample and pitch. Keep the loudest emitter for that voice. */
enum { AMBIENT_LIMIT=8, AMBIENT_HOLD_TICKS=36 };
typedef struct {
    unsigned actor,sample,pitch,score;
} AmbientLayer;

static inline void ambient_insert(AmbientLayer layers[AMBIENT_LIMIT],unsigned *count,
                                  AmbientLayer layer) {
    unsigned at=0;
    while(at<*count && (layers[at].sample!=layer.sample || layers[at].pitch!=layer.pitch))at++;
    if(at==*count) {
        if(*count<AMBIENT_LIMIT)(*count)++;
        else if(layer.score<=layers[--at].score)return;
    } else if(layer.score<=layers[at].score)return;
    while(at && layer.score>layers[at-1].score) {
        layers[at]=layers[at-1];
        at--;
    }
    layers[at]=layer;
}
#endif
