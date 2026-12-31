#ifndef POSE_TRANSITION_H
#define POSE_TRANSITION_H
/* Keep a small number of last displayed local-space poses. A transition
 * never needs a second cartridge frame or changes gameplay time. */
enum { POSE_SLOTS=4, POSE_TWEEN=6 };
typedef struct {
    unsigned generation,actor,count,clip,stamp,tick,remaining;
    int16_t points[PROP_CLIP_VERTICES][3];
} PoseHistory;
static const int16_t (*pose_transition(unsigned generation,unsigned actor,unsigned tick,
        unsigned clip,unsigned stamp,const int16_t (*points)[3],unsigned count))[3]{
    static PoseHistory recent[POSE_SLOTS];
    if(!points || !count || count>PROP_CLIP_VERTICES)return points;
    PoseHistory *h=NULL,*oldest=NULL;
    for(unsigned i=0;i<POSE_SLOTS;i++){
        PoseHistory *p=recent+i;
        if(p->count==count && p->actor==actor && p->generation==generation && tick-p->tick<=12){
            h=p;break;
        }
        if(!oldest || !p->count || p->generation!=generation || tick-p->tick>tick-oldest->tick)
            oldest=p;
    }
    if(!h){
        if(oldest->count && oldest->generation==generation && oldest->tick==tick)return points;
        h=oldest;h->generation=generation;h->actor=actor;h->count=count;
        h->remaining=0;h->tick=tick;
    }else if(h->clip!=clip || h->stamp!=stamp)h->remaining=POSE_TWEEN;
    unsigned dt=tick-h->tick;
    h->tick=tick;h->clip=clip;h->stamp=stamp;
    if(dt>=h->remaining){
        h->remaining=0;
        memcpy(h->points,points,count*sizeof(*points));
        return points;
    }
    unsigned weight=dt*256/h->remaining;
    h->remaining-=dt;
    for(unsigned v=0;v<count;v++)for(int k=0;k<3;k++){
        int old=h->points[v][k];
        h->points[v][k]=old+((points[v][k]-old)*(int)weight>>8);
    }
    return h->points;
}
#endif
