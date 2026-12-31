#ifndef MENU_STATE_H
#define MENU_STATE_H
#include "save_game.h"
enum Page { ROOT, OPTIONS, AUDIO, VIDEO, SKILL, LOAD_LIST, SAVE_LIST, MAP_LIST, RECOVERY, QUIT, TEST_CONFIRM, RESTART, OVERWRITE, RELOAD, PAGES };
enum Item { SENS=PAGES, INVERT, BOB, STATS, MUSIC, SOUND, BRIGHT, FPS_CAP, DISTANCE, REVERB, SIGHT,
            CHOOSE, TEST_MAP, SLOT, RETRY_LEVEL, CONFIRM, CANCEL };
typedef struct { const char *label,*help;int action; } MenuRow;
typedef struct { const char *name; int count; MenuRow rows[7]; } MenuPage;
#define SLOTS {{"SLOT ONE","",SLOT},{"SLOT TWO","",SLOT},{"SLOT THREE","",SLOT}}
#define QUESTION(title,yes,no) {title,2,{{"YES",yes,CONFIRM},{"NO",no,CANCEL}}}
static const MenuPage pages[PAGES]={
    [ROOT]={"MAIN MENU",7,{
        {"NEW GAME","Choose your difficulty and start in Vortex Rikers.",SKILL},
        {"LOAD GAME","Continue a saved game.",LOAD_LIST},
        {"OPTIONS","Adjust controls and the touch screen.",OPTIONS},
        {"AUDIO","Change volumes and room reverb.",AUDIO},
        {"VIDEO","Adjust brightness, frame rate, range and crosshair.",VIDEO},
        {"SAVE GAME","Save your progress.",SAVE_LIST},
        {"QUIT","End this game and return to the title.",QUIT}}},
    [OPTIONS]={"OPTIONS",5,{
        {"SENSITIVITY","Change touch aiming speed.",SENS},
        {"INVERT LOOK","Reverse vertical touch aiming.",INVERT},
        {"VIEW BOB","Toggle weapon movement as you walk.",BOB},
        {"TOUCH SCREEN","Choose inventory or stats when you play.",STATS},
        {"TEST MAP","Start a map at the current difficulty.",MAP_LIST}}},
    [MAP_LIST]={"TEST MAP",2,{
        {"VORTEX RIKERS","Start at the prison ship.",TEST_MAP},
        {"NYLEVE FALLS","Start outside with a dispersion pistol.",TEST_MAP}}},
    [VIDEO]={"VIDEO",4,{
        {"BRIGHTNESS","Adjust the brightness of the game view.",BRIGHT},
        {"FPS CAP","Limit play and flyby to 30 FPS. Off allows up to 60 FPS.",FPS_CAP},
        {"DRAW DISTANCE","Set draw distance and fog for the flyby and both maps.",DISTANCE},
        {"CROSSHAIR","Choose your weapon sight.",SIGHT}}},
    [AUDIO]={"AUDIO",3,{
        {"MUSIC VOLUME","Adjust music volume.",MUSIC},
        {"SOUND VOLUME","Adjust sound effect volume.",SOUND},
        {"ROOM REVERB","Use the echoes of each room in Vortex Rikers.",REVERB}}},
    [SKILL]={"DIFFICULTY",4,{
        {"EASY","Take less damage from your own shots. Enemies are weaker.",CHOOSE},
        {"MEDIUM","Standard campaign difficulty.",CHOOSE},
        {"HARD","Full blast damage and tougher enemies.",CHOOSE},
        {"UNREAL","Full blast damage and the toughest enemies.",CHOOSE}}},
    [LOAD_LIST]={"LOAD GAME",3,SLOTS},
    [RECOVERY]={"LOAD GAME",4,{{"RESTART","Restart this level.",RETRY_LEVEL},
        {"SLOT ONE","",SLOT},{"SLOT TWO","",SLOT},{"SLOT THREE","",SLOT}}},
    [SAVE_LIST]={"SAVE GAME",3,SLOTS},
    [TEST_CONFIRM]=QUESTION("TEST MAP?","Discard unsaved progress and start this map.","Keep your current game."),
    [QUIT]=QUESTION("QUIT?","End this session and return to the title.","Return to the main menu."),
    [RESTART]=QUESTION("NEW GAME?","Discard your progress and start in Vortex Rikers.","Keep your current game."),
    [OVERWRITE]=QUESTION("OVERWRITE?","Replace the selected saved game.","Keep the previous save."),
    [RELOAD]=QUESTION("LOAD GAME?","Discard unsaved progress and load this game.","Keep your current game.")
};
typedef struct {
    int page,selected[PAGES],playing;
    SlotInfo slots[3];
    int occupied[3];
    const char *notice;
} MenuState;
static inline int menu_count(const MenuState *s){
    return pages[s->page].count-(s->page==ROOT && !s->playing?2:0);
}
static inline void menu_open(MenuState *s,int playing){
    *s=(MenuState){.playing=playing};
}
static inline void refresh_slots(MenuState *s){
    for(int i=0;i<3;i++)s->occupied[i]=save_info(i,&s->slots[i]);
}
static inline const MenuRow *menu_row(const MenuState *s){
    return &pages[s->page].rows[s->selected[s->page]];
}
static inline void menu_move(MenuState *s,int dy){
    int n=menu_count(s);
    int *i=s->selected+s->page;
    *i=(*i+n+dy)%n;
    s->notice=NULL;
}
static inline int menu_back(MenuState *s){
    if(s->page==RECOVERY)return MENU_RESUME;
    if(s->page==ROOT)return s->playing?MENU_RESUME:0;
    s->page=s->page==MAP_LIST?OPTIONS:s->page==TEST_CONFIRM?MAP_LIST:s->page==OVERWRITE?SAVE_LIST:s->page==RELOAD?LOAD_LIST:s->page==RESTART?SKILL:ROOT;
    s->notice=NULL;
    return 0;
}
static inline int *menu_slider(MenuSettings *v,int action){
    switch(action){
    case SENS:return &v->sensitivity;
    case MUSIC:return &v->music;
    case SOUND:return &v->sound;
    case BRIGHT:return &v->brightness;
    default:return 0;
    }
}
static inline int *menu_choice(MenuSettings *v,int a){
    switch(a){
    case INVERT:return &v->inverted;
    case BOB:return &v->bob;
    case STATS:return &v->stats;
    case FPS_CAP:return &v->fps_cap;
    case DISTANCE:return &v->distance;
    case REVERB:return &v->reverb;
    case SIGHT:return &v->crosshair;
    default:return 0;
    }
}
static inline int menu_act(MenuState *s,MenuSettings *v,int dx){
    int a=menu_row(s)->action;
    s->notice=NULL;
    int *value=menu_slider(v,a);
    if(value){
        int next=dx?*value+dx:(*value+1)%9;
        if(next>=0 && next<=8)*value=next;
        return 0;
    }
    value=menu_choice(v,a);
    if(value){
        int n=a==DISTANCE?RANGE_COUNT:a==SIGHT?5:2;
        *value=(*value+n+(dx?dx:1))%n;
        return 0;
    }
    if(dx)return 0;
    if(a<PAGES){
        s->page=a;
        if(a==SKILL)s->selected[a]=v->skill;
        if(a==SAVE_LIST || a==LOAD_LIST)refresh_slots(s);
    }else if(a==CANCEL)return menu_back(s);
    else if(a==CHOOSE){
        if(!s->playing){v->skill=s->selected[SKILL];return MENU_NEW;}
        s->page=RESTART;
    }else if(a==TEST_MAP){
        if(!s->playing)return s->selected[MAP_LIST]?MENU_NYLEVE:MENU_NEW;
        s->page=TEST_CONFIRM;
    }else if(a==RETRY_LEVEL)return MENU_RETRY;
    else if(a==SLOT){
        int k=s->selected[s->page]-(s->page==RECOVERY);
        if(s->page==SAVE_LIST){
            if(!s->occupied[k])return MENU_SAVE+k;
            s->page=OVERWRITE;
        }else{
            if(!s->occupied[k]){s->notice="This slot is empty.";return 0;}
            if(!s->playing || s->page==RECOVERY)return MENU_LOAD+k;
            s->page=RELOAD;
        }
    }else if(a==CONFIRM){
        switch(s->page){
        case TEST_CONFIRM:return s->selected[MAP_LIST]?MENU_NYLEVE:MENU_NEW;
        case QUIT:menu_open(s,0);return 0;
        case OVERWRITE:return MENU_SAVE+s->selected[SAVE_LIST];
        case RELOAD:return MENU_LOAD+s->selected[LOAD_LIST];
        case RESTART:v->skill=s->selected[SKILL];return MENU_NEW;
        }
    }
    if(s->page>=QUIT)s->selected[s->page]=1;
    return 0;
}
static inline int menu_pitch(const MenuState *s){return s->page==RECOVERY || menu_count(s)>5?23:26;}
static inline int menu_touch_y(const MenuState *s){
    if(s->page>=QUIT)return 46;
    if(s->page==RECOVERY)return 22;
    if(s->page==SKILL)return 26;
    if(s->page==LOAD_LIST || s->page==SAVE_LIST)return 36;
    return menu_count(s)>5?1:(5-menu_count(s))*13;
}
static inline int menu_touch(MenuState *s,MenuSettings *v,int x,int y){
    if(x<0 || x>=256 || y<0 || y>=192)return 0;
    if(y>=168 && x>=174)return menu_back(s);
    int dy=y-menu_touch_y(s);
    if(dy<0 || dy>=menu_pitch(s)*menu_count(s))return 0;
    s->selected[s->page]=dy/menu_pitch(s);
    s->notice=NULL;
    int *slider=menu_slider(v,menu_row(s)->action);
    if(slider){
        if(x>=147)*slider=x>=228?8:(x-147)/9;
        return 0;
    }
    return menu_act(s,v,0);
}
#endif
