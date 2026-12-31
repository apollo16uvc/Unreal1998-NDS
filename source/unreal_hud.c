#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unreal_hud.h"
#include "hud_touch_map.h"
#include "game_menu.h"
#include "sights.h"

static u8 original_sight[256] __attribute__((aligned(4)));
static int status_bg,background,shown=-1,mag_art;
static unsigned short console_colors[256] __attribute__((aligned(4)));

static int read_art(const char *file,void *buffer,size_t bytes) {
    FILE *stream=fopen(file,"rb");
    if(!stream)return 0;
    int ok=fread(buffer,1,bytes,stream)==bytes;
    fclose(stream);return ok;
}
int unreal_hud_init(unsigned short *staged,const unsigned short *palette) {
    unsigned char *upload=malloc(TOUCH_TILE_BYTES>STATUS_BYTES?TOUCH_TILE_BYTES:STATUS_BYTES);
    if(!upload)return 0;
    int ok=read_art("nitro:/textures/hud.bin",upload,STATUS_BYTES);
    if(ok){
        memcpy(original_sight,upload+64*STATUS_RETICLE,sizeof(original_sight));
        status_bg=bgInit(1,BgType_Text8bpp,BgSize_T_256x256,7,0);
        bgHide(status_bg);
        DC_FlushRange(upload,STATUS_BYTES);
        dmaCopy(upload,bgGetGfxPtr(status_bg),STATUS_BYTES);
        dmaCopy(status_palette,BG_PALETTE,sizeof(status_palette));
        memset(bgGetMapPtr(status_bg),0,2048);
        bgSetPriority(0,1);bgSetPriority(status_bg,0);
    }
    if(ok)ok=read_art("nitro:/textures/touch.bin",upload,TOUCH_TILE_BYTES);
    if(ok){
        /* HUD and console share bank H and the sub-engine palette. */
        background=bgInitSub(1,BgType_Text8bpp,BgSize_T_256x256,5,0);
        bgHide(background);
        // Keep bank H displaying the loader. Prepare the hidden gameplay
        // tiles directly in the menu's existing bank backup.
        memcpy(console_colors,palette?palette:BG_PALETTE_SUB,sizeof(console_colors));
        if(staged)memcpy((u8 *)staged+TILE_OFFSET*64,upload,TOUCH_TILE_BYTES);
        else{
            DC_FlushRange(upload,TOUCH_TILE_BYTES);
            dmaCopy(upload,(u8 *)bgGetGfxPtr(background)+TILE_OFFSET*64,TOUCH_TILE_BYTES);
        }
        bgShow(status_bg);
    }
    free(upload);return ok;
}
void unreal_touch_draw(int visible,unsigned owned,int weapon,int translator,const ItemAmounts *items) {
    static unsigned previous[4];
    static uint16_t amounts[ITEM_COUNT];
    int changed=visible!=shown;
    if(changed){
        shown=visible;
        memcpy(BG_PALETTE_SUB,visible?touch_palette:console_colors,sizeof(console_colors));
        if(visible){bgHide(4);bgShow(background);}
        else {bgHide(background);bgShow(4);}
    }
    if(!visible)return;
    unsigned state[]={owned,(unsigned)weapon,(unsigned)!!translator,(unsigned)mag_art};
    if(!changed && !memcmp(previous,state,sizeof(state)) &&
       !memcmp(amounts,items->amount,sizeof(amounts)))return;
    memcpy(previous,state,sizeof(state));
    memcpy(amounts,items->amount,sizeof(amounts));
    unsigned widths[ITEM_COUNT]={0},mask=!!translator;
    static unsigned old_widths[ITEM_COUNT];
    unsigned flares=items->amount[ITEM_FLARE];
    for(unsigned i=1;i<ITEM_COUNT;i++)if(items->amount[i]){
        widths[i]=item_meter(i,items->amount[i]);
        mask|=1u<<i;
    }
    hud_touch_map(bgGetMapPtr(background),owned,weapon,mask,flares>99?99:flares,mag_art);
    volatile u16 *tiles=bgGetGfxPtr(background);
    for(unsigned i=1;i<ITEM_COUNT;i++)if(widths[i]!=old_widths[i]){
        old_widths[i]=widths[i];
        if(!widths[i])continue;
        /* Two white scanlines over a dark track inside the button edges. */
        for(unsigned x=0;x<32;x+=2){
            unsigned tile=touch_buttons[(HUD_WEAPONS+i)*12+4+x/8];
            unsigned word=(TILE_OFFSET+tile)*32+28+(x%8)/2;
            unsigned low=x==0 ? tiles[word]&255 : x<=widths[i]?255:254;
            unsigned high=x==30 ? tiles[word]>>8 : x+1<=widths[i]?255:254;
            tiles[word]=low|(high<<8);
            unsigned row_above=word-4;
            low=x==0 ? tiles[row_above]&255 : low;
            high=x==30 ? tiles[row_above]>>8 : high;
            tiles[row_above]=low|(high<<8);
        }
    }
}
/* Bank G holds only main-engine BG tiles and its map. Row 20 starts the
 * opaque status strip. Tile zero is transparent everywhere above it. */
static void patch(u16 *map,unsigned x,unsigned y,unsigned w,unsigned h,unsigned first) {
    for(unsigned row=0;row<h;row++)
        for(unsigned col=0;col<w;col++)map[(y+row)*32+x+col]=first+row*w+col;
}
enum { FIELD_TILES=5*4, VALUE_TILE=STATUS_MAG_ICON+STATUS_MAG_BYTES/64,
       RACK_TILE=VALUE_TILE+3*FIELD_TILES, STATUS_ROW=HUD_VIEW_HEIGHT/8 };
_Static_assert((RACK_TILE+32)*64<=14*1024,"HUD overlaps the bank G tile map");
_Static_assert(TOUCH_TILE_BYTES+TOUCH_MAG_BYTES<=20*1024,"Touch tiles exceed bank H");

/* DS BG VRAM accepts halfword writes. Adjacent indexed pixels share a word. */
static void pixel(volatile u16 *tiles,unsigned stride,unsigned x,unsigned y,u8 color) {
    unsigned word=((y/8)*stride+x/8)*32+(y%8)*4+(x%8)/2;
    unsigned shift=(x&1)*8;
    tiles[word]=(tiles[word]&~(255u<<shift))|((unsigned)color<<shift);
}
static void digit(volatile u16 *tiles,unsigned stride,unsigned x,unsigned y,const u8 *font,unsigned n) {
    const u8 *glyph=font+n*35;
    for(unsigned row=0;row<7;row++)for(unsigned col=0;col<5;col++){
        u8 c=glyph[5*row+col];
        if(c)pixel(tiles,stride,x+col,y+row,c);
    }
}
/* Each instrument is three tiles of icon and five tiles of numerals.
 * Compose in regular RAM so transparent glyph edges reveal the opaque
 * bronze plate. The DS accepts only 16/32-bit stores to background VRAM. */
static void instrument(u16 *map,unsigned field,unsigned icon,int amount,int low) {
    static int cached_amount[3]={-2,-2,-2};
    static unsigned cached_icon[3];
    unsigned dest=VALUE_TILE+field*FIELD_TILES;
    if(amount>999)amount=999;
    if(cached_icon[field]!=icon){
        cached_icon[field]=icon;
        patch(map,field*8,STATUS_ROW,3,4,icon);
        patch(map,field*8+3,STATUS_ROW,5,4,dest);
    }
    if(cached_amount[field]==amount)return;
    cached_amount[field]=amount;
    volatile u16 *tiles=bgGetGfxPtr(status_bg);
    u8 plate[FIELD_TILES*64] __attribute__((aligned(4)));
    memcpy(plate,(const void *)(tiles+(amount<0?STATUS_STANDBY:STATUS_WELL)*32),sizeof(plate));
    if(amount>=0){
        const u8 *font=amount<low?status_warning:status_large;
        unsigned digits=amount>=100?3:amount>=10?2:1;
        unsigned width=digits==3?12:16;
        unsigned left=(40-digits*width)/2;
        for(unsigned n=digits;n;n--,amount/=10){
            const u8 *glyph=font+(amount%10)*512;
            for(unsigned y=0;y<32;y++)for(unsigned dx=0;dx<width;dx++){
                unsigned sx=width==16?dx:(4*dx+2)/3;
                u8 c=glyph[16*y+sx];
                if(!c)continue;
                unsigned x=left+(n-1)*width+dx;
                plate[((y/8)*5+x/8)*64+(y%8)*8+x%8]=c;
            }
        }
    }
    memcpy((void *)(tiles+dest*32),plate,sizeof(plate));
}

static void reserve_panel(unsigned owned,int weapon,const unsigned ammo[2],unsigned capacity) {
    static int previous[5]={-1};
    int state[]={(int)owned,weapon,(int)ammo[0],(int)ammo[1],(int)capacity};
    if(!memcmp(previous,state,sizeof(state)))return;
    memcpy(previous,state,sizeof(state));
    volatile u16 *tiles=(volatile u16 *)bgGetGfxPtr(status_bg)+RACK_TILE*32;
    for(unsigned y=0;y<32;y++)for(unsigned x=0;x<64;x+=2){
        unsigned index=((y/8)*8+x/8)*32+(y%8)*4+(x%8)/2;
        tiles[index]=status_rack[y*64+x]|(status_rack[y*64+x+1]<<8);
    }
    for(unsigned slot=0;slot<2;slot++)if(owned&(1u<<slot)){
        unsigned x=3+6*slot;
        unsigned height=unreal_ammo_height(ammo[slot],slot?200:capacity);
        digit(tiles,8,x,4,weapon==(int)slot?status_white:status_tiny,slot+1);
        int show_low=ammo[slot] && ammo[slot]<10 && height<8;
        if(show_low)
            digit(tiles,8,x,16,status_red,ammo[slot]);
        if(height){
            const u8 *bar=status_bars+2*height*(height-1);
            for(unsigned y=0;y<height;y++)for(unsigned k=0;k<4;k++)
                pixel(tiles,8,x+k,(show_low?23:30)-height+y,bar[4*y+k]);
        }
    }
}
/* Two maps are resident simultaneously. Console font is counted separately. */
unsigned unreal_touch_vram(void) { return 2048+TOUCH_TILE_BYTES+(mag_art?TOUCH_MAG_BYTES:0); }
unsigned unreal_status_vram(void) { return STATUS_BYTES+2048+STATUS_WORK_BYTES+(mag_art?STATUS_MAG_BYTES:0); }
int unreal_mag_hud(int enabled) {
    const unsigned size=TOUCH_MAG_BYTES>STATUS_MAG_BYTES?TOUCH_MAG_BYTES:STATUS_MAG_BYTES;
    u8 *top=(u8 *)bgGetGfxPtr(status_bg)+STATUS_BYTES;
    u8 *sub=(u8 *)bgGetGfxPtr(background)+TILE_OFFSET*64+TOUCH_TILE_BYTES;
    if(!enabled){
        if(mag_art){dmaFillHalfWords(0,top,STATUS_MAG_BYTES);dmaFillHalfWords(0,sub,TOUCH_MAG_BYTES);}
        mag_art=0;return 1;
    }
    u8 *buf=malloc(size);
    if(!buf)return 0;
    if(read_art("nitro:/textures/mag-hud.bin",buf,STATUS_MAG_BYTES)){
        DC_FlushRange(buf,STATUS_MAG_BYTES);dmaCopy(buf,top,STATUS_MAG_BYTES);
        if(read_art("nitro:/textures/mag-touch.bin",buf,TOUCH_MAG_BYTES)){
            DC_FlushRange(buf,TOUCH_MAG_BYTES);dmaCopy(buf,sub,TOUCH_MAG_BYTES);mag_art=1;
        }
    }
    free(buf);return mag_art;
}
void unreal_status_draw(int health,int armor,int kevlar,int weapon,unsigned owned,
                        const unsigned ammo[2],unsigned pistol_capacity) {
    static int previous[10]={-1};
    int shape=health<=0?4:menu_settings.crosshair;
    if(previous[9]!=shape){
        // Reuse the four original reticle tiles without extra palette or VRAM.
        u8 sight[256] __attribute__((aligned(4)));
        memcpy(sight,original_sight,sizeof(sight));
        if(shape)for(int y=0;y<16;y++)for(int x=0;x<16;x++)
            sight[(y/8*2+x/8)*64+y%8*8+x%8]=sight_pixel(shape,x-8,y-8)?11:0;
        memcpy((u8 *)bgGetGfxPtr(status_bg)+STATUS_RETICLE*64,sight,sizeof(sight));
    }
    int state[]={health,armor,kevlar,weapon,(int)owned,(int)ammo[0],(int)ammo[1],
                 (int)pistol_capacity,mag_art,shape};
    if(!memcmp(previous,state,sizeof(state)))return;
    memcpy(previous,state,sizeof(state));
    u16 *map=bgGetMapPtr(status_bg);
    unsigned suit=armor>0?(kevlar?STATUS_KEVLAR:STATUS_ARMOR):STATUS_UNARMORED;
    instrument(map,0,suit,armor>0?armor:0,0);
    instrument(map,1,STATUS_HEALTH,health>0?health:0,25);
    int armed=weapon==0 || (weapon==1 && mag_art);
    instrument(map,2,armed?(weapon?STATUS_MAG_ICON:STATUS_DISP):STATUS_EMPTY,
               armed?(int)ammo[weapon]:-1,10);
    patch(map,24,STATUS_ROW,8,4,RACK_TILE);
    if(armed && shape!=4)patch(map,15,9,2,2,STATUS_RETICLE);
    else for(unsigned row=9;row<11;row++)map[row*32+15]=map[row*32+16]=0;
    reserve_panel(owned,weapon,ammo,pistol_capacity);
}
