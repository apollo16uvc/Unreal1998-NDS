/* Native port of DispersionPistol.uc's five forms and authored sequence rates.
 * Simulation is 60 Hz. Mesh sequences are 30 FPS before PlayAnim's multiplier. */
#include "dispersion.h"
static const unsigned select_start[]={0,30,60,90,120},shoot_start[]={11,41,71,101,131},idle_start[]={14,44,74,104,134},down_start[]={16,46,76,106,136};
static void anim(Combat *b,unsigned state,unsigned start,unsigned count,unsigned fps100,unsigned tween) {
 b->disp_state=state;b->anim_start=start;b->anim_count=count;b->anim_rate=fps100;b->anim_ticks=0;b->tween_ticks=tween;b->pose_serial++;
}
static void idle(Combat *b){anim(b,DISP_IDLE,idle_start[b->power_level],2,120,12);b->cooldown=0;}
unsigned dispersion_max_ammo(const Combat *b){return 50+10*b->power_level;}
void dispersion_select(Combat *b){anim(b,DISP_SELECT,select_start[b->power_level],11,1500,0);b->sound_flags|=DISP_SOUND_SELECT;b->charge_ticks=0;b->alt_latched=0;}
void dispersion_upgrade(Combat *b){
 if(!(b->owned&1))return;
 if(b->power_level<4){unsigned old=b->power_level++;b->weapon=0;b->sound_flags|=DISP_SOUND_POWER1<<old;anim(b,DISP_UPGRADE,old==0?21:21+30*old,old==0?4:9,300,3);b->charge_ticks=0;}
 b->ammo[0]=dispersion_max_ammo(b);
}
static unsigned duration(const Combat *b){return b->tween_ticks+((b->anim_count-1)*6000+b->anim_rate-1)/b->anim_rate;}
void dispersion_pose(const Combat *b,unsigned *first,unsigned *second,unsigned *blend){
 unsigned ticks=b->anim_ticks>b->tween_ticks ? b->anim_ticks-b->tween_ticks : 0;
 unsigned phase=(unsigned)((unsigned long long)ticks*b->anim_rate*65536/6000);
 int loop=b->weapon==1 ? b->mag_state==MAG_SWAY : (b->disp_state==DISP_IDLE || b->disp_state==DISP_CHARGE);
 if(loop)phase%=b->anim_count*65536;
 else if(phase>(b->anim_count-1)*65536)phase=(b->anim_count-1)*65536;
 *first=b->anim_start+phase/65536;*second=*first+1;*blend=(phase&65535)>>4;
 if(*second>=b->anim_start+b->anim_count)*second=loop?b->anim_start:*first;
}
static int shot(Combat *b,int charged){
 static const unsigned damage[]={15,25,40,55,75},extra[]={0,2,4,5,6},rate[]={1200,900,600,300,300};
 if(charged){
  /* ShootLoad: (0.5 + ChargeSize*0.6) * 1.1 * default damage. */
  b->shot_damage=(unsigned)(15*(.5+b->charge_ticks*.01)*1.1);b->shot_tier=0;b->shot_alt=1;
  b->shot_scale=(unsigned)((.5+b->charge_ticks*.01)*1.1*256);if(b->shot_scale>512)b->shot_scale=512;
  b->sound_flags|=DISP_SOUND_ALT;b->charge_ticks=0;
  anim(b,DISP_RELEASE,shoot_start[b->power_level],3,600,3);
 }else{
  if(!b->ammo[0])return 0;
  b->ammo[0]--;unsigned level=b->ammo[0]<10 ? 0 : b->power_level;
  b->ammo[0]-=extra[level];b->shot_damage=damage[level];b->shot_tier=level;b->shot_alt=0;b->shot_scale=205;b->sound_flags|=DISP_SOUND_PRIMARY;
  anim(b,DISP_PRIMARY,shoot_start[b->power_level],3,rate[b->power_level],12);
 }
 b->shots++;b->animation=1;b->flash=0;b->cooldown=(int)duration(b);return 1;
}
int dispersion_tick(Combat *b,int fire,int alternate,int change){
 if(!alternate)b->alt_latched=0;
 b->anim_ticks++;
 if(b->cooldown>0)b->cooldown--;
 if(change && b->disp_state!=DISP_LOWER && (b->owned&2)){
  b->charge_ticks=0;b->pending_weapon=1;anim(b,DISP_LOWER,down_start[b->power_level],5,3000,3);return 0;
 }
 if(b->disp_state==DISP_CHARGE){
  b->charge_ticks++;b->charge_drain++;
  if(b->charge_drain>18){b->charge_drain=0;if(!b->ammo[0])return shot(b,1);b->ammo[0]--;}
  if(!alternate || b->charge_ticks>=120+36*b->power_level)return shot(b,1);
  return 0;
 }
 if(b->disp_state!=DISP_IDLE){
  if(b->anim_ticks<duration(b))return 0;
  if(b->disp_state==DISP_LOWER){b->weapon=1;b->cooldown=0;return 2;}
  idle(b);
 }
 if(alternate && b->ammo[0]){
  b->ammo[0]--;b->charge_ticks=1;b->charge_drain=0;b->disp_state=DISP_CHARGE;b->sound_flags|=DISP_SOUND_CHARGE;return 3;
 }
 if(fire)return shot(b,0);
 return 0;
}

/* AutoMag.uc sequence starts, counts and effective rates (hundredths of FPS).
 * Keep the same pose clock and renderer interpolation as the Dispersion Pistol. */
static void mag_anim(Combat *b,unsigned state) {
    static const struct { unsigned char start,count,tween; unsigned short rate; } sequences[]={
        [MAG_SWAY]={50,2,6,60}, [MAG_TWIDDLE]={50,25,18,1800},
        [MAG_SELECT]={105,30,0,4000}, [MAG_DOWN]={100,5,3,3000},
        [MAG_SHOOT]={0,4,1,7500}, [MAG_RECOVER]={6,3,2,780}, [MAG_SETTLE]={15,5,0,2400},
        [MAG_ALT_TURN]={135,5,3,3900}, [MAG_ALT_RAISE]={20,5,3,3600},
        [MAG_ALT_SHOT]={29,3,3,1200}, [MAG_ALT_RETURN]={45,5,3,2100}, [MAG_ALT_FINISH]={185,5,3,2700},
        [MAG_EJECT]={75,25,3,4500}, [MAG_RELOAD_DOWN]={100,5,3,3600}, [MAG_RELOAD_SELECT]={105,30,4,6400}
    };
    b->mag_state=state;
    b->anim_start=sequences[state].start;b->anim_count=sequences[state].count;
    b->anim_rate=sequences[state].rate;b->tween_ticks=sequences[state].tween;
    b->anim_ticks=0;b->pose_serial++;
}

void automag_select(Combat *b) {
    b->charge_ticks=b->flash=b->cooldown=0;
    b->mag_clip=b->idle_timer=0;
    mag_anim(b,MAG_SELECT);
}

static int mag_fire(Combat *b,unsigned state) {
    if(!b->ammo[1]){mag_anim(b,MAG_SWAY);return 0;}
    if(state!=MAG_ALT_SHOT)b->shot_alt=0;
    b->ammo[1]--;b->mag_clip++;b->shots++;b->flash=3;
    mag_anim(b,state);
    return 1;
}

int automag_tick(Combat *b,int fire,int alternate,int change) {
    b->anim_ticks++;
    if(b->flash)b->flash--;
    if(b->beam_life)b->beam_life--;
    if(b->impact_life)b->impact_life--;
    if(!b->ammo[1] && (b->owned&1) && (b->mag_state==MAG_SWAY || b->mag_state==MAG_TWIDDLE))
        change=1;
    if(change && (b->owned&1) && b->mag_state!=MAG_DOWN){
        mag_anim(b,MAG_DOWN);return 0;
    }
    if(b->mag_state==MAG_SWAY || b->mag_state==MAG_TWIDDLE){
        if(fire && b->ammo[1])return mag_fire(b,MAG_SHOOT);
        if(alternate && b->ammo[1]){b->shot_alt=4;mag_anim(b,MAG_ALT_TURN);return 0;}
        if(++b->idle_timer==90){
            b->idle_timer=0;b->idle_random=b->idle_random*1664525u+1013904223u;
            if((b->idle_random>>16)>=52429)mag_anim(b,MAG_TWIDDLE);
            else if(b->mag_state==MAG_TWIDDLE)mag_anim(b,MAG_SWAY);
        }
        return 0;
    }
    if(b->anim_ticks<duration(b))return 0;
    switch(b->mag_state){
    case MAG_DOWN:b->weapon=0;dispersion_select(b);return 2;
    case MAG_SHOOT:mag_anim(b,MAG_RECOVER);break;
    case MAG_RECOVER:
        if(b->mag_clip>=20 && b->ammo[1])mag_anim(b,MAG_EJECT);
        else if(fire && b->ammo[1])return mag_fire(b,MAG_RECOVER);
        else mag_anim(b,MAG_SETTLE);
        break;
    case MAG_ALT_TURN:mag_anim(b,MAG_ALT_RAISE);break;
    case MAG_ALT_RAISE:return mag_fire(b,MAG_ALT_SHOT);
    case MAG_ALT_SHOT:
        if(alternate && b->ammo[1] && b->mag_clip<20)return mag_fire(b,MAG_ALT_SHOT);
        mag_anim(b,MAG_ALT_RETURN);break;
    case MAG_ALT_RETURN:mag_anim(b,MAG_ALT_FINISH);break;
    case MAG_ALT_FINISH:
        if(b->mag_clip>=20 && b->ammo[1]){mag_anim(b,MAG_EJECT);break;}
        mag_anim(b,MAG_SWAY);b->idle_timer=0;break;
    case MAG_EJECT:mag_anim(b,MAG_RELOAD_DOWN);break;
    case MAG_RELOAD_DOWN:b->mag_clip=0;mag_anim(b,MAG_RELOAD_SELECT);break;
    default:mag_anim(b,MAG_SWAY);b->idle_timer=0;break;
    }
    return 0;
}
