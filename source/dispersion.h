#ifndef DISPERSION_H
#define DISPERSION_H
#include "combat.h"
enum { DISP_IDLE,DISP_SELECT,DISP_PRIMARY,DISP_CHARGE,DISP_RELEASE,DISP_UPGRADE,DISP_LOWER };
enum { DISP_SOUND_SELECT=1,DISP_SOUND_PRIMARY=2,DISP_SOUND_ALT=4,DISP_SOUND_CHARGE=8,DISP_SOUND_POWER1=16 };
enum { MAG_SWAY,MAG_TWIDDLE,MAG_SELECT,MAG_DOWN,MAG_SHOOT,MAG_RECOVER,MAG_SETTLE,
       MAG_ALT_TURN,MAG_ALT_RAISE,MAG_ALT_SHOT,MAG_ALT_RETURN,MAG_ALT_FINISH,
       MAG_EJECT,MAG_RELOAD_DOWN,MAG_RELOAD_SELECT };
void automag_select(Combat *b);
int automag_tick(Combat *b,int fire,int alternate,int change);
unsigned dispersion_max_ammo(const Combat *b);
void dispersion_select(Combat *b);
void dispersion_upgrade(Combat *b);
int dispersion_tick(Combat *b,int fire,int alternate,int change);
void dispersion_pose(const Combat *b,unsigned *first,unsigned *second,unsigned *blend);
#endif
