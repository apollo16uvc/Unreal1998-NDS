#ifndef ATTACK_TIMING_H
#define ATTACK_TIMING_H
/* Unreal non-looping PlayAnim ends at AnimLast = 1 - 1/N. Notifications
 * use fractions of the full N frames. Round up to the next 60 Hz tick.
 * Skaarj Firing is played at 1.5 times its authored rate. */
typedef struct { unsigned char frames,twice_fps,first,second; } AttackClip;
enum { ALARM_TWEEN=9 }; /* TweenToFighter(0.15) at 60 Hz. */
static inline unsigned attack_end(AttackClip clip){
    return clip.frames?((clip.frames-1)*120u+clip.twice_fps-1)/clip.twice_fps:0;
}
static inline unsigned attack_notify(AttackClip clip,unsigned percent){
    unsigned rate=clip.twice_fps*100;
    return (clip.frames*120*percent+rate-1)/rate;
}
static inline unsigned attack_sample(AttackClip clip,unsigned age,unsigned samples){
    if(age>=attack_end(clip))return samples-1;
    return age*clip.twice_fps*samples/(120*clip.frames);
}
static inline AttackClip sk_attack(int phase){
    switch(phase){
    case SK_CLAW:return (AttackClip){11,30,24,76};
    case SK_SPIN:return (AttackClip){20,60,48,67};
    case SK_FIRE:return (AttackClip){11,45,25,0};
    case SK_STRAFE_L:case SK_STRAFE_R:return (AttackClip){14,30,50,0};
    case SK_LUNGE:case SK_DODGE_L:case SK_DODGE_R:return (AttackClip){13,30,0,0};
    default:return (AttackClip){0};
    }
}
static inline AttackClip ny_attack(int type,int phase){
    if(type==ACTOR_BRUTE){
        switch(phase){
        case NY_WINDUP:return (AttackClip){12,30,0,0}; /* T8 */
        case NY_WALK_FIRE:case NY_WALK_LEFT:case NY_WALK_END:return (AttackClip){44,78,18,68};
        case NY_MELEE:case NY_RECOVER:return (AttackClip){10,30,50,0}; /* PistolWhip */
        case NY_PUNCH:case NY_PUNCH_END:return (AttackClip){13,30,55,0};
        case NY_LEFT:case NY_ATTACK:return (AttackClip){20,60,50,0};
        case NY_GUT:case NY_GUT_SECOND:case NY_GUT_END:return (AttackClip){34,60,30,60};
        }
    }else if(type==ACTOR_TENTACLE){
        if(phase==NY_UNCURL || phase==NY_CURL)return (AttackClip){18,18,0,0};
        if(phase==NY_DEAD)return (AttackClip){25,21,96,0};
        if(phase==NY_DROP)return (AttackClip){3,45,0,0};
        if(phase==NY_ATTACK)return (AttackClip){15,30,0,0};
        if(phase==NY_MELEE || phase==NY_RECOVER)return (AttackClip){30,60,60,0};
    }else if(type==ACTOR_MANTA && (phase==NY_STING_RUN || phase==NY_WHIP_RUN ||
                                    phase==NY_REBOUND || phase==NY_WHIP_REBOUND))
        return (AttackClip){30,60,0,0};
    return (AttackClip){0};
}
static inline int ny_melee_clip(int phase){
    return phase==NY_MELEE || phase==NY_RECOVER || phase==NY_PUNCH || phase==NY_PUNCH_END;
}
/* Walk is 23 frames at 15 fps scaled by 1.3, patrol uses 60% speed.
 * Charge is 10 frames at 15 fps scaled by 1.1. Offset individual walkers. */
static inline unsigned brute_cycle(unsigned ticks,unsigned slot,int phase){
    unsigned period=phase==NY_RUSH?36:phase==NY_PATROL?118:71;
    return ((ticks+slot*13)%period)*100/period;
}
/* combat127.bin followed by the two eight-pose strips and stance from brute133.py. */
enum { BRUTE_STRIDE=233, MANTA_STRIDE=135, BRUTE_T8=(3*BRUTE_STRIDE+MANTA_STRIDE)*8,
       BRUTE_CHARGE=BRUTE_T8+8*BRUTE_STRIDE, BRUTE_FIGHTER=BRUTE_CHARGE+8*BRUTE_STRIDE,
       RABBIT_BASE=BRUTE_FIGHTER+BRUTE_STRIDE, RABBIT_STRIDE=35,
       EXTRA_POINTS=RABBIT_BASE+98*RABBIT_STRIDE, TENT_STRIDE=100, TENT_FRAMES=156 };

/* Tentacle.uc sequence offsets. Keep animation and combat on the same
 * clock, interpolating adjacent PC frames at each rendered tick. */
typedef struct { unsigned first, next, fraction, clip; } TentPose;
static inline TentPose tent_pose(int phase,unsigned age,unsigned tick){
    AttackClip clip=ny_attack(ACTOR_TENTACLE,phase);
    unsigned base,loop=0;
    switch(phase){
    case NY_IDLE:case NY_DORMANT:return (TentPose){57,57,0,57};
    case NY_TENT_HIT:return (TentPose){132,132,0,132};
    case NY_CURL:base=0;break;
    case NY_DEAD:base=18;break;
    case NY_DROP:base=43;break;
    case NY_SWIM:base=68;loop=1;clip=(AttackClip){10,60,0,0};break;
    case NY_ATTACK:base=78;break;
    case NY_MELEE:case NY_RECOVER:base=93;break;
    case NY_UNCURL:base=123;break;
    default:base=141;loop=1;age=tick;clip=(AttackClip){15,30,0,0};break;
    }
    if(!loop && age>=attack_end(clip)){
        unsigned last=base+clip.frames-1;
        return (TentPose){last,last,0,base};
    }
    unsigned time=(age%(120u*clip.frames))*clip.twice_fps;
    unsigned frame=time/120%clip.frames;
    return (TentPose){base+frame,base+(frame+1)%clip.frames,time%120*256/120,base};
}
static inline void tent_unpack(int16_t out[][3],const uint8_t frames[][TENT_STRIDE][3],TentPose p){
    static const int bias[3]={125,122,64};
    for(unsigned i=0;i<TENT_STRIDE;i++)for(unsigned k=0;k<3;k++){
        int a=frames[p.first][i][k],b=frames[p.next][i][k];
        out[i][k]=a-bias[k]+(((b-a)*(int)p.fraction+128)>>8);
    }
}
/* NaliRabbit.uc uses the default FMeshAnimSeq rate of 30 fps. */
static inline unsigned rabbit_frame(const ActorState *s,unsigned tick){
    unsigned age=tick-s->timer;
    unsigned first=16,frames=40;
    switch(s->phase){
    case NY_MOVE:return 56+(age/2)%14;
    case NY_FLEE:return 56+(age>=16?8:age/2);
    case RB_LAND:return 65+(age>=8?4:age/2);
    case RB_RUN:return 56+(age*3/4)%14;
    case RB_CALL:case RB_ALERT_CALL:first=0;frames=16;break;
    case RB_LOOK:case RB_ALERT_LOOK:first=70;frames=28;break;
    case RB_EAT:break;
    default:return 16;
    }
    unsigned duration=s->last_sound>0?(unsigned)s->last_sound:1;
    return first+(age>=duration?frames-1:age*(frames-1)/duration);
}
static inline int ny_extra_pose(int type,int phase,unsigned stride){
    if(type==ACTOR_BRUTE && stride==BRUTE_STRIDE){
        if(phase==NY_READY)return BRUTE_FIGHTER;
        if(phase==NY_WINDUP)return BRUTE_T8;
        if(phase==NY_RUSH)return BRUTE_CHARGE;
        if(phase==NY_GUT || phase==NY_GUT_SECOND || phase==NY_GUT_END)return 0;
        if(phase==NY_PUNCH || phase==NY_PUNCH_END)return 8*BRUTE_STRIDE;
        if(phase>=NY_WALK_FIRE && phase<=NY_WALK_END)return 16*BRUTE_STRIDE;
    }
    if(type==ACTOR_MANTA && stride==MANTA_STRIDE && (phase==NY_WHIP_RUN || phase==NY_WHIP_REBOUND))
        return 24*BRUTE_STRIDE;
    return -1;
}
#endif
