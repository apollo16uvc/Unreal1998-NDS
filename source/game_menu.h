#ifndef GAME_MENU_H
#define GAME_MENU_H
enum { MENU_RESUME=1, MENU_NEW, MENU_LOAD, MENU_SAVE=MENU_LOAD+3 };
typedef struct {
    int sensitivity,inverted,bob,stats,music,sound,brightness,fps_cap;
    int distance,reverb,skill,crosshair;
} MenuSettings;
#define MENU_DEFAULTS {4,0,1,0,8,6,4,1,2,1,1,0}
extern MenuSettings menu_settings;
static inline unsigned render_interval(void){return menu_settings.fps_cap?2u:1u;}
int game_menu(int playing,unsigned *target_map);
int menu_save(unsigned slot);
void loading_begin(const char *action,const char *map);
void loading_end(void);
#endif
