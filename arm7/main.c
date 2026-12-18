// SPDX-License-Identifier: Zlib
// SPDX-FileNotice: Modified from the original version by the BlocksDS project.
//
// Copyright (C) 2005 Michael Noland (joat)
// Copyright (C) 2005 Jason Rogers (Dovoto)
// Copyright (C) 2005-2015 Dave Murphy (WinterMute)
// Copyright (C) 2023 Antonio Niño Díaz

// BlocksDS default ARM7 core, modified for Unreal DS memory/audio telemetry.
// Upstream: https://github.com/blocksds/sdk/tree/master/sys/arm7/main_core

#include <nds.h>
#include <malloc.h>
#include "diagnostics.h"
extern char __iwram_start[],__iwram_top[],__end__[],__sp_usr[];
#ifdef USE_MAXMOD
/* Pinned BlocksDS Maxmod DS mixer ABI. Each 16-byte channel starts with
 * a 24-bit sample pointer. Its presence is Maxmod's active-voice test.
 * Resolve by linker symbol so a change of ARM7 code size is harmless. */
extern const volatile uint32_t mm_mix_channels[32][4];
#endif
static unsigned diag_frames;
static Arm7Diagnostics report;
static void send_diagnostics(void) {
    if(++diag_frames%30)return;
    struct mallinfo m=mallinfo();
    uintptr_t end=(uintptr_t)getHeapEnd(),limit=(uintptr_t)getHeapLimit();
    /* Keep a 4 KiB user-stack budget out of the free-space estimate. */
    uintptr_t safe_limit=(uintptr_t)__sp_usr-4096;
    if(limit>safe_limit)limit=safe_limit;
    report.magic=DIAG_MAGIC;report.sequence++;
    report.wram_total=(unsigned)(__iwram_top-__iwram_start);
    report.wram_free=(limit>end?(unsigned)(limit-end):0)+(unsigned)m.fordblks;
    report.wram_used=report.wram_total-report.wram_free;
    report.static_bytes=(unsigned)(__end__-__iwram_start);
    report.heap_live=(unsigned)m.uordblks;report.audio_channels=0;
    for(unsigned i=0;i<16;i++)report.audio_channels+=!!(SCHANNEL_CR(i)&SCHANNEL_ENABLE);
#ifdef USE_MAXMOD
    unsigned direct=0,software=0;
    for(unsigned i=0;i<32;i++) {
        if(!(mm_mix_channels[i][0]&0xffffffu))continue;
        if(i>=16)software++;
        else if(i!=6 && i!=7)direct++; /* Mode C stereo outputs */
    }
    report.direct_voices=direct;
    report.software_voices=software;
#endif
    fifoSendDatamsg(DIAG_FIFO,sizeof(report),(u8 *)&report);
}


#if defined(USE_MAXMOD) && defined(USE_LIBXM7)
#error "Only one audio library can be used"
#endif

#if defined(USE_DSWIFI)
#include <dswifi7.h>
#endif

#if defined(USE_MAXMOD)
#include <maxmod7.h>
#endif

#if defined(USE_LIBXM7)
#include <libxm7.h>

// Assign FIFO_USER_07 channel to LibXM7
#define FIFO_LIBXM7 FIFO_USER_07

void XM7_Value32Handler(u32 command, void *userdata)
{
    (void)userdata;

    XM7_ModuleManager_Type *module = (XM7_ModuleManager_Type *)command;

    if (module == NULL)
        XM7_StopModule();
    else
        XM7_PlayModule(module);
}
#endif

volatile bool exit_loop = false;

void power_button_callback(void)
{
    exit_loop = true;
}

void vblank_handler(void)
{
    inputGetAndSend();
}

int main(void)
{
#if defined(DEBUG_LIBS)
    // The ARM9 exception handler can trap data aborts and undefined instruction
    // exceptions. However, the ARM7 handler can only trap undefined
    // instructions. When an exception happens, a message is sent to the ARM9 to
    // display the crash information.
    defaultExceptionHandler();
#endif

    // Initialize sound hardware
    // Required for some functions within libnds
    enableSound();

    // Read user information from the firmware (name, birthday, etc)
    readUserSettings();

    // Stop LED blinking
    ledBlink(0);

    // Using the calibration values read from the firmware with
    // readUserSettings(), calculate some internal values to convert raw
    // coordinates into screen coordinates.
    touchInit();

    irqInit();
    fifoInit();

#if defined(USE_DSWIFI)
    installWifiFIFO();
#endif

    // Required for some functions within libnds
    installSoundFIFO();

    installSystemFIFO(); // Sleep mode, storage, firmware...
    if (isDSiMode())
        installCameraFIFO();

#if defined(USE_MAXMOD)
    // Initialize Maxmod. It uses timer 0 internally.
    mmInstall(FIFO_MAXMOD);
#endif

#if defined(USE_LIBXM7)
    // Initialize LibXM7. It uses timer 0 internally.
    XM7_Initialize();
    // Setup the FIFO handler for LibXM7
    fifoSetValue32Handler(FIFO_LIBXM7, XM7_Value32Handler, 0);
#endif

    // This sets a callback that is called when the power button in a DSi
    // console is pressed. It has no effect in a DS.
    setPowerButtonCB(power_button_callback);

    // Read current date from the RTC and setup an interrupt to update the time
    // regularly. The interrupt simply adds one second every time, it doesn't
    // read the date. Reading the RTC is very slow, so it's a bad idea to do it
    // frequently.
    initClockIRQTimer(LIBNDS_DEFAULT_TIMER_RTC);

    // Now that the FIFO is setup we can start sending input data to the ARM9.
    irqSet(IRQ_VBLANK, vblank_handler);
    irqEnable(IRQ_VBLANK);

    while (!exit_loop)
    {
        const uint16_t key_mask = KEY_SELECT | KEY_START | KEY_L | KEY_R;
        uint16_t keys_pressed = ~REG_KEYINPUT;

        if ((keys_pressed & key_mask) == key_mask)
            exit_loop = true;

        swiWaitForVBlank();
        send_diagnostics();
    }

    return 0;
}

