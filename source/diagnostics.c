#include <nds.h>
#include "../prebuilt/intro75_sizes.h"
#include "diagnostics.h"
#include "sky_memory.h"
#include "horizon.h"
#include "vram_pool.h"
#ifdef HAVE_UNREAL_HUD
#include "unreal_hud.h"
#endif
Arm7Diagnostics arm7_diagnostics;
unsigned diagnostic_hw_polygons,diagnostic_hw_vertices,diagnostic_overflows,diagnostic_underflows;
static unsigned peak_polygons,peak_vertices,min_free,low_fps;
extern char __itcm_start[],__itcm_end[],__dtcm_start[],__sp_usr[];
void diagnostics_poll(void) {
    while(fifoCheckDatamsg(DIAG_FIFO)) {
        Arm7Diagnostics report;
        int length=fifoGetDatamsg(DIAG_FIFO,sizeof(report),(u8 *)&report);
        if(length==sizeof(report) && report.magic==DIAG_MAGIC)arm7_diagnostics=report;
    }
}
void diagnostics_geometry(void) {
    /* Drain geometry commands before reading RAM_COUNT, before SWAP_BUFFERS.
     * Only called at HUD cadence: these are accepted/clipped hardware counts,
     * not the CPU's source primitive totals. */
    while(GFX_STATUS&(1u<<27)) {}
    /* Read both halves atomically. DeSmuME returns zero for 16-bit reads
     * used by glGetInt(), but implements the documented 32-bit register. */
    unsigned counts=*(vu32 *)0x04000604;
    diagnostic_hw_polygons=counts&0xfff;diagnostic_hw_vertices=(counts>>16)&0x1fff;
    if(diagnostic_hw_polygons>peak_polygons)peak_polygons=diagnostic_hw_polygons;
    if(diagnostic_hw_vertices>peak_vertices)peak_vertices=diagnostic_hw_vertices;
    DC_FlushRange(&diagnostic_hw_polygons,sizeof(diagnostic_hw_polygons));
    DC_FlushRange(&diagnostic_hw_vertices,sizeof(diagnostic_hw_vertices));
    unsigned faults=GFX_CONTROL&(GL_POLY_OVERFLOW|GL_COLOR_UNDERFLOW);
    diagnostic_overflows+=!!(faults&GL_POLY_OVERFLOW);
    diagnostic_underflows+=!!(faults&GL_COLOR_UNDERFLOW);
    GFX_CONTROL|=GL_POLY_OVERFLOW|GL_COLOR_UNDERFLOW;
}

static unsigned sim10,vis10,draw10;
void diagnostics_reset(void) {
    peak_polygons=peak_vertices=low_fps=0;
    diagnostic_hw_polygons=diagnostic_hw_vertices=0;
    diagnostic_overflows=diagnostic_underflows=0;
    sim10=vis10=draw10=0;
    min_free=UINT32_MAX;
}
static unsigned phase10(unsigned ticks,unsigned frames) {
    /* Timer 0 uses the bus clock / 1024. Wall time includes waits. */
    return (unsigned)(((uint64_t)ticks*10240000+16756991ull*frames)/(33513982ull*frames));
}
void diagnostics_sample(DiagnosticSample *s) {
    if(s->frames){
        sim10=phase10(s->simulation,s->frames);
        vis10=phase10(s->visibility,s->frames);
        draw10=phase10(s->submission,s->frames);
        s->simulation=s->visibility=s->submission=s->frames=0;
    }
    if(s->free_ram<min_free)min_free=s->free_ram;
    if(s->fps10 && (!low_fps || s->fps10<low_fps))low_fps=s->fps10;
}

/* Write the sub BG0 tile map directly at the existing two Hz HUD cadence.
 * Avoid printf, ANSI decoding, and scrolling when column 31 is reached.
 * The palette is restored by the touch HUD on every inventory transition. */
enum { LABEL=8, VALUE, SECTION, WARN, DIM };
static const PrintConsole *panel;
static inline void glyph(unsigned row,unsigned col,unsigned ink,unsigned ch) {
    unsigned tile=panel->fontCharOffset+ch-panel->font.asciiOffset;
    panel->fontBgMap[row*32+col]=(uint16_t)(tile|(ink<<12));
}
static void text(unsigned row,unsigned col,unsigned ink,const char *label) {
    while(*label && col<32)glyph(row,col++,ink,(unsigned char)*label++);
}
static void field(unsigned row,unsigned end,unsigned width,unsigned n,unsigned decimal,unsigned ink) {
    /* End is exclusive. Never let a large fault counter overwrite a label. */
    unsigned limit=end-width;
    for(unsigned i=0;i<width;i++){
        unsigned ch=' ';
        if(decimal && i==1)ch='.';
        else if(n || !i || (decimal && i==2)){ch='0'+n%10;n/=10;}
        glyph(row,--end,ink,ch);
    }
    if(n)for(unsigned i=0;i<width;i++)glyph(row,limit+i,WARN,'+');
}
static void number(unsigned row,unsigned end,unsigned width,unsigned n) {
    field(row,end,width,n,0,VALUE);
}
/* Player coordinates match the recorder's signed Q16 map positions.
 * View angles match scene_axes, including any camera shake for this frame. */
static void signed_field(unsigned row,unsigned end,unsigned width,int value,unsigned decimal){
    unsigned magnitude=value<0?0u-(unsigned)value:(unsigned)value;
    field(row,end,width,magnitude,decimal,VALUE);
    if(value<0){
        unsigned digits=decimal?3:1;
        for(unsigned n=decimal?magnitude/100:magnitude/10;n;n/=10)digits++;
        if(digits<width)glyph(row,end-digits-1,VALUE,'-');
    }
}
void diagnostics_pose(const PrintConsole *console,const int32_t position[3],int yaw,int pitch){
    static const char *const headings[]={"-Z   ","+X -Z","+X   ","+X +Z","+Z   ","-X +Z","-X   ","-X -Z"};
    panel=console;
    for(unsigned i=0;i<3;i++){
        int64_t n=position[i];
        glyph(1,1+10*i,LABEL,'X'+i);
        signed_field(1,9+10*i,6,(int)((n+(n<0?-32768:32768))/65536),0);
    }
    unsigned turn=(unsigned)yaw&32767;
    unsigned degrees=(turn*3600+16384)>>15;
    int elevation=(pitch*3600+(pitch<0?-16384:16384))/32768;
    text(2,1,LABEL,"Yaw");
    field(2,10,5,degrees==3600?0:degrees,1,VALUE);
    text(2,11,SECTION,pitch>=8192?"UP   ":pitch<=-8192?"DOWN ":headings[((turn+2048)>>12)&7]);
    text(2,17,LABEL,"Pitch");
    signed_field(2,28,5,elevation,1);
    text(2,29,DIM,"deg");
}
static void faults(unsigned row,unsigned end,unsigned n) {
    field(row,end,4,n,0,n?WARN:VALUE);
}
static void rate(unsigned end,unsigned n) {
    if(n)field(0,end,4,n,1,n<270?WARN:VALUE);
    else text(0,end-4,DIM,"--.-");
}
static unsigned kib(unsigned n){return (n+512)/1024;}
static void geometry(unsigned row,const char *label,unsigned now,unsigned peak,unsigned max){
    text(row,1,LABEL,label);
    number(row,16,4,now);
    field(row,23,4,peak,0,peak*100>=max*95?WARN:VALUE);
    field(row,30,4,max,0,DIM);
}
#ifdef HAVE_UNREAL_HUD
/* The console uses 4bpp tiles. Store the tab immediately after the font,
 * before the map at 8 KiB. Inventory BG1 has its own unmodified tile map. */
enum { TAB_COLS=HUD_SLOT_WIDTH/8, TAB_ROWS=HUD_SLOT_HEIGHT/8, TAB_INK=13 };
static void inventory_tab(void) {
    static const char art[HUD_SLOT_HEIGHT][HUD_SLOT_WIDTH+1]={
        "00000000000000000000000000000000",
        "00333333333333333333333333333300",
        "03111111111111111111111111111210",
        "03111111111113333331111111111210",
        "03111111111113111131111111111210",
        "03111111133333333333333111111210",
        "03111111132222222222223111111210",
        "03111111132222244222223111111210",
        "03111111133333344333333111111210",
        "03111111132111222211123111111210",
        "03111111132111111111123111111210",
        "03111111133333333333333111111210",
        "03111111111111111111111111111210",
        "03111111111111111111111111111210",
        "03111144444114411441144114411210",
        "03111111411114441441144114411210",
        "03111111411114444441144114411210",
        "03111111411114414441144114411210",
        "03111111411114411441114444111210",
        "03111144444114411441111441111210",
        "03111111111111111111111111111210",
        "03111111111111111111111111111210",
        "00122222222222222222222222222100",
        "00000000000000000000000000000000"
    };
    unsigned start=panel->fontCharOffset+panel->font.numChars;
    if(start+TAB_COLS*TAB_ROWS>256){
        text(22,28,SECTION,"INV");
        return;
    }
    static int loaded;
    if(!loaded){
        for(unsigned y=0;y<HUD_SLOT_HEIGHT;y++)for(unsigned x=0;x<HUD_SLOT_WIDTH;x+=4){
            unsigned tile=start+y/8*TAB_COLS+x/8;
            unsigned word=0;
            for(unsigned k=0;k<4;k++)word|=(art[y][x+k]-'0')<<(4*k);
            panel->fontBgGfx[tile*16+y%8*2+x%8/4]=(uint16_t)word;
        }
        loaded=1;
    }
    BG_PALETTE_SUB[TAB_INK*16+1]=RGB15(2,6,7);
    BG_PALETTE_SUB[TAB_INK*16+2]=RGB15(5,14,14);
    BG_PALETTE_SUB[TAB_INK*16+3]=RGB15(10,28,25);
    BG_PALETTE_SUB[TAB_INK*16+4]=RGB15(31,28,17);
    for(unsigned y=0;y<TAB_ROWS;y++)for(unsigned x=0;x<TAB_COLS;x++)
        panel->fontBgMap[(HUD_TAB_Y/8+y)*32+HUD_TAB_X/8+x]=
            (uint16_t)((start+y*TAB_COLS+x)|(TAB_INK<<12));
}
#endif
void diagnostics_draw(const PrintConsole *console,const DiagnosticSample *s) {
    panel=console;
    const uint16_t colors[]={RGB15(20,23,26),RGB15(31,31,31),RGB15(10,28,25),
                             RGB15(31,19,6),RGB15(16,19,22)};
    for(unsigned i=0;i<sizeof(colors)/sizeof(colors[0]);i++)
        for(unsigned j=1;j<16;j++)BG_PALETTE_SUB[16*(LABEL+i)+j]=colors[i];
    int fly=s->flight_total!=0;
    if(fly){
        text(1,1,LABEL,"Path frame");number(1,16,4,s->flight_frame);
        glyph(1,16,DIM,'/');number(1,21,4,s->flight_total);
    }
    text(0,1,SECTION,fly?"FLYBY":s->nyleve?"NYLEVE":"VORTEX");
    rate(14,s->fps10);text(0,15,LABEL,"FPS");text(0,22,LABEL,"Low");rate(30,low_fps);

    text(3,1,SECTION,"ARM9");text(3,22,DIM,"ms/frame");
    if(fly){
        text(4,1,LABEL,"Camera + geometry");
    }else{
        text(4,1,LABEL,"Sim");field(4,9,4,sim10,1,VALUE);
        text(4,11,LABEL,"Vis");field(4,19,4,vis10,1,VALUE);
    }
    if(!fly)text(4,21,LABEL,"Draw");
    field(4,30,4,draw10,1,VALUE);
    text(5,1,LABEL,"RAM KiB");text(5,10,DIM,"Used   Free    Low");
    number(6,14,4,4096-s->free_ram/1024);number(6,21,4,s->free_ram/1024);
    number(6,28,4,min_free/1024);text(6,1,LABEL,"Main");
    uintptr_t sp;__asm__ volatile("mov %0, sp":"=r"(sp));
    unsigned stack=sp<=(uintptr_t)__sp_usr && sp>=(uintptr_t)__dtcm_start?
                   (unsigned)((uintptr_t)__sp_usr-sp):0;
    text(7,1,LABEL,"ITCM");number(7,11,5,(unsigned)(__itcm_end-__itcm_start));
    text(7,11,DIM,"B");text(7,14,LABEL,"DTCM stack");number(7,29,5,stack);text(7,29,DIM,"B");

    text(8,1,SECTION,"3D GPU");text(8,13,DIM,"Now   Peak    Max");
    geometry(9,"Polygons",diagnostic_hw_polygons,peak_polygons,2048);
    geometry(10,"Vertices",diagnostic_hw_vertices,peak_vertices,6144);
    if(fly){
        text(11,1,DIM,"Sampled before buffer swap");
    }else{
        text(11,1,LABEL,"Skip map");number(11,14,5,s->world_skips);
        text(11,16,LABEL,"Skip prop");number(11,30,5,s->prop_skips);
    }
    text(12,1,LABEL,"Overflow");faults(12,14,diagnostic_overflows);
    text(12,16,LABEL,"Underflow");faults(12,30,diagnostic_underflows);

    text(14,1,SECTION,"VRAM  656 KiB");text(14,22,DIM,"Used/Cap");
    if(fly){
        text(15,1,LABEL,"D 128/128 KiB   C");number(15,24,3,(STORM_TEXTURE_BYTES+SKY_TEXTURE_BYTES+CORONA_TEXTURE_BYTES+ACTOR_TEXTURE_BYTES+LOGO_BYTES+CASTLE_MIP_BYTES+HORIZON_BYTES)/1024);text(15,24,DIM,"/128 KiB");
        text(16,1,LABEL,"H  Stats tiles + map");number(16,25,2,kib(2048+console->font.numChars*32));
        text(16,25,DIM,"/32 KiB");
        text(17,1,LABEL,"E  Shared palettes");number(17,26,5,INTRO_PALETTE_BYTES+SKY_PALETTE_BYTES+WATER_PALETTE_BYTES+ACTOR_PALETTE_BYTES+FIRE_PALETTE_BYTES+FLARE_PALETTE_BYTES);text(17,27,DIM,"B");
    }else{
        text(15,1,LABEL,"Tex");number(15,10,3,kib(texture_vram_bytes));text(15,10,DIM,"/512");
        text(15,16,LABEL,"Pal");number(15,27,2,kib(palette_vram_bytes));
        text(15,27,DIM,(VRAM_G_CR&7)==3?"/96":"/80");
        for(unsigned i=0;i<4;i++){
            glyph(16,1+8*i,LABEL,'A'+i);number(16,6+8*i,3,kib(vram_texture_live[i]));
        }
        text(17,1,LABEL,"E");number(17,5,2,kib(vram_palette_live[0]));text(17,5,DIM,"/64");
        text(17,10,LABEL,"F");number(17,14,2,kib(vram_palette_live[1]));text(17,14,DIM,"/16");
        text(17,20,LABEL,"I");text(17,22,DIM,(VRAM_I_CR&128)?"16 on ":"16 off");
        unsigned g=kib(vram_palette_live[2]),h=2048+console->font.numChars*32;
    #ifdef HAVE_UNREAL_HUD
        if(s->hud){g=kib(unreal_status_vram());h+=unreal_touch_vram()+TAB_COLS*TAB_ROWS*32;}
    #endif
        text(18,1,LABEL,s->hud?"G HUD":"G Pal");number(18,11,2,g);text(18,11,DIM,"/16");
        text(18,16,LABEL,"H Sub");number(18,27,2,kib(h));text(18,27,DIM,"/32");
    
    }
    text(20,1,SECTION,"ARM7");text(20,7,LABEL,"WRAM");text(20,19,DIM,"KiB free");
    const Arm7Diagnostics *a=&arm7_diagnostics;
    if(a->magic==DIAG_MAGIC){
        number(20,15,2,a->wram_free/1024);glyph(20,15,DIM,'/');
        field(20,18,2,a->wram_total/1024,0,DIM);
        text(21,1,LABEL,"HW           ");number(21,6,2,a->audio_channels);text(21,6,DIM,"/16");
        text(21,14,LABEL,"Direct ");number(21,26,2,a->direct_voices);
        text(22,1,LABEL,"Mix");number(22,6,2,a->software_voices);text(22,6,DIM,"/16");
    }else text(21,1,WARN,"Waiting for ARM7          ");
    if(fly){
        text(23,1,DIM,"SELECT or tap");text(23,23,SECTION,"[MENU]");
        return;
    }
    text(22,14,LABEL,"SFX");number(22,25,4,kib(s->sfx_bytes));text(22,25,DIM,"K");
    text(23,1,LABEL,"Drop");faults(23,9,s->dropped);
    text(23,14,LABEL,"Fail");faults(23,26,s->load_errors);
#ifdef HAVE_UNREAL_HUD
    if(s->hud)inventory_tab();
#endif
}
