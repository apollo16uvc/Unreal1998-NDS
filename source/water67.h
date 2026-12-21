#ifndef WATER67_H
#define WATER67_H
enum { WATER_SLOT=1, WATER_PAL=SKY_PAL+SKY_PALETTE_BYTES/16 };
typedef struct {
    u16 palette[8];
    u8 frame[32][4096];
} WaterArt;
_Static_assert(sizeof(WaterArt)==131088,"water pack mismatch");

// The existing 64x64 slot is shared by every water triangle. Update once
// per camera tick, independent of the lifetime of the queued display lists.
static void water_tick(const WaterArt *art,unsigned elapsed,u16 *tex,u8 bank,
                       u16 *pal,u8 palette_bank,int previous,int level){
    vramSetBankD(VRAM_D_LCD);
    upload(art->frame[(elapsed/2)&31],tex+WATER_SLOT*2048,4096);
    VRAM_D_CR=bank;
    if(previous!=level){
        // The ARM9 stack is in DTCM and cannot be a DMA source.
        // Write the eight colours directly while E is CPU accessible.
        vramSetBankE(VRAM_E_LCD);
        volatile u16 *ramp=pal+(WATER_PAL-INTRO_PAL)*8;
        for(unsigned i=0;i<8;i++){
            int c=art->palette[i],r=c&31,g=(c>>5)&31,b=(c>>10)&31;
            ramp[i]=RGB15(r+level*(31-r)/36,g+level*(31-g)/27,b+level*(31-b)/20);
        }

        VRAM_E_CR=palette_bank;
    }
}
#endif
