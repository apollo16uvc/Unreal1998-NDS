#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu_state.h"
#include "sights.h"
#include "diagnostics.h"
#include "unreal_hud.h"
extern unsigned menu_clock(void);
extern unsigned menu_free_ram(void);
extern PrintConsole *menu_console(void);

#ifdef HAVE_AUDIO
#include <maxmod9.h>
#include "soundbank.h"
#include "music_fade.h"
#endif

static void upload(const void *src,void *dst,unsigned bytes);
#include "flyby.h"
MenuSettings menu_settings=MENU_DEFAULTS;
enum { W=256,H=192,TITLE=136,ROWS=H-TITLE,NTILES=32*24 };
typedef struct {u8 width,texels[22][12];} Capital;
typedef struct {
    u8 mask[ROWS][W],panel[H*W/2];
    Capital font[27];
    u8 medium[95][10][8],padding;
} MenuArt;
_Static_assert(sizeof(MenuArt)==53668,"menu texture pack mismatch");
typedef struct {
    MenuArt art;

    u8 flame[ROWS][W];
    u16 saved_sub[16384],saved_pal[256];
    u16 map[NTILES],pal[16];
    u8 tiles[24576],fire[30][130];
    u32 random;
} Screen;
typedef struct {
    u32 castle[CASTLE_WORD_LIMIT+1];
    CastleQueue queue;
    SkyZone sky;
    Storm storm;
    WaterArt water;
    u16 world_swap[WORLD_BYTES/2];
    u16 mip_swap[CASTLE_MIP_BYTES/2];
    u16 saved_tex[INTRO_BYTES/2],saved_palette[(INTRO_PALETTE_BYTES+SKY_PALETTE_BYTES+WATER_PALETTE_BYTES+ACTOR_PALETTE_BYTES+FIRE_PALETTE_BYTES+FLARE_PALETTE_BYTES)/2];
} Flight;

/* Simulate heat under the black title, independently of campaign time.
 * Heat is a half-resolution field. The alpha mask is full resolution. */
static unsigned next_random(Screen *v){
    v->random=v->random*1664525u+1013904223u;
    return v->random>>24;
}
static void fire_step(Screen *v){
    for(int x=1;x<=128;x++){
        int seed=next_random(v);
        v->fire[29][x]=seed<44?68:176+seed/4;
    }
    for(int y=0;y<29;y++){
        for(int x=1;x<=128;x++){
            unsigned rnd=next_random(v);
            int wind=rnd<65?-1:rnd>195?1:0;
            const u8 *p=&v->fire[y+1][x];
            int a=(p[-1]+p[1]+5*p[wind]+v->fire[y][x])/8-(int)(rnd%14);
            v->fire[y][x]=a>0?a:0;
        }
    }
}
/* Split the title into strips so that polling the stylus never waits
 * on a full fire update. Present the four strips as a single frame. */
static void title_strip(Screen *v,int strip){
    if(!strip)fire_step(v);
    int end=(strip+1)*(ROWS/4);
    for(int y=strip*(ROWS/4);y<end;y++)for(int x=0;x<W;x++){
        const u8 *p=&v->fire[y/2][1+x/2];
        int h=(p[-1]+2*p[0]+p[1])/4;
        if(x&1)h=(h+p[1])/2;
        if(y&1)h=(h+p[130])/2;
        h=h>12?h-12:0;
        int edge=128-abs(128-x);
        if(edge<56)h=h*edge/56;
        if(y<8)h=h*y/8;
        int alpha=255-v->art.mask[y][x];
        int green=(h*alpha)/1410;
        if(green>31)green=31;
        v->flame[y][x]=(alpha>175 && h<24)?0:(green+1);
    }
}

#include "menu_water.h"
static void prepare_palettes(Screen *v){
    static const u16 base[]={
        METAL_RAMP,
        RGB15(1,4,0),RGB15(1,7,0),RGB15(2,10,1),RGB15(3,14,1),
        RGB15(4,17,2),RGB15(7,22,4),RGB15(17,26,14)
    };
    memcpy(v->pal,base,sizeof(base));
}
static void dot(Screen *v,int x,int y,unsigned c){
    if((unsigned)x>=W || (unsigned)y>=H)return;
    unsigned index=((y>>3)*32+(x>>3))*32+(y&7)*4+((x&7)>>1);
    int shift=(x&1)*4;
    v->tiles[index]=(v->tiles[index]&~(15u<<shift))|(c<<shift);
}
static const Capital *cap(Screen *v,char ch){
    if(ch>='A' && ch<='Z')return v->art.font+(ch-'A');
    if(ch=='?')return v->art.font+26;
    return NULL;
}
static int width(Screen *v,const char *label){
    int n=0;
    for(;*label;label++){
        const Capital *g=cap(v,*label);
        n+=g?g->width:4;
    }
    return n;
}
static void large(Screen *v,int x,int y,const char *label,int level){
    for(;*label;label++){
        const Capital *g=cap(v,*label);
        if(!g){x+=4;continue;}
        for(int j=0;j<22;j++)for(int i=0;i<12;i++){
            int t=g->texels[j][i];
            if(!t)continue;
            int ink=level==2?8+t:9+t/2;
            dot(v,x+i+1,y+j+1,0);
            dot(v,x+i,y+j,ink);
        }
        x+=g->width;
    }
}
static void small(Screen *v,int x,int y,const char *text,int n,int on){
    for(int k=0;k<n;k++){
        unsigned ch=(unsigned char)text[k];
        if(ch<32 || ch>126)continue;
        for(int j=0;j<10;j++)for(int i=0;i<8;i++){
            int t=v->art.medium[ch-32][j][i];
            if(!t)continue;
            dot(v,x+i+1,y+j+1,0);
            dot(v,x+i,y+j,on?8+t:9+t/2);
        }
        x+=8;
    }
}
static void label(Screen *v,int x,int y,const char *text,int on){
    small(v,x,y,text,strlen(text),on);
}
static void help(Screen *v,int y,const char *text){
    while(*text && y<=158){
        int n=0,w=0,space=0;
        while(text[n]){
            if(text[n]==' ')space=n;
            w+=8;
            if(w>208){if(space)n=space;break;}
            n++;
        }
        small(v,24,y,text,n,1);
        text+=n;
        if(*text==' ')text++;
        y+=12;
    }
}
static void draw_touch(Screen *v,const MenuState *s){
    const MenuPage *p=pages+s->page;
    memcpy(v->tiles,v->art.panel,sizeof(v->tiles));
    int selected=s->selected[s->page];
    int config=s->page==OPTIONS || s->page==AUDIO || s->page==VIDEO;
    int question=s->page>=QUIT;
    int recovery=s->page==RECOVERY;
    int slots=recovery || s->page==LOAD_LIST || s->page==SAVE_LIST;
    if(question || slots || s->page==MAP_LIST || s->page==SKILL)large(v,128-width(v,p->name)/2,2,p->name,2);
    for(int i=0;i<menu_count(s);i++){
        const MenuRow *row=p->rows+i;
        int a=row->action;
        int y=menu_touch_y(s)+2+menu_pitch(s)*i;
        int x=s->page==MAP_LIST?128-width(v,row->label)/2:config?6:slots?13:question?110:84;
        int level=selected==i?2:1;
        large(v,x,y,row->label,level);
        int *value=menu_slider(&menu_settings,a);
        if(value){
            if(a==MUSIC && menu_settings.muted){
                label(v,149,y+6,"Muted",selected==i);
                continue;
            }
            for(int j=0;j<9;j++){
                int l=147+9*j;
                for(int b=0;b<8;b++)for(int k=0;k<8;k++)
                    dot(v,l+k,y+7+b,j==*value?(b<2?15:13):b==4?11:0);
            }
        }else if(a==SLOT){
            int slot=i-recovery;
            const SlotInfo *info=&s->slots[slot];
            char line[20]="Empty";
            if(s->occupied[slot])snprintf(line,sizeof(line),"%s %u HP",info->map?"NyLeve":"Vortex",info->health);
            label(v,127,y+6,line,selected==i);
        }else if((value=menu_choice(&menu_settings,a))){
            static const char *range[RANGE_COUNT]={"Short","Medium","Far","Unlimited"};
            static const char *sight[]={"Classic","Dot","Cross","Ring","Off"};
            const char *text=a==STATS?(*value?"Stats":"Items"):a==DISTANCE?range[*value]:
                a==SIGHT?sight[*value]:*value?"On":"Off";
            label(v,149,y+6,text,selected==i);
            if(a==SIGHT)for(int b=-6;b<=6;b++)for(int k=-6;k<=6;k++)
                if(sight_pixel(*value,k,b))dot(v,224+k,y+11+b,15);
        }
    }
    if(recovery && !selected)help(v,134,"Restart the current level.");
    else if(slots){
        selected-=recovery;
        char line[32];
        const SlotInfo *info=&s->slots[selected];
        if(s->occupied[selected]){
            unsigned sec=info->ticks/60;
            snprintf(line,sizeof(line),"%s  %u min %02u sec",pages[SKILL].rows[info->skill].label,sec/60,sec%60);
            label(v,24,119,line,1);
        }
        help(v,134,s->notice?s->notice:storage_available()?
            (s->page==SAVE_LIST?"Select a slot to save.":"Select a game to load."):"No writable SD. Saves last until power off.");
    }else if(menu_count(s)<=5)help(v,132,s->notice?s->notice:menu_row(s)->help);
    else if(s->notice)label(v,8,176,s->notice,1);
    if(config && !storage_available())label(v,8,176,"Session only",0);
    if(s->page!=ROOT || s->playing)
        label(v,178,176,s->page==ROOT?"[Resume]":"[Back]",1);
}
/* The flyby borrows the tails of C and E. H contains the console,
 * inventory and translator tiles. Restore both before the 3D renderer runs. */
static void upload(const void *src,void *dst,unsigned bytes){
    DC_FlushRange(src,bytes);
    dmaCopy(src,dst,bytes);
}
/* Keep the bottom LCD visible during map and checkpoint I/O. Bank H
 * normally carries the inventory and console, so restore all 32 KiB. */
static Screen *loading;
static unsigned load_start,load_mode,load_bg;
enum { BAR_STEPS=80 };
static volatile unsigned load_goal,load_fill;
static int boot_panel;
int loading_init_hud(void){
    return unreal_hud_init(loading?loading->saved_sub:NULL,loading?loading->saved_pal:NULL);
}
void loading_progress(unsigned percent){
    if(!loading)return;
    unsigned goal=percent*BAR_STEPS/100;
    if(goal>load_goal && goal<=BAR_STEPS)load_goal=goal;
}
// Update two pixels at a time with aligned 16-bit VRAM writes. Animate in VBlank even while
// NitroFS is busy. No filesystem, allocation or DMA work in this callback.
void loading_tick(void){
    unsigned end=load_goal,i=load_fill;
    if(i>=end)return;
    unsigned step=1;
    if(end==BAR_STEPS)step=6;
    else if(!boot_panel && end-i>10)step=4;
    for(unsigned n=0;n<step && i<end;n++,i++){
        volatile u16 *dst=BG_GFX_SUB+(14*32+6+i/4)*16+(i%4)/2;
        unsigned shift=(i&1)*8;
        for(unsigned row=0;row<4;row++){
            unsigned color=(15-row)*0x11;
            dst[2*row]=(dst[2*row]&~(255u<<shift))|(color<<shift);
        }
    }
    load_fill=i;
}
void loading_begin(const char *action,const char *map){
    if(loading)return;
    Screen *v=calloc(1,sizeof(*v));
    if(!v)return;
    FILE *f=fopen("nitro:/textures/menu.bin","rb");
    int ok=f && fread(&v->art,sizeof(v->art),1,f)==1;
    if(f)fclose(f);
    if(!ok){free(v);return;}
    loading=v;
    boot_panel=!strcmp(map,"UNREAL");
    prepare_palettes(v);
    memcpy(v->tiles,v->art.panel,sizeof(v->tiles));
    for(int i=0;i<NTILES;i++)v->map[i]=i;
    large(v,128-width(v,map)/2,80,map,2);
    label(v,128-4*(int)strlen(action),58,action,1);
    for(int x=46;x<210;x++)for(int y=110;y<118;y++)
        dot(v,x,y,y==110 || x==46?6:y==117 || x==209?4:1);
    load_mode=REG_DISPCNT_SUB;load_bg=REG_BG0CNT_SUB;
    memcpy(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
    memcpy(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
    swiWaitForVBlank();
    upload(v->tiles,BG_GFX_SUB,sizeof(v->tiles));
    upload(v->map,BG_GFX_SUB+12288,sizeof(v->map));
    upload(v->pal,BG_PALETTE_SUB,sizeof(v->pal));
    REG_BG0CNT_SUB=12<<8;
    REG_DISPCNT_SUB=MODE_0_2D|DISPLAY_BG0_ACTIVE;
    load_start=menu_clock();
    load_fill=0;
    loading_progress(18);
}
static void play_title(void){
#ifdef HAVE_AUDIO
    mmStart(MOD_FLIGHT,MM_PLAY_LOOP);
    mmSetModuleVolume(menu_settings.muted?0:MUSIC_FULL*menu_settings.music/8);
#endif
}
static void loading_finish(int title){
    load_goal=BAR_STEPS;
    do{swiWaitForVBlank();diagnostics_poll();}while(load_fill<BAR_STEPS || menu_clock()-load_start<17);
    // Allow for Maxmod buffering. Queue the module only after
    // the first castle draw, while the completed bar is still visible.
    if(title){swiWaitForVBlank();play_title();}
    swiWaitForVBlank();
    load_goal=0;
    loading=NULL;
}
void loading_end(void){
    Screen *v=loading;
    if(!v)return;
    loading_finish(0);
    upload(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
    upload(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
    REG_BG0CNT_SUB=load_bg;REG_DISPCNT_SUB=load_mode;
    free(v);
}
int game_menu(int playing,unsigned *target_map){
    MenuState state;
    menu_open(&state,playing);
    if(playing==2){state.page=RECOVERY;refresh_slots(&state);}
    // Reuse the boot panel and its VRAM backup. The flyby has very
    // little free memory and must not allocate a second screen.
    int boot=!playing && loading;
    Screen *v=boot?loading:calloc(1,sizeof(*v));
    if(boot)loading_progress(92);
    if(!v)return playing?MENU_RESUME:MENU_NEW;
    FILE *f=fopen("nitro:/textures/menu.bin","rb");
    int art=f && fread(&v->art,sizeof(v->art),1,f)==1;
    Flight *fly=playing?NULL:calloc(1,sizeof(Flight));
    // Reuse the display-list buffer for the one-time texture upload.
    if(art && !playing)art=fly &&
        fread(fly->world_swap,WORLD_BYTES,1,f)==1 &&
        fread(fly->queue.lists[0].list,INTRO_PALETTE_BYTES,1,f)==1 &&
        fread(fly->castle,4,1,f)==1 && fly->castle[0]>INTRO_WORDS && fly->castle[0]<=CASTLE_WORD_LIMIT
        && fread(fly->castle+1,4,fly->castle[0],f)==fly->castle[0] &&
        fread(fly->queue.lists[1].list,SKY_TEXTURE_BYTES+SKY_PALETTE_BYTES,1,f)==1 &&
        fread(&fly->sky,sizeof(fly->sky),1,f)==1 &&
        fread(&fly->queue.torch.art,sizeof(TorchArt),1,f)==1 &&
        fread(&fly->water,sizeof(WaterArt),1,f)==1 &&
        fread(&fly->queue.actors,sizeof(FlightActors),1,f)==1 &&
        fread((u8 *)fly->queue.lists[0].list+INTRO_PALETTE_BYTES,ACTOR_TEXTURE_BYTES+ACTOR_PALETTE_BYTES,1,f)==1 &&
        fread(fly->mip_swap,CASTLE_MIP_BYTES,1,f)==1;
    if(f)fclose(f);
    if(!art){
        free(fly);
        if(boot)loading_end();else free(v);
        return playing?MENU_RESUME:MENU_NEW;
    }
    if(boot)loading_progress(97);
#ifdef HAVE_AUDIO
    static int loaded_move,loaded_enter;
    if(!loaded_move)loaded_move=!mmLoadEffect(SFX_MENU_MOVE);
    if(!loaded_enter)loaded_enter=!mmLoadEffect(SFX_MENU_ENTER);
#endif
    v->random=1998;
    prepare_palettes(v);
    for(int tile=0;tile<NTILES;tile++)v->map[tile]=tile;
    for(int i=0;i<36;i++)fire_step(v);
    u32 main_mode=REG_DISPCNT,sub_mode=boot?load_mode:REG_DISPCNT_SUB;
    u16 console=boot?load_bg:REG_BG0CNT_SUB,backdrop=BG_PALETTE[0];

    draw_touch(v,&state);
    if(fly && state.page==ROOT)label(v,178,176,"[Stats]",1);
    for(int i=0;i<4;i++)title_strip(v,i);

    u32 clear=GFX_CLEAR_COLOR;
    u8 world_bank=VRAM_D_CR,bank=VRAM_C_CR,palette_bank=VRAM_E_CR;
    u16 *tex=VRAM_C+INTRO_C/2,*pal=VRAM_E+INTRO_E/2;
    swiWaitForVBlank();
    swiWaitForVBlank();
    // Leave the lower LCD on the boot panel until the castle is ready.
    if(fly)REG_DISPCNT=MODE_0_2D;
    if(!boot)REG_DISPCNT_SUB=MODE_0_2D;
    if(fly){
        BG_PALETTE[0]=0;
        glClearColor(0,0,0,31);
        flight_range=-1;
        vramSetBankC(VRAM_C_LCD);
        vramSetBankE(VRAM_E_LCD);
        /* Preserve the gameplay window immediately below the sky and logo. */
        u16 *mips=tex-CASTLE_MIP_BYTES/2;
        for(unsigned i=0;i<CASTLE_MIP_BYTES/2;i++){
            u16 old=mips[i];
            mips[i]=fly->mip_swap[i];
            fly->mip_swap[i]=old;
        }
        memcpy(fly->saved_tex,tex,sizeof(fly->saved_tex));
        memcpy(fly->saved_palette,pal,sizeof(fly->saved_palette));
    }
    if(!boot){
        memcpy(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
        memcpy(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
    }
    const Intro *intro=fly?(const Intro *)(fly->castle+1):NULL;
    unsigned start=menu_clock(),last=start;
    int stats=0; // Diagnostics are temporary. Always open the menu first.
    DiagnosticSample perf={0};
    unsigned window=start,frames=0;
    if(fly){
        diagnostics_reset();
        perf.flight_total=intro->frames;
        // Exchange the world upload with the gameplay data in texture slot 3.
        vramSetBankD(VRAM_D_LCD);
        for(unsigned i=0;i<WORLD_BYTES/2;i++){
            u16 old=VRAM_D[i];
            VRAM_D[i]=fly->world_swap[i];
            fly->world_swap[i]=old;
        }
        upload(fly->queue.lists[0].list,pal,INTRO_PALETTE_BYTES);
        u32 *stage=fly->queue.lists[1].list;
        upload(stage,tex+LOGO_BYTES/2,SKY_TEXTURE_BYTES);
        upload(stage+SKY_TEXTURE_BYTES/4,pal+INTRO_PALETTE_BYTES/2,SKY_PALETTE_BYTES);
        // Generate a separate 64px radial storm texture.
        u8 *glow=(u8 *)stage;
        for(int i=0;i<4096;i++){
            int x=(i%64)*2-63,y=(i/64)*2-63;
            int a=4096-x*x-y*y;
            glow[i]=a>0?(((a*a*31)>>24)<<3)|7:0;
        }
        upload(glow,tex+(LOGO_BYTES+SKY_TEXTURE_BYTES+CORONA_TEXTURE_BYTES)/2,4096);
        stage[0]=fly->queue.lists[0].list[0]=0;
        _Static_assert(ACTOR_PALETTE_BYTES+INTRO_PALETTE_BYTES+ACTOR_TEXTURE_BYTES<=INTRO_BATCH_WORDS*4,"combined staging");
        u16 *actor_tex=tex+(INTRO_BYTES-ACTOR_TEXTURE_BYTES)/2;
        upload(fly->queue.torch.art.lens,actor_tex-4096-HORIZON_BYTES/2,4096);
        horizon_pixels(glow);
        upload(glow,actor_tex-HORIZON_BYTES/2,HORIZON_BYTES);
        stage[0]=0;
        upload((u8 *)fly->queue.lists[0].list+INTRO_PALETTE_BYTES,actor_tex,ACTOR_TEXTURE_BYTES);
        upload((u8 *)fly->queue.lists[0].list+INTRO_PALETTE_BYTES+ACTOR_TEXTURE_BYTES,pal+(WATER_PAL+1-INTRO_PAL)*8,ACTOR_PALETTE_BYTES);
        for(int i=0;i<2;i++)upload(fly->queue.torch.art.fire[i][0],VRAM_D+(i?15:10)*2048,4096);
        upload(fly->water.frame[0],VRAM_D+WATER_SLOT*2048,4096);
        VRAM_D_CR=world_bank;
        upload(fly->water.palette,pal+(WATER_PAL-INTRO_PAL)*8,WATER_PALETTE_BYTES);
        upload(fire_palette,pal+(FIRE_PAL-INTRO_PAL)*8,sizeof(fire_palette));
        upload(flare_palette,pal+(FLARE_PAL-INTRO_PAL)*8,sizeof(flare_palette));
        storm_init(&fly->storm,pal);
        VRAM_E_CR=palette_bank;
        upload(v->flame,tex,sizeof(v->flame));
        VRAM_C_CR=bank;

        glMatrixMode(GL_PROJECTION);glPushMatrix();
        glMatrixMode(GL_MODELVIEW);glPushMatrix();
        glViewport(0,0,255,191);
#ifdef HAVE_AUDIO
        // Apply the title mix before the first input, including a hands-off loop.
        mmSetModuleVolume(menu_settings.muted?0:MUSIC_FULL*menu_settings.music/8);
        mmSetEffectsVolume(menu_settings.sound*128);
        ambience_start();
#endif
        castle_draw(intro,&fly->queue,&fly->sky,0,1);
    }
    if(boot)loading_finish(1);
    if(stats){
        upload(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
        upload(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
        REG_BG0CNT_SUB=console;
        consoleClear();
        perf.flight_frame=1;
        perf.free_ram=menu_free_ram();
        diagnostics_sample(&perf);
        diagnostics_draw(menu_console(),&perf);
    }else{
        upload(v->pal,BG_PALETTE_SUB,sizeof(v->pal));
        upload(v->tiles,BG_GFX_SUB,sizeof(v->tiles));
        upload(v->map,BG_GFX_SUB+12288,sizeof(v->map));
        REG_BG0CNT_SUB=12<<8;
    }
    if(!boot)swiWaitForVBlank();
    REG_DISPCNT_SUB=MODE_0_2D|DISPLAY_BG0_ACTIVE;
    if(fly){
        REG_DISPCNT=MODE_0_3D|DISPLAY_BG0_ACTIVE;
        start=last=window=menu_clock();
        if(!boot)play_title();
    }
    setBrightness(1,(menu_settings.brightness-4)*2);
    MenuWater *water=calloc(1,sizeof(*water));
    if(water)menu_water_init(water);
    unsigned wet_clock=menu_clock();
    int dirty=0,strip=0,result=0;
    while(!result){
        // A capped flyby submits on alternate refreshes. Use the other
        // refresh for the lower LCD, giving input changes priority.
        unsigned clock=menu_clock();
        int wet=water && !dirty && !stats && clock-wet_clock>=4 &&
                (!fly || render_interval()==1 || clock!=last);
        if(wet){
            wet_clock=clock;
            menu_water_tick(water);
            menu_water_draw(v,water);
        }
        if(dirty){
            if(water)water->changed=0;
            draw_touch(v,&state);
            if(fly && state.page==ROOT)label(v,178,176,"[Stats]",1);
            setBrightness(1,(menu_settings.brightness-4)*2);
        }
        if(fly && !wet && !dirty){
            title_strip(v,strip++);
        }
        swiWaitForVBlank();
        if(strip==4){
            vramSetBankC(VRAM_C_LCD);
            upload(v->flame,tex,sizeof(v->flame));
            VRAM_C_CR=bank;
            strip=0;
        }
        if(dirty || wet)upload(v->tiles,BG_GFX_SUB,sizeof(v->tiles));
        unsigned now=menu_clock();
        if(fly && now-last>=render_interval()){
            unsigned begin=TIMER_DATA(0);
            unsigned elapsed=now-start;
            if(elapsed/2!=(last-start)/2){
                int previous_light=fly->storm.level;
                torch_upload(&fly->queue.torch,VRAM_D,elapsed,world_bank);
                storm_tick(&fly->storm,elapsed,intro->view[(elapsed/2)%intro->frames].matrix,pal,palette_bank,menu_settings.sound);
#ifdef HAVE_AUDIO
                ambience_tick(intro->view[(elapsed/2)%intro->frames].matrix);
                calls_tick(((last-start)/2)%intro->frames,(elapsed/2)%intro->frames);
#endif
                fly->queue.flash=fly->storm.level;
                water_tick(&fly->water,elapsed,VRAM_D,world_bank,pal,palette_bank,previous_light,fly->storm.level);
            }
            castle_draw(intro,&fly->queue,&fly->sky,now-start,stats && perf.frames==0);
            perf.submission+=(TIMER_DATA(0)-begin)&65535;
            perf.frames++;
            last=now;
            frames++;
            unsigned dt=now-window;
            if(dt>=60){
                perf.fps10=(frames*598+dt/2)/dt;
                window=now;frames=0;
            }
            if(stats && perf.frames>=(menu_settings.fps_cap?6:12)){
                perf.flight_frame=((now-start)/2)%intro->frames+1;
                perf.free_ram=menu_free_ram();
                diagnostics_sample(&perf);
                diagnostics_draw(menu_console(),&perf);
            }
        }
        /* ARM7 reports keep arriving while gameplay is stopped. Keep FIFO
         * space available for touch packets during long menu sessions. */
        diagnostics_poll();
        scanKeys();
        unsigned down=keysDown();
        if(fly && state.page==ROOT && !(down&KEY_START)){
            int toggle=down&KEY_SELECT;
            if(stats)toggle|=down&(KEY_TOUCH|KEY_A|KEY_B);
            else if(down&KEY_TOUCH){
                touchPosition t;touchRead(&t);
                toggle|=t.px>=162 && t.py>=164;
            }
            if(toggle){
                stats=!stats;
                if(stats){
                    upload(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
                    upload(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
                    REG_BG0CNT_SUB=console;
                    consoleClear();
                    perf.free_ram=menu_free_ram();
                    diagnostics_sample(&perf);
                    diagnostics_draw(menu_console(),&perf);
                }else{
                    upload(v->pal,BG_PALETTE_SUB,sizeof(v->pal));
                    upload(v->tiles,BG_GFX_SUB,sizeof(v->tiles));
                    upload(v->map,BG_GFX_SUB+12288,sizeof(v->map));
                    REG_BG0CNT_SUB=12<<8;
                }
                dirty=0;
                continue;
            }
            if(stats){dirty=0;continue;}
        }
        MenuState before=state;
        MenuSettings old=menu_settings;
        if(down&KEY_START && (state.playing || state.page==ROOT))
            result=state.playing?MENU_RESUME:MENU_NEW;
        else if(down&KEY_B)result=menu_back(&state);
        else if(down&KEY_UP)menu_move(&state,-1);
        else if(down&KEY_DOWN)menu_move(&state,1);
        else if(down&KEY_LEFT)menu_act(&state,&menu_settings,-1);
        else if(down&KEY_RIGHT)menu_act(&state,&menu_settings,1);
        else if(down&KEY_A)result=menu_act(&state,&menu_settings,0);
        else if(down&KEY_TOUCH){
            touchPosition t;
            touchRead(&t);
            result=menu_touch(&state,&menu_settings,t.px,t.py);
        }
        if(result>=MENU_SAVE){
            state.page=SAVE_LIST;
            state.notice="Saving game. Keep power on.";
            draw_touch(v,&state);
            swiWaitForVBlank();
            upload(v->tiles,BG_GFX_SUB,sizeof(v->tiles));
            int ok=menu_save(result-MENU_SAVE);
            refresh_slots(&state);
            state.notice=ok?(storage_available()?"Game saved.":"Saved in RAM until power off."):"Save failed. Check space or player health.";
            result=0;
        }
        // Commit genuine changes immediately, including while a page
        // stays open. Selecting a new music level also clears shortcut mute.
        if(old.music!=menu_settings.music)menu_settings.muted=0;
        if(memcmp(&old,&menu_settings,sizeof(old)) && storage_available() &&
           !settings_write(&menu_settings))state.notice="Write failed";
        dirty=result || memcmp(&before,&state,sizeof(state)) ||
            memcmp(&old,&menu_settings,sizeof(menu_settings));
#ifdef HAVE_AUDIO
        if(dirty){
            mmSetEffectsVolume(menu_settings.sound*128);
            if(!playing)mmSetModuleVolume(menu_settings.muted?0:MUSIC_FULL*menu_settings.music/8);
            int move=down&(KEY_UP|KEY_DOWN);
            if(menu_settings.sound && (move?loaded_move:loaded_enter)){
                mm_sound_effect fx={.id=move?SFX_MENU_MOVE:SFX_MENU_ENTER,.rate=1024,
                    .volume=move?127:254,.panning=128};
                mmEffectEx(&fx);
            }
        }
#endif
    }
    do{ swiWaitForVBlank();diagnostics_poll();scanKeys(); }while(keysHeld()&(KEY_START|KEY_TOUCH|KEY_A|KEY_B));
    if(fly)REG_DISPCNT=MODE_0_2D;
    REG_DISPCNT_SUB=MODE_0_2D;
    swiWaitForVBlank();
    if(fly){
#ifdef HAVE_AUDIO
        ambience_stop();
        if(fly->storm.handle){mmEffectCancel(fly->storm.handle);swiWaitForVBlank();}
        if(fly->storm.loaded)mmUnloadEffect(SFX_THUNDER);
#endif
        storm_glow.power=0;
        glDisable(GL_FOG);
        GFX_CLEAR_COLOR=clear;
        glMatrixMode(GL_PROJECTION);glPopMatrix(1);
        glMatrixMode(GL_MODELVIEW);glPopMatrix(1);
        glViewport(0,192-HUD_VIEW_HEIGHT,255,191);
        vramSetBankC(VRAM_C_LCD);
        vramSetBankE(VRAM_E_LCD);
        vramSetBankD(VRAM_D_LCD);
        upload(fly->world_swap,VRAM_D,WORLD_BYTES);
        VRAM_D_CR=world_bank;
        upload(fly->mip_swap,tex-CASTLE_MIP_BYTES/2,CASTLE_MIP_BYTES);
        upload(fly->saved_tex,tex,sizeof(fly->saved_tex));
        upload(fly->saved_palette,pal,sizeof(fly->saved_palette));
        VRAM_E_CR=palette_bank;
    }
    upload(v->saved_sub,BG_GFX_SUB,sizeof(v->saved_sub));
    upload(v->saved_pal,BG_PALETTE_SUB,sizeof(v->saved_pal));
    VRAM_C_CR=bank;
    BG_PALETTE[0]=backdrop;
    REG_BG0CNT_SUB=console;
    REG_DISPCNT_SUB=sub_mode;
    REG_DISPCNT=main_mode;
    free(water);
    free(fly);
    free(v);
    if(result>=MENU_LOAD)*target_map=state.slots[result-MENU_LOAD].map;
    return result;
}
