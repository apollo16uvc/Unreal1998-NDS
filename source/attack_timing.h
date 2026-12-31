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
        case NY_WALK_FIRE:case NY_WALK_LEFT:case NY_WALK_END:return (AttackClip){44,78,18,68};
        case NY_MELEE:case NY_RECOVER:return (AttackClip){10,30,50,0}; /* PistolWhip */
        case NY_PUNCH:case NY_PUNCH_END:return (AttackClip){13,30,55,0};
        case NY_LEFT:case NY_ATTACK:return (AttackClip){20,60,50,0};
        case NY_GUT:case NY_GUT_SECOND:case NY_GUT_END:return (AttackClip){34,60,30,60};
        }
    }else if(type==ACTOR_TENTACLE){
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
/* Auxiliary eight-pose strips, in tools/combat127.py order. */
enum { BRUTE_STRIDE=233, MANTA_STRIDE=135, EXTRA_POINTS=(3*BRUTE_STRIDE+MANTA_STRIDE)*8 };
static inline int ny_extra_pose(int type,int phase,unsigned stride){
    if(type==ACTOR_BRUTE && stride==BRUTE_STRIDE){
        if(phase==NY_GUT || phase==NY_GUT_SECOND || phase==NY_GUT_END)return 0;
        if(phase==NY_PUNCH || phase==NY_PUNCH_END)return 8*BRUTE_STRIDE;
        if(phase>=NY_WALK_FIRE && phase<=NY_WALK_END)return 16*BRUTE_STRIDE;
    }
    if(type==ACTOR_MANTA && stride==MANTA_STRIDE && (phase==NY_WHIP_RUN || phase==NY_WHIP_REBOUND))
        return 24*BRUTE_STRIDE;
    return -1;
}
#endif
