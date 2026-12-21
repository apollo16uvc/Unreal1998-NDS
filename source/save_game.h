#ifndef SAVE_GAME_H
#define SAVE_GAME_H
#include "campaign.h"
#include "game_menu.h"
typedef struct {unsigned map,skill,ticks,health;} SlotInfo;
int storage_init(MenuSettings *settings);
int storage_available(void);
int settings_write(const MenuSettings *settings);
int save_info(unsigned slot,SlotInfo *info);
int save_game(unsigned slot,unsigned map,const Campaign *c,const Player *p,const Combat *b,const SceneCamera *cam);
typedef struct Snapshot Snapshot;
Snapshot *save_read(unsigned slot);
int save_matches(const Snapshot *s,unsigned actors,unsigned movers);
unsigned save_map(const Snapshot *s);
int save_restore(const Snapshot *s,Campaign *c,Player *p,Combat *b,SceneCamera *cam);
#endif
