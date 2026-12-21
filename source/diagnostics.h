#ifndef DS_DIAGNOSTICS_H
#define DS_DIAGNOSTICS_H
#include <stdint.h>
#define DIAG_FIFO FIFO_USER_01
#define DIAG_MAGIC 0x44535432u
/* Versioned FIFO copy, never an ARM9 pointer into ARM7 private memory. */
typedef struct {
    uint32_t magic, sequence, wram_total, wram_used, wram_free;
    uint32_t static_bytes, heap_live, audio_channels;
    uint32_t direct_voices, software_voices;
} Arm7Diagnostics;
#ifdef ARM9
typedef struct {
    unsigned simulation,visibility,submission,frames;
    unsigned free_ram,world_skips,prop_skips;
    unsigned sfx_bytes,load_errors,dropped;
    unsigned fps10;
    int nyleve,hud;
    unsigned flight_frame,flight_total;
} DiagnosticSample;
void diagnostics_reset(void);
void diagnostics_sample(DiagnosticSample *s);
extern Arm7Diagnostics arm7_diagnostics;
void diagnostics_poll(void);
void diagnostics_geometry(void);
void diagnostics_pose(const PrintConsole *console,const int32_t position[3],int yaw,int pitch);
void diagnostics_draw(const PrintConsole *console,const DiagnosticSample *s);
extern unsigned diagnostic_hw_polygons,diagnostic_hw_vertices,diagnostic_overflows,diagnostic_underflows;
#endif
#endif
