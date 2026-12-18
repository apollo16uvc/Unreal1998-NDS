#ifndef TRANSLATOR_H
#define TRANSLATOR_H
#include "pc_font_data.h"
#include "translator_data.h"
enum { TR_START=384, TR_SPARE=148*16, TR_LEFT=18, TR_RIGHT=240 };
static inline int tr_close_hit(int x,int y){
    return (unsigned)(x-168)<72 && (unsigned)(y-152)<24;
}
static void pc_console_font(PrintConsole *panel){
    for(int c=0;c<96;c++)for(int y=0;y<8;y++)for(int x=0;x<8;x+=4){
        unsigned word=0;
        for(int j=0;j<4;j++)if(pc_small[c][y]&(1u<<(x+j)))word|=15u<<(4*j);
        panel->fontBgGfx[c*16+2*y+x/4]=word;
    }
}
/* Temporarily borrow the hidden inventory tiles in bank H. Save the two
 * affected sub palettes as well, including when opening from diagnostics. */
enum { TR_BORROW=sizeof(tr_pixels)-TR_SPARE*sizeof(u16) };
_Static_assert(TR_BORROW<=600*32,"Keep Automag tiles free");
typedef struct { u16 tiles[TR_BORROW/2],palette[32]; } TrBackup;
static TrBackup *tr_saved;
static void translator_restore(PrintConsole *panel){
    if(!tr_saved)return;
    memcpy(panel->fontBgGfx+16*TR_START,tr_saved->tiles,TR_BORROW);
    memcpy(BG_PALETTE_SUB+224,tr_saved->palette,sizeof(tr_saved->palette));
    free(tr_saved);
    tr_saved=NULL;
}
static unsigned tr_code(unsigned char c){return c>=32 && c<127?c-32:'?'-32;}
static void tr_glyph(volatile u16 *dst,int x,int y,unsigned c){
    const u16 *glyph=tr_glyphs+18*c;
    for(int j=0;j<9;j++)for(int i=0;i<8;i++){
        unsigned ink=(glyph[2*j+i/4]>>(4*(i%4)))&15;
        if(!ink)continue;
        int u=x+i,v=y+j;
        if(u>=TR_RIGHT || (v>=144 && (v<160 || v>=168 || u<176)))continue;
        unsigned index=(tr_map[v/8*32+u/8]&1023)*16+(v%8)*2+(u%8)/4;
        int shift=(u%4)*4;
        dst[index]=(dst[index]&~(15u<<shift))|(ink<<shift);
    }
}
static int tr_text(volatile u16 *dst,const char *s,int x,int y,int step){
    while(*s){
        while(*s && (unsigned char)*s<=32)s++;
        const char *end=s;
        int width=0;
        while((unsigned char)*end>32)width+=tr_width[tr_code(*end++)];
        if(x>TR_LEFT && x+width>TR_RIGHT){x=TR_LEFT;y+=step;}
        while(s<end){
            unsigned c=tr_code(*s++);
            if(x+tr_width[c]>TR_RIGHT){x=TR_LEFT;y+=step;}
            if(dst)tr_glyph(dst,x,y,c);
            x+=tr_width[c];
        }
        x+=tr_width[0];
    }
    return y+step;
}
static int tr_body(volatile u16 *dst,const char *message,const char *hint,int step){
    int y=tr_text(dst,message,TR_LEFT,24,step);
    if(*hint){
        y+=12;
        tr_text(dst,"Hint:",TR_LEFT,y,step);
        y=tr_text(dst,hint,TR_LEFT+40,y,step);
    }
    return y;
}
static void translator_draw(PrintConsole *panel,const char *message,const char *hint){
    u16 *dst=panel->fontBgGfx;
    if(!tr_saved){
        tr_saved=malloc(sizeof(*tr_saved));
        if(!tr_saved){printf("%.480s\n[Close]",message);return;}
        memcpy(tr_saved->tiles,dst+16*TR_START,TR_BORROW);
        memcpy(tr_saved->palette,BG_PALETTE_SUB+224,sizeof(tr_saved->palette));
    }
    memcpy(dst+108*16,tr_pixels,TR_SPARE*sizeof(u16));
    memcpy(dst+16*TR_START,tr_pixels+TR_SPARE,TR_BORROW);
    memcpy(BG_PALETTE_SUB+224,tr_metal,sizeof(tr_metal));
    memcpy(BG_PALETTE_SUB+240,tr_glass,sizeof(tr_glass));
    if(!*message && !*hint)message="No messages received.";
    int step=11;
    while(step>8 && tr_body(NULL,message,hint,step)>144)step--;
    tr_body(dst,message,hint,step);
    tr_text(dst,"[Close]",181,160,9);
    memcpy(panel->fontBgMap,tr_map,sizeof(tr_map));
}
#endif
