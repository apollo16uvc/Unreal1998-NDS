#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <malloc.h>
#include <string.h>
#include <strings.h>
#if defined(HAVE_CAMPAIGN) && defined(HAVE_UNREAL_HUD) && !defined(RENDER_BENCHMARK)
#define HAVE_GAME_MENU
#include "game_menu.h"
#include "save_game.h"
#endif
#include "world.h"
#include "package.h"
#include "scene.h"
#include "combat.h"
#include "dispersion.h"
#include "asset_config.h"
#include "render_options.h"
#include "render_policy.h"
#include "submit_math.h"
#include "diagnostics.h"
#include "vram_pool.h"
#define RENDER_HOT ITCM_CODE __attribute__((target("arm"),noinline))
#define glBindTexture vram_pool_bind
#define glDeleteTextures vram_pool_delete
static void texture_banks_init(void) {
    vramSetBankA(VRAM_A_TEXTURE_SLOT0);
    vramSetBankB(VRAM_B_TEXTURE_SLOT1);
    vramSetBankC(VRAM_C_TEXTURE_SLOT2);
    vramSetBankD(VRAM_D_TEXTURE_SLOT3);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    vramSetBankF(VRAM_F_TEX_PALETTE_SLOT4);
#ifdef HAVE_UNREAL_HUD
    vramSetBankG(VRAM_G_MAIN_BG);
#else
    vramSetBankG(VRAM_G_TEX_PALETTE_SLOT5);
#endif
}
/* Resident allocation payloads. Shared palette assignments do not allocate. */
static unsigned map_texture_bytes,map_palette_bytes;
static unsigned ram_used_bytes,ram_free_bytes;
/* Kept for read-only emulator telemetry, distinct from sampled GPU counters. */
static volatile unsigned total_scene_polygons,total_scene_vertices,total_scene_omissions;
static unsigned weapon_polygons,weapon_vertices;

static int __attribute__((unused)) tracked_texture(GL_TEXTURE_TYPE_ENUM format,int width,int height,int params,const void *pixels,const void *palette) {
    return vram_pool_texture(format,width,height,params,pixels,palette);
}
static int __attribute__((unused)) tracked_palette(int colors,const void *palette) {
    return vram_pool_palette(colors,palette);
}
static void __attribute__((unused)) memory_stats(void) {
    struct mallinfo info=mallinfo();
    uintptr_t end=(uintptr_t)getHeapEnd(),limit=(uintptr_t)getHeapLimit();
    unsigned unclaimed=limit>end ? (unsigned)(limit-end) : 0;
    ram_free_bytes=unclaimed+(unsigned)info.fordblks;
    const unsigned total=4*1024*1024;
    if(ram_free_bytes>total)ram_free_bytes=total;
    ram_used_bytes=total-ram_free_bytes;
}
static volatile unsigned vblank_counter;
#ifdef HAVE_BSP
static SceneCamera retail_camera;
#endif
#ifdef HAVE_CAMPAIGN
#include <filesystem.h>
#include "map_file.h"
#include "visibility_grid.h"
#include "vortex_fog.h"
#include "atmosphere.h"
#include "horizon.h"
static int horizon_texture;
static VisibilityGrid grid;
#include "campaign.h"
#include "object_lighting.h"
#include "mesh_lighting.h"
static FlashLighting flashes;
static ModelProbe view_light;
static MoverProbe *mover_lights;
#ifdef HAVE_DEBRIS
static GibProbe gib_lights[32];
#endif
static WorldLighting lighting;
#ifdef HAVE_UNREAL_HUD
#include "unreal_hud.h"
static int hud_ready,console_open;
#endif
static Player campaign_player;
static Campaign campaign;
static unsigned last_campaign_render;
static unsigned bob_phase;
static int weapon_bob_x,weapon_bob_y;
static void tick_weapon_bob(void) {
#ifdef HAVE_GAME_MENU
    if(!menu_settings.bob){weapon_bob_x=weapon_bob_y=0;return;}
#endif
    const Player *p=&campaign_player;
    if(retail_camera.paused || !p->scale)return;
    if(!p->grounded || p->health<=0){weapon_bob_x=weapon_bob_x*7/8;weapon_bob_y=weapon_bob_y*7/8;return;}
    int vx=p->velocity[0]*60/p->scale,vz=p->velocity[2]*60/p->scale;
    unsigned speed=(vx || vz)?sqrt32(vx*vx+vz*vz):0;
    if(speed>400)speed=400;
    /* PlayerWalking advances BobTime at 0.2 while stationary, rising to 1
     * at GroundSpeed. Scale displacement for the DS viewmodel projection. */
    bob_phase+=(speed<10 ? 104 : 156+365*speed/400);
    weapon_bob_x=sinLerp(bob_phase)*(int)speed/2400;
    weapon_bob_y=sinLerp(bob_phase*2)*(speed<10?30:(int)speed)/1200;
}
static MapFile loaded_map;
static Scene bsp_scene;
static int current_map;
static unsigned scene_generation;
static VortexFog vortex_fog;
enum { FOG_DAY=3, FOG_WATER, FOG_SHIP, FOG_CAVE };
static unsigned fog_zone,fog_density;
static Atmosphere valley;
static int fog_range=-1;
static DuctColor duct_color;
static unsigned inside_shaft,duct_entry;
static void set_fog(unsigned mode,unsigned density) {
    static unsigned old_inside,old_rgb;
    int outdoor=mode==FOG_DAY || mode==FOG_CAVE || mode==FOG_WATER;
    unsigned rgb=outdoor?valley.rgb:RGB15(duct_color.r,duct_color.g,duct_color.b);
#ifdef HAVE_GAME_MENU
    int range=menu_settings.distance;
#else
    int range=RANGE_FAR;
#endif
    int ramp_changed=fog_zone!=mode || fog_density!=density || old_inside!=inside_shaft || fog_range!=range;
    fog_range=range;
    /* Blend exposed clear pixels at the ship cutoff into the same
     * haze as the last wall. Leave the outdoor sky independently lit. */
    if(ramp_changed)glClearFogEnable(inside_shaft || mode==FOG_SHIP || mode==FOG_BROWN || outdoor);
    old_inside=inside_shaft;
    if(!ramp_changed && old_rgb==rgb)return;
    old_rgb=rgb;
    fog_zone=mode;fog_density=density;
    if(!mode){valley.valid=0;glDisable(GL_FOG);return;}
    if(mode==FOG_SHAFT)glFogColor(duct_color.r,duct_color.g,duct_color.b,31);
    else if(outdoor)glFogColor(rgb&31,(rgb>>5)&31,rgb>>10,31);
    else if(mode==FOG_SHIP || mode==FOG_BROWN){
        unsigned d=mode==FOG_BROWN?density:0;
        glFogColor(5+12*d/CORRIDOR_DENSITY,7+6*d/CORRIDOR_DENSITY,9+d/CORRIDOR_DENSITY,31);
    }
    if(!ramp_changed)return;
    if(outdoor || mode==FOG_SHIP || mode==FOG_BROWN){
        unsigned near_z=bsp_scene.near_clip;
        unsigned horizon=range==RANGE_UNLIMITED?loaded_map.scene.far_clip:bsp_scene.far_clip;
        unsigned bias=4*(8192*near_z/(bsp_scene.far_clip-near_z));
        unsigned shift=outdoor?valley_shift(valley.wet,range):range_shift(range);
        unsigned step=1024u>>shift;
        glFogShift(shift);
        glFogOffset(32768-32*step);
        for(unsigned i=0;i<32;i++){
            unsigned haze=range_density(range,near_z,horizon,bias,step,i);
            if(outdoor && valley.wet)
                haze=air_mix(haze,water_density(near_z,bias,step,i),valley.wet,DIVE_TICKS);
            /* Anchor the local corridor haze in world space even if
             * the player changes the distance preset. */
            unsigned local=0;
            if(mode==FOG_BROWN && i){
                unsigned d=(31-i)*step+bias;
                unsigned t=d>=512?0:512-d;
                local=density*t*t/(512*512);
            }
            glFogDensity(i,local+(127-local)*haze/127);
        }
        glEnable(GL_FOG);
        return;
    }
    /* Expand the ramp towards the eye inside the shaft only. Preserve
     * the far-only view through its entrances and the corridor ramp. */
    glFogShift(inside_shaft?3:5);
    glFogOffset(inside_shaft?28672:31744);
    for(unsigned i=0;i<32;i++){
        unsigned far=i>18?i-18:0;
        unsigned near_step=i>11?i-11:0;
        glFogDensity(i,inside_shaft?density*near_step*near_step/400:
                     density*far*far/169);
    }
    glEnable(GL_FOG);
}
/* The PC light is additive. On DS a single post-blend fog colour
 * otherwise turns the white core green. Use the strongest nearby parent
 * in this zone so a chain cannot blow out the whole duct. */
static unsigned duct_exposure(const int32_t eye[3],const int32_t f[3]){
    unsigned peak=0;
    for(unsigned i=0;i<flashes.count;i++){
        const Flash *l=flashes.lights+i;
        if(l->zone!=VORTEX_SHAFT || l->radius!=FLASH_RADIUS || l->moving)continue;
        int dot=0,dist=0;
        for(int k=0;k<3;k++){
            int d=l->p[k]-eye[k];
            dot+=d*f[k];dist+=abs(d);
        }
        if(dist>=2400 || dot<0)continue;
        unsigned level=(l->rgb[0]+l->rgb[1]+l->rgb[2])*lens_gain(2400-dist,1400)/256;
        if(level>peak)peak=level;
    }
    return peak;
}
static void zone_fog(uint64_t visible) {
    inside_shaft=0;
    if(current_map){
        unsigned z=campaign_zone(&loaded_map.scene,retail_camera.position);
        int wet=z<64 && ((campaign.water_zones>>z)&1);
        int day=z==1 || z==15;
        air_update(&valley,vblank_counter,day,wet);
        set_fog(wet?FOG_WATER:day?FOG_DAY:FOG_CAVE,valley.wet);
        return;
    }
    const int32_t *p=retail_camera.position;
    unsigned zone=campaign_zone(&loaded_map.scene,p);
    unsigned brown=corridor_density(&vortex_fog,zone,p);
    if(brown)set_fog(FOG_BROWN,brown);
    else if(shaft_in_view(&vortex_fog,zone,visible)){
        int32_t f[3],r[3],u[3];
        scene_axes(&retail_camera,f,r,u);
        inside_shaft=zone==VORTEX_SHAFT;
        duct_color=duct_volume(campaign.ticks,p,f);
        /* Walk from the neutral access tunnel into the first volume.
         * Fade across the 1530 units between the portal and Light96. */
        int distance=-p[0]-2872;
        duct_entry=!inside_shaft?16:p[2]>0 || distance<=0?0:distance>=1530?16:(unsigned)distance/96;
        if(inside_shaft)duct_color=duct_near(duct_color,campaign.ticks,p,16-duct_entry);
        unsigned density=108-((108-SHAFT_DENSITY)*duct_entry+8)/16;
        if(inside_shaft){
            unsigned flash=duct_exposure(p,f);
            duct_color.r+=(31-duct_color.r)*flash/96;
            duct_color.g+=(31-duct_color.g)*flash/128;
            duct_color.b+=(31-duct_color.b)*flash/192;
            density-=flash;
        }
        set_fog(FOG_SHAFT,density);
    }
    else set_fog(FOG_SHIP,0);
}
static inline unsigned object_fog(const int32_t p[3]) {
    if(fog_zone==FOG_SHAFT)
        return campaign_zone(&loaded_map.scene,p)==VORTEX_SHAFT?POLY_FOG:0;
    return fog_zone>=FOG_BROWN?POLY_FOG:0;
}
/* Frontend-only paused renderer probe. Separate cache lines prevent ARM9
 * write-back cache from hiding camera requests or exposing partial counters. */
static volatile struct {int request[8];unsigned result[
#ifdef RENDER_BENCHMARK
64
#else
32
#endif
];} renderer_probe __attribute__((aligned(32)));
static void projection(int retail);
#endif

unsigned menu_clock(void){return vblank_counter;}
#ifdef HAVE_CAMPAIGN
/* Free-running ARM9 timer ticks (33.5 MHz / 1024), for emulator profiling. */
static volatile unsigned profile_physics,profile_visibility,profile_submission;
static unsigned timer_elapsed(unsigned start) { return ((unsigned)TIMER_DATA(0)-start)&65535; }
#endif
#ifdef HAVE_PROCEDURAL_TEXTURES
static void ny_animate(void);
static void vx_tick(void);
#endif
static void on_vblank(void) {
#ifdef HAVE_PROCEDURAL_TEXTURES
    ny_animate();vx_tick();
#endif
    vblank_counter++;
#ifdef HAVE_GAME_MENU
    loading_tick();
#endif
}
static unsigned fps_start,fps_frames,fps;
#ifdef HAVE_CAMPAIGN
#include "translator.h"
static PrintConsole *bottom;
PrintConsole *menu_console(void){return bottom;}
unsigned menu_free_ram(void){memory_stats();return ram_free_bytes;}
static DiagnosticSample sample;
#endif
static void reset_fps(void) {
    fps_start=vblank_counter; fps_frames=0; fps=0;
#ifdef HAVE_CAMPAIGN
    sample=(DiagnosticSample){0};
    diagnostics_reset();
#endif
}
#ifdef HAVE_AUDIO
#include <maxmod9.h>
#include "soundbank.h"
#ifndef HAVE_CAMPAIGN
#include "soundbank_bin.h"
#endif
#include "music_fade.h"
#ifdef HAVE_GAME_MENU
#define music_muted menu_settings.muted
#else
static int music_muted;
#endif
static MusicFade music_fade;

static void apply_music(int section,int paused) {
    static int applied=-1;
    int volume=music_muted || paused ? 0 : (int)music_fade.level;
#ifdef HAVE_GAME_MENU
    volume=volume*menu_settings.music/8;
#endif
    if(section==MUSIC_SILENCE)mmStop();
    else if(section!=MUSIC_WAIT) {
        /* Maxmod's seek alone leaves the old section's sustained notes alive.
         * Restart the resident module to clear them without touching effects. */
#ifdef HAVE_CAMPAIGN
        mmStart(current_map ? MOD_DUSK : MOD_VORTEX,MM_PLAY_LOOP);
#else
        mmStart(MOD_VORTEX,MM_PLAY_LOOP);
#endif
        if(section)mmSetPosition((unsigned)section);
    }
    if(volume!=applied || section!=MUSIC_WAIT) {
        mmSetModuleVolume((mm_word)volume);
        applied=volume;
    }
}

static void start_map_music(void) {
    music_reset(&music_fade,vblank_counter);
    apply_music(0,0);
}

static void sync_music_volume(int paused) {
    static int was_paused;
    if(paused && !was_paused)mmEffectCancelAll();
    int section=music_advance(&music_fade,vblank_counter,paused || was_paused);
    was_paused=paused;
    apply_music(section,paused);
}
#ifdef HAVE_ACTOR_AUDIO
#include "sfx8/actor_sound_ids.h"
#include "ambient.h"
typedef struct {unsigned sample,until,actor;mm_sfxhand handle;int loop;} ActorVoice;
static ActorVoice actor_voices[24];
static unsigned ambient_last_audible[24],audio_ambient_handoffs;
static unsigned audio_pinned_sample;
enum { AUDIO_CACHE_TARGET=768*1024 };
static unsigned audio_requests,audio_started,audio_cache_rejects,audio_ambient_rejects,audio_handle_rejects,audio_ambient_evictions;
typedef struct {unsigned actor,sample,due,expires;} PendingAudio;
static PendingAudio audio_pending[16];
static unsigned audio_pending_count,audio_expired,audio_retries,audio_focus_until,audio_inaudible;
static unsigned audio_landings,audio_pain,audio_deaths,audio_ambient_active;
static unsigned sound_cache[16],sound_age[16],audio_clock,sound_cache_bytes;
static int position_volume(const int32_t point[3],int radius,int volume,int *pan) {
    int64_t d=0;int32_t difference[3],f[3],r[3],u[3];
    for(int j=0;j<3;j++){difference[j]=point[j]-retail_camera.position[j];d+=(int64_t)difference[j]*difference[j];}
    if (radius<=0) return 0;
    if(d>=(int64_t)radius*radius)return 0;
    int distance=(int)sqrt64((uint64_t)d);scene_axes(&retail_camera,f,r,u);
    int side=0;for(int j=0;j<3;j++)side+=r[j]*difference[j]/4096;
    *pan=128+(distance ? side*96/distance : 0);if(*pan<0)*pan=0;if(*pan>255)*pan=255;
    return volume*(radius-distance)/radius;
}
static int actor_volume(unsigned actor,int *pan,int ambient) {
    const ActorDef *a=&loaded_map.actors[actor];
    int dynamic=a->type==ACTOR_DYNAMIC_SOUND;
    int radius=ambient || dynamic?a->data[15]:(int)((int64_t)loaded_map.unit_scale_q16*1600/65536);
    int volume=ambient?a->data[13]:dynamic?a->data[13]*2:255;
    if(ambient && !current_map){
        /* Retail export IDs distinguish the three alarms from the fans
         * and the three individually pitched duct emitters. */
        switch(a->export_index){
        case 6:case 29:case 39:volume=volume*3/8;radius=radius*3/4;break;
        case 4883:case 4884:case 6646:volume=volume*3/5;break;
        case 5296:case 5402:volume=volume*5/4;break;
        }
    }
    return position_volume(campaign.states[actor].position,radius,volume>255?255:volume,pan);
}
/* DS capture feeds hardware channels 1 and 3. Mode C streams use 6 and
 * 7. Buffers live in cache-line isolated main RAM, never ARM9 DTCM.
 * Downmix the authored six taps to two early reflections per zone. */
static uint32_t room_delay[2][512] __attribute__((aligned(32)));
static unsigned reverb_zone;
static void zone_reverb(unsigned zone){
#ifdef HAVE_GAME_MENU
    if(!menu_settings.reverb)zone=0;
#endif
    /* NyLeve bReverbZone regions. Small spaces reuse the short delay. */
    if(current_map)zone=(zone==2 || zone==3 || zone==4 || zone==7)?13:
        (zone==1 || zone==15 || zone==18 || zone==20)?8:0;
    else if(zone!=8 && zone!=13)zone=0;
    if(reverb_zone==zone)return;
    if(reverb_zone){mmReverbStop(MMRC_BOTH);mmReverbDisable();}
    reverb_zone=zone;
    if(!zone)return;
    memset(room_delay,0,sizeof(room_delay));
    DC_FlushRange(room_delay,sizeof(room_delay));
    mmReverbEnable();
    mm_reverb_cfg cfg={0};
    cfg.flags=MMRF_MEMORY|MMRF_DELAY|MMRF_FEEDBACK|MMRF_PANNING|MMRF_DRYLEFT|
              MMRF_DRYRIGHT|MMRF_RATE|MMRF_16BITLEFT|MMRF_16BITRIGHT|MMRF_INVERSEPAN|MMRF_BOTH;
    cfg.memory=room_delay[0];
    cfg.delay=mmReverbBufferSize(16,8192,zone==13?50:80);
    cfg.feedback=zone==13?320:224;
    cfg.panning=12;cfg.rate=16777216/8192;
    mmReverbConfigure(&cfg);
    cfg.flags=MMRF_MEMORY|MMRF_DELAY|MMRF_RIGHT;
    cfg.memory=room_delay[1];cfg.delay=mmReverbBufferSize(16,8192,zone==13?75:120);
    mmReverbConfigure(&cfg);mmReverbStart(MMRC_BOTH);
}
/* AmbientSound is attached to the moving source. Share one voice per
 * loop, handing it to the loudest live emitter without restarting it. */
static unsigned audio_load_errors;
static mm_sfxhand brute_loop[2],buzz_loop;
static void brute_ambient(void){
    static unsigned loaded;
    for(unsigned fly=0;fly<2;fly++){
        int level=0,pan=128;
        unsigned count=fly?6:campaign.listener_count;
        int radius=(fly?375:800)*loaded_map.unit_scale_q16/65536;
        for(unsigned j=0;j<count;j++){
            int32_t at[3];int side;
            if(fly){
                const CampaignProjectile *shot=campaign.projectiles+6+j;
                if(!shot->life || !(shot->charged&NY_ROCKET))continue;
                for(int k=0;k<3;k++)at[k]=shot->position[k]/65536;
            }else{
                unsigned i=campaign.listeners[j];
                const ActorState *s=campaign.states+i;
                if(loaded_map.actors[i].type!=ACTOR_BRUTE || !s->enabled || s->used || s->health<=0)continue;
                memcpy(at,s->position,sizeof(at));
            }
            int volume=position_volume(at,radius,fly?255:128,&side);
            if(volume>level){level=volume;pan=side;}
        }
        if(!level){
            if(brute_loop[fly])mmEffectCancel(brute_loop[fly]);
            brute_loop[fly]=0;
        }else if(!brute_loop[fly]){
            unsigned id=fly?SFX_BR_FLY:SFX_BR_HUM;
            if(!(loaded&(1u<<fly))){
                if(mmLoadEffect(id)){audio_load_errors++;continue;}
                loaded|=1u<<fly;
            }
            mm_sound_effect e={.id=id,.rate=fly?73*16:1024,.volume=level,.panning=pan};
            brute_loop[fly]=mmEffectEx(&e);
        }else{
            mmEffectVolume(brute_loop[fly],level);
            mmEffectPanning(brute_loop[fly],pan);
        }
    }
}
/* Share a single loop among the loudest live flies. PC SoundRadius 7
 * is 25*(7+1) world units. The controller itself is silent. */
static void fly_ambient(void){
    static int loaded;
    int volume=0,pan=128;
    int radius=200*loaded_map.unit_scale_q16/65536;
    for(unsigned j=0;j<campaign.flock_count;j++){
        const ActorState *s=campaign.states+loaded_map.actor_count+j;
        if(!s->enabled || s->used || loaded_map.actors[s->last_sound].type!=ACTOR_SWARM)continue;
        int side;
        int gain=position_volume(s->position,radius,64,&side);
        if(gain>volume){volume=gain;pan=side;}
    }
    if(!volume){
        if(buzz_loop)mmEffectCancel(buzz_loop);
        buzz_loop=0;
    }else if(!buzz_loop){
        if(!loaded){
            if(mmLoadEffect(SFX_FLYBUZZ)){audio_load_errors++;return;}
            loaded=1;
        }
        mm_sound_effect e={.id=SFX_FLYBUZZ,.rate=1024,.volume=volume,.panning=pan};
        buzz_loop=mmEffectEx(&e);
    }else{
        mmEffectVolume(buzz_loop,volume);mmEffectPanning(buzz_loop,pan);
    }
}
static mm_sfxhand flare_burn_handle;
static unsigned flare_burn_end;
static void campaign_audio_reset(void) {
    zone_reverb(0);
    for(int i=0;i<2;i++){
        if(brute_loop[i])mmEffectCancel(brute_loop[i]);
        brute_loop[i]=0;
    }
    if(buzz_loop)mmEffectCancel(buzz_loop);
    buzz_loop=0;
    if(flare_burn_handle)mmEffectCancel(flare_burn_handle);
    flare_burn_handle=0;flare_burn_end=0;
    for(unsigned i=0;i<24;i++)if(actor_voices[i].handle)mmEffectCancel(actor_voices[i].handle);
    memset(actor_voices,0,sizeof(actor_voices));audio_pending_count=0;audio_focus_until=0;
    for(unsigned i=0;i<16;i++)if(sound_cache[i])mmUnloadEffect(actor_sound_ids[sound_cache[i]-1]);
    memset(sound_cache,0,sizeof(sound_cache));sound_cache_bytes=0;audio_pinned_sample=0;
}
static int audio_evict_idle(void){
    int oldest=-1;
    for(unsigned i=0;i<16;i++)if(sound_cache[i] && sound_cache[i]!=audio_pinned_sample){
        int busy=0;for(unsigned j=0;j<24;j++)if(actor_voices[j].handle && actor_voices[j].sample==sound_cache[i])busy=1;
        if(!busy && (oldest<0 || sound_age[i]<sound_age[oldest]))oldest=(int)i;
    }
    if(oldest<0)return 0;
    sound_cache_bytes-=actor_sound_bytes[sound_cache[oldest]-1];mmUnloadEffect(actor_sound_ids[sound_cache[oldest]-1]);sound_cache[oldest]=0;return 1;
}
static int cache_sound(unsigned sample) {
    for(unsigned i=0;i<16;i++)if(sound_cache[i]==sample){sound_age[i]=++audio_clock;return 1;}
    /* Converted WAV bytes conservatively bound the resident Maxmod samples.
     * Long voices can coexist with nearby ambience without growing unbounded. */
    const unsigned needed=actor_sound_bytes[sample-1];
    if(needed>AUDIO_CACHE_TARGET)return 0;
    int slot=-1;
    for(;;) {
        slot=-1;
        for(unsigned i=0;i<16;i++)if(!sound_cache[i]){slot=(int)i;break;}
        memory_stats();
        int room=slot>=0 && ram_free_bytes>=needed+160*1024;
        if(room && sound_cache_bytes+needed<=AUDIO_CACHE_TARGET)break;
        if(audio_evict_idle())continue;
        /* An opening burst may temporarily share RAM with the reserved
         * script sample. Never sacrifice active voices just to hit target. */
        if(room && audio_pinned_sample &&
           sound_cache_bytes+needed<=AUDIO_CACHE_TARGET+actor_sound_bytes[audio_pinned_sample-1])break;
        return 0;
    }
    memory_stats();if(ram_free_bytes<needed+160*1024)return 0;
    while(mmLoadEffect(actor_sound_ids[sample-1])){audio_load_errors++;if(!audio_evict_idle())return 0;}
    memory_stats();if(ram_free_bytes<128*1024){mmUnloadEffect(actor_sound_ids[sample-1]);return 0;}
    sound_cache[slot]=sample;sound_age[slot]=++audio_clock;sound_cache_bytes+=needed;return 1;
}
/* Load at most one large special event before the allocator is split by
 * short-lived samples. Reuse its ordinary cache entry until map unload. */
static void audio_prepare_map(void) {
    /* Half-rate PCM8 reduces the long 16-bit announcement to one quarter. */
    unsigned candidate=0,largest=64*1024;
    for(unsigned i=0;i<loaded_map.actor_count;i++){
        const ActorDef *a=&loaded_map.actors[i];
        if(a->type!=ACTOR_SPECIAL_EVENT || (a->data[2]!=3 && a->data[2]!=4) || a->data[5])continue;
        unsigned sample=(unsigned)a->data[3];
        if(!sample || sample>ACTOR_SOUND_COUNT)continue;
        unsigned size=actor_sound_bytes[sample-1];
        if(size>largest && size<=384*1024){largest=size;candidate=sample;}
    }
    memory_stats();
    if(candidate && ram_free_bytes>=largest+768*1024 && cache_sound(candidate))
        audio_pinned_sample=candidate;
}
static unsigned audio_coalesced,audio_voice_preemptions;
static unsigned actor_audio_priority(unsigned actor){unsigned type=loaded_map.actors[actor].type;return type==ACTOR_SPECIAL_EVENT?3:type==ACTOR_DYNAMIC_SOUND?1:2;}
static int audio_preempt(unsigned actor,int volume) {
    int victim=-1,quiet=256;unsigned best=4,wanted=actor_audio_priority(actor);
    for(unsigned i=0;i<24;i++)if(actor_voices[i].handle){
        ActorVoice *v=&actor_voices[i];unsigned priority=v->loop?0:actor_audio_priority(v->actor);int pan,level=actor_volume(v->actor,&pan,v->loop);
        if(priority>wanted || (priority==wanted && wanted<3 && level>=volume))continue;
        if(priority<best || (priority==best && level<quiet)){best=priority;quiet=level;victim=(int)i;}
    }
    if(victim<0)return 0;
    mmEffectCancel(actor_voices[victim].handle);actor_voices[victim].handle=0;audio_voice_preemptions++;return 1;
}
static int actor_sound_play(unsigned actor,unsigned sample,int loop) {
    if(!sample || sample>ACTOR_SOUND_COUNT)return 1;
    int pan=128,volume=actor_volume(actor,&pan,loop);if(volume<1){if(!loop)audio_inaudible++;return 1;}
    if(!loop)for(unsigned i=0;i<24;i++){
        ActorVoice *v=&actor_voices[i];
        if(v->handle && !v->loop && v->sample==sample && campaign.ticks+actor_sound_ticks[sample-1]<=v->until && campaign.ticks+actor_sound_ticks[sample-1]+6>=v->until){
            int old_pan;if(volume>actor_volume(v->actor,&old_pan,0)){v->actor=actor;mmEffectVolume(v->handle,(unsigned)volume);mmEffectPanning(v->handle,(unsigned)pan);}
            audio_started++;audio_coalesced++;return 1; /* Same wave requested within six ticks. */
        }
    }
    if(!loop && (loaded_map.actors[actor].type==ACTOR_SPECIAL_EVENT || loaded_map.actors[actor].type==ACTOR_DYNAMIC_SOUND))
        for(unsigned i=0;i<24;i++)if(actor_voices[i].handle && !actor_voices[i].loop && actor_voices[i].actor==actor){mmEffectCancel(actor_voices[i].handle);actor_voices[i].handle=0;}
    int slot=-1;
    for(unsigned i=0;i<24;i++) {
        if(loop && actor_voices[i].handle && actor_voices[i].actor==actor && actor_voices[i].sample==sample && actor_voices[i].loop)return 1;
        if(!actor_voices[i].handle && slot<0)slot=(int)i;
    }
    if(!loop){unsigned attempts=0;while(!cache_sound(sample) && attempts++<24 && audio_preempt(actor,volume)){} }
    if(slot<0)for(unsigned i=0;i<24;i++)if(!actor_voices[i].handle){slot=(int)i;break;}
    if(slot<0 || !cache_sound(sample)){if(loop)audio_ambient_rejects++;else audio_cache_rejects++;return 0;}
    int pitch=loop?loaded_map.actors[actor].data[14]:64;if(pitch<1)pitch=64;
    mm_sound_effect effect={.id=actor_sound_ids[sample-1],.rate=(mm_hword)(pitch*16),.handle=0,.volume=(mm_byte)volume,.panning=(mm_byte)pan};
    mm_sfxhand handle=mmEffectEx(&effect);
    if(!handle){audio_handle_rejects++;if(!loop)audio_preempt(actor,volume);return 0;}
    if(!loop){audio_started++;if(loaded_map.actors[actor].type==ACTOR_SPECIAL_EVENT)audio_focus_until=campaign.ticks+30;}
    if(loop)ambient_last_audible[slot]=campaign.ticks;
    actor_voices[slot]=(ActorVoice){sample,loop && actor_sound_loops[sample-1] ? UINT32_MAX : campaign.ticks+(unsigned)actor_sound_ticks[sample-1]*64/(unsigned)pitch+6,actor,handle,loop};
    return 1;
}
static unsigned actor_ambient_sample(unsigned actor) {
    const ActorDef *a=&loaded_map.actors[actor];
    if(a->type==ACTOR_DISPATCHER)return 0;
    if(campaign.ambient_override[actor])return campaign.ambient_override[actor];
    if(a->type==ACTOR_MOVER)for(unsigned i=0;i<loaded_map.mover_count;i++)
        if(loaded_map.movers[i].actor==actor){
            const MoverState *m=&campaign.movers.states[i];
            if(m->active)return (unsigned)a->data[10];
            /* Vortex armoury field retracts permanently. The opening
             * one-shot has its own voice. Never reselect the idle hum. */
            if(!current_map && a->export_index==5641 && m->key)return 0;
            break;
        }
    return (unsigned)a->data[12];
}
static void campaign_audio_tick(int paused) {
    if(paused){buzz_loop=0;brute_loop[0]=brute_loop[1]=0;flare_burn_handle=0;for(unsigned i=0;i<24;i++)actor_voices[i].handle=0;campaign.sound_count=0;return;}
    for(unsigned i=0;i<24;i++)if(actor_voices[i].handle && campaign.ticks>=actor_voices[i].until){mmEffectCancel(actor_voices[i].handle);actor_voices[i].handle=0;}
    if(sound_cache_bytes>AUDIO_CACHE_TARGET && campaign.ticks%6==0)
        audio_evict_idle(); /* Return burst space gradually as voices finish. */
    for(unsigned i=0;i<campaign.sound_count;i++){
        CampaignSound *request=&campaign.sounds[i];if(request->loop)continue;
        audio_requests++;
        if(!actor_sound_play(request->actor,request->sample,0)){
            if(audio_pending_count<16)audio_pending[audio_pending_count++]=(PendingAudio){request->actor,request->sample,campaign.ticks+2,campaign.ticks+120};
            else {audio_expired++;campaign.dropped_sounds++;}
        }
    }
    for(unsigned i=0;i<audio_pending_count;){
        PendingAudio *q=&audio_pending[i];
        if(campaign.ticks>=q->expires){audio_expired++;campaign.dropped_sounds++;audio_pending[i]=audio_pending[--audio_pending_count];continue;}
        if(campaign.ticks>=q->due){audio_retries++;q->due=campaign.ticks+2;if(actor_sound_play(q->actor,q->sample,0)){audio_pending[i]=audio_pending[--audio_pending_count];continue;}}
        i++;
    }
    campaign.sound_count=0;
    if(campaign.ticks%6==0) {
        zone_reverb(campaign_zone(&loaded_map.scene,retail_camera.position));
        AmbientLayer layers[AMBIENT_LIMIT];
        unsigned count=0;
        for(unsigned i=0;i<loaded_map.actor_count;i++){
            unsigned sample=actor_ambient_sample(i);
            if(!sample || sample>ACTOR_SOUND_COUNT)continue;
            int pan,volume=actor_volume(i,&pan,1);
            if(!volume)continue;
            unsigned pitch=loaded_map.actors[i].data[14];
            /* A competing emitter needs a clear advantage. Near the edge
             * of a sound radius, retain existing layers down to gain one. */
            unsigned bonus=0;
            for(unsigned k=0;k<24;k++){
                const ActorVoice *v=&actor_voices[k];
                if(v->handle && v->loop && v->sample==sample &&
                   (unsigned)loaded_map.actors[v->actor].data[14]==pitch){
                    bonus=actor_sound_loops[sample-1]?20:8;
                    if(v->actor==i)bonus+=4;
                    break;
                }
            }
            if(volume>=4 || bonus)
                ambient_insert(layers,&count,(AmbientLayer){i,sample,pitch,(unsigned)volume+bonus});
        }
        /* Choose the new emitter before cancelling a voice. Keep a real loop
         * muted across brief gaps only when the slot isn't needed elsewhere. */
        unsigned spare=AMBIENT_LIMIT-count;
        for(unsigned i=0;i<24;i++){
            ActorVoice *v=&actor_voices[i];
            if(!v->handle)continue;
            if(v->loop){
                unsigned pitch=loaded_map.actors[v->actor].data[14],j=0;
                while(j<count && (layers[j].sample!=v->sample || layers[j].pitch!=pitch))j++;
                if(j<count){
                    if(v->actor!=layers[j].actor)audio_ambient_handoffs++;
                    v->actor=layers[j].actor;
                    ambient_last_audible[i]=campaign.ticks;
                }else if(spare && actor_sound_loops[v->sample-1] &&
                         actor_ambient_sample(v->actor)==v->sample &&
                         campaign.ticks-ambient_last_audible[i]<AMBIENT_HOLD_TICKS){
                    spare--;
                    mmEffectVolume(v->handle,0);
                    continue;
                }else{
                    mmEffectCancel(v->handle);v->handle=0;audio_ambient_evictions++;
                    continue;
                }
            }
            int pan=128,volume=actor_volume(v->actor,&pan,v->loop);
            if(v->loop && campaign.ticks<audio_focus_until)volume=volume*3/4;
            mmEffectVolume(v->handle,(unsigned)volume);
            mmEffectPanning(v->handle,(unsigned)pan);
        }
        for(unsigned j=0;j<count;j++)actor_sound_play(layers[j].actor,layers[j].sample,1);
    }
    audio_ambient_active=0;for(unsigned i=0;i<24;i++)audio_ambient_active+=actor_voices[i].handle && actor_voices[i].loop;
    if(campaign.ticks%6==0) {
        int loudest=0,pan=128;
        for(unsigned i=0;i<32;i++){
            const CampaignDebris *d=&campaign.debris[i];
            if(d->kind!=5 || !d->life)continue;
            int32_t at[3];for(int j=0;j<3;j++)at[j]=d->position[j]/65536;
            int side=128;
            int volume=position_volume(at,(int)((int64_t)loaded_map.unit_scale_q16*400/65536),128,&side);
            if(volume>loudest){loudest=volume;pan=side;}
        }
        if(flare_burn_handle && (!loudest || campaign.ticks>=flare_burn_end)){
            mmEffectCancel(flare_burn_handle);flare_burn_handle=0;
        }
        if(loudest && !flare_burn_handle){
            static unsigned loaded;
            if(!loaded && !mmLoadEffect(SFX_FLARE_BURN))loaded=1;
            if(loaded){mm_sound_effect e={.id=SFX_FLARE_BURN,.rate=1024,.volume=loudest,.panning=pan};
                flare_burn_handle=mmEffectEx(&e);flare_burn_end=UINT32_MAX;}
        } else if(flare_burn_handle){mmEffectVolume(flare_burn_handle,loudest);mmEffectPanning(flare_burn_handle,pan);}
    }
    if(current_map){brute_ambient();fly_ambient();}
    static unsigned loaded_cues;
    static const unsigned cue_ids[]={SFX_DISP_IMPACT,SFX_MONSTER_PAIN,SFX_MONSTER_DEATH,
        SFX_GIB_LAND,SFX_WATER_IN,SFX_WATER_OUT,SFX_FLARE_START,SFX_FLARE_END,SFX_MONSTER_ALERT};
    for (unsigned i=0;i<campaign.cue_count;i++) {
        const PositionCue *cue=&campaign.cues[i];
        int pan=128,radius=(int)((int64_t)loaded_map.unit_scale_q16*1600/65536);
        int surface=cue->kind==CUE_SURFACE;
        if(cue->kind==CUE_NY && (cue->sample==BR_WALK1 || cue->sample==BR_WALK2))
            radius=2000*loaded_map.unit_scale_q16/65536;
        int quiet=surface && cue->sample>=HIT_WOOD1;
        if(surface)radius=(quiet?300:1200)*loaded_map.unit_scale_q16/65536;
        int volume=position_volume(cue->point,radius,quiet?145:255,&pan);
        if (!volume) continue;
        unsigned id;
        if(surface){
            static const unsigned samples[]={SFX_IMP01,SFX_IMP02,SFX_RICOCHET,
                SFX_WOODHIT1,SFX_WOODHIT2,SFX_TINK1,SFX_TINK2,SFX_BPUSH1,SFX_ENDPUSH};
            static unsigned loaded;
            if(cue->sample>=sizeof(samples)/sizeof(*samples))continue;
            id=samples[cue->sample];
            if(!(loaded&(1u<<cue->sample))){
                if(mmLoadEffect(id)){audio_load_errors++;continue;}
                loaded|=1u<<cue->sample;
            }
        }else if(cue->kind==CUE_NY){
            static const unsigned samples[]={
                SFX_NY_BRUTE0,SFX_NY_BRUTE1,SFX_NY_BRUTE2,SFX_NY_BRUTE3,
                SFX_NY_TENTACLE0,SFX_NY_TENTACLE1,SFX_NY_TENTACLE2,SFX_NY_TENTACLE3,
                SFX_NY_MANTA0,SFX_NY_MANTA1,SFX_NY_MANTA2,SFX_NY_MANTA3,
                SFX_NY_NALI0,SFX_NY_NALI1,SFX_NY_NALI2,SFX_NY_NALI3,
                SFX_NY_GENERAL0,SFX_NY_IMPACT0,
                [BR_IGNITE]=SFX_BR_IGNITE,[BR_BLAST]=SFX_BR_BLAST,
                [BR_WALK1]=SFX_BR_WALK1,[BR_WALK2]=SFX_BR_WALK2,
                [BR_PAIN2]=SFX_BR_PAIN2,[BR_DIE2]=SFX_BR_DIE2,[BR_NEAR]=SFX_BR_NEAR,
                [TN_CURL]=SFX_TN_CURL,[TN_WHIP]=SFX_TN_WHIP,[TN_HIT]=SFX_TN_HIT,[TN_PAIN]=SFX_TN_PAIN,
                [RABBIT_CALL]=SFX_RABBIT_CALL
            };
            static unsigned loaded;
            if(cue->sample>=sizeof(samples)/sizeof(*samples))continue;
            id=samples[cue->sample];
            if(!(loaded&(1u<<cue->sample))){
                if(mmLoadEffect(id)){audio_load_errors++;continue;}
                loaded|=1u<<cue->sample;
            }
        }else if (cue->kind==CUE_ACTOR) {
            /* The few authored tink/gib waves have dedicated, lazily loaded
             * references held for the life of the mixer. */
            if (!cue->sample || cue->sample>ACTOR_SOUND_COUNT) continue;
            static unsigned char resident[ACTOR_SOUND_COUNT];
            id=actor_sound_ids[cue->sample-1];
            if (!resident[cue->sample-1]) {if(mmLoadEffect(id))continue;resident[cue->sample-1]=1;}
        } else {
            id=cue_ids[cue->kind];
            if(cue->kind!=CUE_IMPACT && !(loaded_cues&(1u<<cue->kind))) {
                if(mmLoadEffect(id))continue;
                loaded_cues|=1u<<cue->kind;
            }
        }
        mm_sound_effect effect={.id=id,.rate=1024,.volume=volume,.panning=pan};
        mm_sfxhand handle=mmEffectEx(&effect);
        if(handle)mmEffectRelease(handle);
    }
    campaign.cue_count=0;
    if(campaign.music_request) {
        int section=music_request(&music_fade,campaign.music_section,campaign.music_transition,vblank_counter);
        apply_music(section,paused);
        campaign.music_request=0;
    }
}
#endif
static void player_voice(unsigned id,unsigned bit) {
    static unsigned loaded;
    if(!(loaded&bit)){if(mmLoadEffect(id))return;loaded|=bit;}
    mmEffect(id);
}
static void audio_init(void) {
#ifdef HAVE_CAMPAIGN
    mmInitDefault("nitro:/soundbank.bin");
    mmSelectMode(MM_MODE_C);
#else
    mmInitDefaultMem((mm_addr)soundbank_bin);
#endif
#ifdef HAVE_GAME_MENU
    mmLoad(MOD_FLIGHT);
#else
    mmLoad(MOD_VORTEX);
#endif
    mmLoadEffect(SFX_DISP_SHOT);
#ifdef HAVE_CAMPAIGN
    mmLoadEffect(SFX_DISP_CHARGE);mmLoadEffect(SFX_DISP_IMPACT);
    mmLoadEffect(SFX_DISP_SELECT);
    mmLoadEffect(SFX_STONE_STEP1);mmLoadEffect(SFX_STONE_STEP2);mmLoadEffect(SFX_STONE_STEP3);mmLoadEffect(SFX_PLAYER_JUMP);
#endif
    mmLoadEffect(SFX_PLAYER_LAND);
#ifndef HAVE_CAMPAIGN
    mmLoadEffect(SFX_MAG_SHOT);
    mmLoadEffect(SFX_WEAPON_SELECT);
#endif
    mmLoadEffect(SFX_METAL_STEP);
#ifdef HAVE_CAMPAIGN
    mmLoadEffect(SFX_SUIT_PICKUP);
    mmLoadEffect(SFX_HEALTH_PICKUP);mmLoadEffect(SFX_WEAPON_PICKUP);mmLoadEffect(SFX_ARMOR_PICKUP);
    mmLoadEffect(SFX_TRANSLATOR_MESSAGE);mmLoadEffect(SFX_INVENTORY_PICKUP);
#endif
    mmSetEffectsVolume(768);
#ifndef HAVE_GAME_MENU
    start_map_music();
#endif
}
#endif
#ifdef HAVE_PACKAGE
#include "package_data.h"
static Package loaded_package;
static int package_valid;
#endif
#ifdef HAVE_BSP
#ifndef HAVE_CAMPAIGN
#include "bsp_data.h"
#endif
static inline unsigned world_color(unsigned i,unsigned corner) {
    unsigned color=bsp_scene.colors[i];
#ifdef HAVE_CAMPAIGN
    if(color&32768)return light_color(&lighting,lighting.corners[(color&32767)+corner]);
#else
    (void)corner;
#endif
    return color;
}
#ifdef HAVE_CAMPAIGN
static inline unsigned illuminated_corner(unsigned i,unsigned v,const int16_t *p,unsigned shade) {
    unsigned base=shade?shade:world_color(i,v);
    unsigned mask=flashes.count?flashes.mask[i]:0;
    return mask?flash_color(&flashes,mask,p[0],p[1],p[2],base):base;
}
#endif
static uint16_t visible_triangles[SCENE_DRAW_LIMIT];
static Combat combat;
#endif
#ifdef HAVE_TEXTURES
#ifdef HAVE_CAMPAIGN
#define GAME_TEXTURE_COUNT 120
#else
#include "textures.h"
#endif
static int game_texture_ids[GAME_TEXTURE_COUNT];
static unsigned char alpha_material[GAME_TEXTURE_COUNT];
static unsigned char world_texture_usage[GAME_TEXTURE_COUNT],world_texture_sizes[GAME_TEXTURE_COUNT];
static unsigned weapon_texture_sizes[4];
static unsigned char world_pan_materials[GAME_TEXTURE_COUNT];
#ifdef HAVE_PROCEDURAL_TEXTURES
#include "nyleve_fx.h"
static void vx_release(void);
static void procedural_release(void){ny_fx_release();vx_release();}
#endif
static int game_texture_for(unsigned material){return game_texture_ids[material];}
#ifdef HAVE_SURFACE_DETAIL
#include "surface_detail_assets.h"
static int detail_ids[DETAIL_TEXTURES];
static unsigned detail_uploads;
#endif
static int textures_ready;
static unsigned uploaded_texture_count;
#ifdef HAVE_PROCEDURAL_TEXTURES
#include "vortex64.h"
#endif
/* Between the initial unbind and the end of the mover pass, use the
 * immutable texture and shared-palette addresses resolved by libnds.
 * Cache by texture name, including distinct procedural animation frames.
 * A map transition can recycle names, so rebuild on every texture upload. */
typedef struct {uint32_t format,palette;} MapBinding;
static MapBinding map_bindings[512];
static void remember_binding(int name){
    if(!name || (unsigned)name>=512 || map_bindings[name].format)return;
    glBindTexture(0,name);
    int palette;
    if(glGetColorTableParameterEXT(0,GL_COLOR_TABLE_FORMAT_EXT,&palette))
        map_bindings[name]=(MapBinding){glGetTexParameter(),(unsigned)palette};
}
static __attribute__((target("arm"),noinline)) void bind_map(int name,unsigned transparent){
    unsigned flags=GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD|
                   (transparent?GL_TEXTURE_COLOR0_TRANSPARENT:0);
    if((unsigned)name<512 && map_bindings[name].format){
        GFX_TEX_FORMAT=(map_bindings[name].format&0x1ff0ffffu)|flags;
        GFX_PAL_FORMAT=map_bindings[name].palette;
    }else{
        /* Clear software state first if the previous fallback used the
         * same name. Raw binds never mutate libnds' active texture. */
        glBindTexture(0,0);
        glBindTexture(0,name);
        glTexParameter(0,flags);
    }
}
#ifdef HAVE_VORTEX_PROPS
#include "nyleve_sky.h"
#include "../prebuilt/nyleve_models.h"
static int ny_load(void);
static void ny_release(void);
static int ny_ready;
#endif
static void textures_init(void) {
    vram_pool_select(VRAM_POOL_MAP);vram_pool_reset_map();
    unsigned previous_texture=texture_vram_bytes,previous_palette=palette_vram_bytes;
    texture_banks_init();
#ifdef HAVE_CAMPAIGN
    uploaded_texture_count=loaded_map.materials;
#else
    uploaded_texture_count=GAME_TEXTURE_COUNT;
#endif
    unsigned texture_size=ASSET_TEXTURE_SIZE;
#ifdef HAVE_CAMPAIGN
    texture_size=loaded_map.texture_size;
#endif
    memset(world_texture_usage,0,sizeof(world_texture_usage));
    memset(world_pan_materials,0,sizeof(world_pan_materials));
#ifdef HAVE_CAMPAIGN
    memset(alpha_material,0,sizeof(alpha_material));
    for (unsigned t=0;t<loaded_map.scene.triangle_count;t++) {
        unsigned material=loaded_map.scene.materials[t],flags=loaded_map.scene.flags[t];
        if (flags&8) alpha_material[material]=1;
        if (!(flags&2)) world_texture_usage[material]=1;
        if (loaded_map.scene.pan_speeds && loaded_map.scene.pan_speeds[t]) world_pan_materials[material]=1;
    }
    if(current_map)for(unsigned j=0;j<ny_sky_count;j++)
        world_texture_usage[loaded_map.scene.materials[ny_sky_faces[j]]]=1;
    for(unsigned t=0;t<loaded_map.scene.pan_count;t++)world_pan_materials[loaded_map.scene.materials[loaded_map.scene.pan_entries[t].primitive]]=1;
    for (unsigned t=0;t<loaded_map.mover_triangle_count;t++) {
        const MoverTriangle *triangle=&loaded_map.mover_triangles[t];
        if (triangle->flags&8) alpha_material[triangle->material]=1;
        if (!(triangle->flags&2)) world_texture_usage[triangle->material]=1;
    }
#endif
#ifdef HAVE_PROCEDURAL_TEXTURES
    NyArt *ny_art=ny_fx_read();
    _Static_assert(sizeof(NyArt)+NY_SKY_BYTES<=MAP_SCRATCH_BYTES,"map staging");
    uint8_t *sky=ny_art?ny_sky_load((uint8_t *)(ny_art+1)):NULL,*sky_next=sky;
    unsigned sky_slot=0;
#endif
    glGenTextures((int)uploaded_texture_count,game_texture_ids);
    textures_ready=1;
#ifdef HAVE_PROCEDURAL_TEXTURES
    if(!current_map)vx_world();
    else
#endif
    for (unsigned i=0;i<uploaded_texture_count;i++) {
        unsigned sky_colors=0;
        world_texture_sizes[i]=0;
        if(!world_texture_usage[i])continue;
        glBindTexture(0,game_texture_ids[i]);
#ifdef HAVE_CAMPAIGN
        const void *pixels=loaded_map.texels+i*loaded_map.texture_size*loaded_map.texture_size;
        const void *palette=loaded_map.palettes+i*256;
        texture_size=loaded_map.texture_size;
#ifdef HAVE_PROCEDURAL_TEXTURES
        if(sky && sky_slot<sizeof(ny_sky_order) && ny_sky_order[sky_slot]==i){
            texture_size=NY_SKY_SIZE;
            sky_colors=ny_sky_colors(i);
            palette=sky_next;pixels=sky_next+2*sky_colors;
            sky_next+=2*sky_colors+NY_SKY_SIZE*NY_SKY_SIZE/(sky_colors==8?1:sky_colors==16?2:4);
            sky_slot++;
        }
#endif
#else
        const void *pixels=game_texture_pixels[i];
        const void *palette=game_texture_palettes[i];
#endif
        int packed16=0;
#ifdef HAVE_PROCEDURAL_TEXTURES
        if(ny_art && texture_size==32 && i<91){
            texture_size=64;
            packed16=!alpha_material[i];
            if(ny_fx_slot[i]){
                NyFirst *animation=&ny_art->first[ny_fx_slot[i]-1];
                pixels=animation->pixels;palette=animation->palette;
            }else{
                pixels=ny_art->tiles[i].pixels;palette=ny_art->tiles[i].palette;
            }
        }
#endif
        int alpha=0;
#ifdef HAVE_CAMPAIGN
        alpha=alpha_material[i];
#else
        alpha=game_texture_alpha[i];
#endif
        unsigned colors=sky_colors?sky_colors:alpha?8:packed16?16:256;
        GL_TEXTURE_TYPE_ENUM format=colors==4?GL_RGB4:colors==8?GL_RGB8_A5:colors==16?GL_RGB16:GL_RGB256;
        if(!tracked_texture(format,texture_size,texture_size,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD,pixels,NULL) ||
           !tracked_palette(colors,palette))textures_ready=0;
        int actual_width=0;glGetInt(GL_GET_TEXTURE_WIDTH,&actual_width);world_texture_sizes[i]=(unsigned char)actual_width;
    }
#ifdef HAVE_PROCEDURAL_TEXTURES


#ifdef HAVE_VORTEX_PROPS
    ny_fx_upload(ny_art);
    if(current_map){
        /* The temporary sky and world palette addresses are no longer valid. */
        vram_pool_reset_map();
        ny_ready=ny_load();
        /* ny_load recycled the skin palettes for poses. Later mip uploads
         * must not match transient pose bytes as an existing palette. */
        vram_pool_reset_map();
    }
#endif
#endif
    DC_FlushRange(world_texture_sizes,sizeof(world_texture_sizes));
    memset(map_bindings,0,sizeof(map_bindings));
    for(unsigned i=0;i<uploaded_texture_count;i++){
        if(world_texture_usage[i])remember_binding(game_texture_ids[i]);
    }
    glBindTexture(0,0);
    map_texture_bytes=texture_vram_bytes-previous_texture;map_palette_bytes=palette_vram_bytes-previous_palette;
#ifdef HAVE_CAMPAIGN
    /* Discarding the upload buffers relocates map pointers. Retain the
     * selected render distance when refreshing the scene copy on travel. */
    int render_far=bsp_scene.far_clip;
    map_file_discard_textures(&loaded_map);bsp_scene=loaded_map.scene;scene_occlusion_reset();
    bsp_scene.far_clip=render_far;
#endif
}
#endif
#ifdef HAVE_VORTEX_PROPS
#include "character_strips.h"
#include "enemy_budget.h"
/* The generic animation sphere can extend well outside a lying body.
 * Cache the actual local bounds only for unrotated, single-pose draws. */
static SceneBounds rigid_bounds[PROP_INSTANCE_COUNT];
static int prop_texture_ids[PROP_TEXTURE_COUNT];
static ModelProbe prop_lights[PROP_INSTANCE_COUNT];
static uint16_t visible_props[PROP_INSTANCE_COUNT];
static unsigned visible_prop_count,prop_polygons,prop_points,prop_omitted;
static unsigned lod_near,lod_medium,lod_far,prop_portal_culled,prop_lod_saved,prop_occlusion_culled;
static int32_t prop_occlusion_eye[3],prop_occlusion_positions[PROP_INSTANCE_COUNT][3];
static unsigned char prop_occlusion_valid[PROP_INSTANCE_COUNT],prop_occlusion_hidden[PROP_INSTANCE_COUNT];
static unsigned prop_occlusion_cursor;

static uint64_t prop_zones[PROP_INSTANCE_COUNT];
static int32_t prop_zone_position[PROP_INSTANCE_COUNT][3];
static unsigned prop_zones_valid[PROP_INSTANCE_COUNT];
static int prop_texture_for(unsigned material){return prop_texture_ids[material];}
/* Dead meshes retain their standing origin. Offset the bottom of the
 * current pose to the reduced collision hull as the body falls. */
static int corpse_offset(const int16_t (*points)[3],unsigned count,int height){
    int bottom=-height;
    for(unsigned i=0;i<count;i++)if(points[i][1]<bottom)bottom=points[i][1];
    return -bottom-height;
}
static void props_release(void){
    for(unsigned i=PROCEDURAL_TEXTURE_COUNT;i<VX_STREAMS;i++){
        uint8_t *pixels=vx_stream[i].pixels;
        vx_stream[i].pixels=NULL;
        if(current_map)free(pixels);
    }
    for(unsigned i=0;i<PROP_TEXTURE_COUNT;i++){
        if(prop_texture_ids[i])glDeleteTextures(1,&prop_texture_ids[i]);
        prop_texture_ids[i]=0;
    }
}
static void props_init(void) {
    vram_pool_select(VRAM_POOL_MODEL);
    for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++){
        const PropMesh *m=&prop_meshes[prop_instances[i].mesh];
        if(m->frames==1)model_bounds(&rigid_bounds[i],m->positions,m->vertices);
    }
    FILE *stream=fopen("nitro:/textures/props64.bin","rb");
    /* NyLeve has its own skin bank. Only deployed flares use shared art. */
    unsigned first=current_map?PROP_FLARE_GLOW:0;
    unsigned count=current_map?1:PROP_TEXTURE_COUNT;
    glGenTextures(count,prop_texture_ids+first);
    /* props64 begins with a 16-colour tile. FireEffect8 follows it. */
    if(current_map && (!stream || fseek(stream,2080,SEEK_SET))){
        textures_ready=0;
        if(stream)fclose(stream);
        return;
    }
    for(unsigned i=first;i<first+count;i++){
        int a=prop_animation_slot[i];
        if(!vx_read(stream,100+i,prop_texture_ids[i],a>=0,a<0?-1:PROCEDURAL_TEXTURE_COUNT+a,
                    a<0?1:8,12,GL_TEXTURE_COLOR0_TRANSPARENT)){textures_ready=0;break;}
    }
    if(stream)fclose(stream);
}
/* A positive sightline earns a geometry reservation. Failed rays only affect
 * priority: a limb or the edge of a model can still be visible. */
/* Keep the static BSP trace separate from the dynamic brush trace.
 * A moving door invalidates the latter even with a stationary eye. */
typedef struct {
    int32_t eye[3],target[3];
    unsigned generation,revision;
    uint8_t valid,wall,blocked;
} SightRay;
static SightRay sight_rays[PROP_INSTANCE_COUNT][2];
static int clear_sight(SightRay *ray,const int32_t target[3]){
    const int32_t *eye=retail_camera.position;
    unsigned revision=movers_revision();
    if(!ray->valid || ray->generation!=scene_generation ||
       memcmp(ray->eye,eye,sizeof(ray->eye)) || memcmp(ray->target,target,sizeof(ray->target))){
        SceneHit hit;
        memcpy(ray->eye,eye,sizeof(ray->eye));memcpy(ray->target,target,sizeof(ray->target));
        ray->valid=1;ray->generation=scene_generation;
        ray->wall=scene_trace(&bsp_scene,eye,target,&hit);
    }else if(ray->revision==revision)return !ray->blocked;
    ray->revision=revision;
    ray->blocked=ray->wall || movers_block_sight(&campaign.movers,eye,target);
    return !ray->blocked;
}
static int prop_in_sight(unsigned index,const ActorState *state,const ActorDef *actor){
    if(clear_sight(&sight_rays[index][0],state->position))return 1;
    if(actor->height<2)return 0;
    int32_t target[3];
    memcpy(target,state->position,sizeof(target));
    target[1]+=actor->height/2;
    return clear_sight(&sight_rays[index][1],target);
}
#include "visibility_budget.h"
#ifdef HAVE_TEXTURES
static uint32_t *cull_records;
#endif
static uint16_t *world_keys;
static WorldCover covers[24];
static unsigned cover_count;
static void select_covers(unsigned count){
    cover_count=0;
    if(!RENDER_CPU_CULL || !bsp_scene.bounds)return;
    for(unsigned n=0;n<count && n<500 && cover_count<24;n++){
        unsigned id=visible_triangles[n];
        /* Only axis-aligned opaque rectangles large enough to hide a
         * model need a camera-relative projection. */
        if(world_keys && !(world_keys[id]&0x8000))continue;
        if(world_cover(&bsp_scene,id,retail_camera.position,covers+cover_count))cover_count++;
    }
}
static RENDER_HOT int behind_cover(const int32_t p[3],const int32_t e[3]){
    for(unsigned k=0;k<cover_count;k++)
        if(cover_hides(covers+k,retail_camera.position,p,e))return 1;
    return 0;
}
#include "character_backface.h"
static volatile unsigned backface_enabled=1;
#include "pose_transition.h"
#include "nyleve_models.h"
/* Keep the once-per-frame allocation pass outside the hot ITCM loops. */
static __attribute__((noinline)) unsigned vortex_enemies(const uint8_t *rank,uint8_t *retained,
        unsigned budget,unsigned vertex_budget,unsigned borrow,unsigned pickup_polys,
        unsigned pickup_points,unsigned *accepted){
    /* Confirmed Skaarj are the leading rank. Reserve both before props. */
    unsigned enemies=0;
    while(enemies<visible_prop_count && !rank[visible_props[enemies]]){
        unsigned i=visible_props[enemies],mesh=prop_instances[i].mesh;
        threats[enemies++]=(EnemyRequest){skaarj_lods,i,prop_meshes[mesh].polygons,
                                         character_streams[mesh].vertices,0};
    }
    prop_lod_saved=enemy_allocate(threats,enemies,budget,vertex_budget,borrow,borrow,pickup_polys,pickup_points);
    unsigned kept=0;
    for(unsigned j=0;j<enemies;j++){
        unsigned i=threats[j].instance;
        if(!accept_enemy(threats+j))continue;
        retained[i]=6;
        visible_props[kept++]=i;
    }
    *accepted=kept;
    return enemies;
}
static RENDER_HOT void props_visibility(unsigned budget,unsigned vertex_budget,uint64_t zones,unsigned borrow,unsigned pickup_polys,unsigned pickup_points) {
    static uint8_t retained[PROP_INSTANCE_COUNT];
    static unsigned generation;
    if(generation!=scene_generation){memset(retained,0,sizeof(retained));generation=scene_generation;}
    int vertical_limit=scene_vertical_tangent();
    visible_prop_count=prop_polygons=prop_points=prop_omitted=0;
    enemy_candidates=enemy_missed=0;
    lod_near=lod_medium=lod_far=prop_portal_culled=prop_lod_saved=prop_occlusion_culled=0;
    if(current_map){
        if(ny_ready)ny_select(budget,vertex_budget,borrow,pickup_polys,pickup_points,zones);
        return;
    }
    int eye_changed=RENDER_CPU_CULL && memcmp(prop_occlusion_eye,retail_camera.position,sizeof(prop_occlusion_eye));
    if(eye_changed) {
        memset(prop_occlusion_valid,0,sizeof(prop_occlusion_valid));memcpy(prop_occlusion_eye,retail_camera.position,sizeof(prop_occlusion_eye));
    }
    /* At most two proofs per render. Results are reused only for an exact eye
     * and actor position; movement never reuses a stale hidden result. */
    for(unsigned work=0;RENDER_CPU_CULL && work<2 && !eye_changed;work++) {
        unsigned i=prop_occlusion_cursor++%PROP_INSTANCE_COUNT;const PropMesh *m=&prop_meshes[prop_instances[i].mesh];
        const ActorState *state=&campaign.states[prop_instances[i].actor];
        int32_t extent[3];for(int j=0;j<3;j++)extent[j]=(int)m->radius*7100/4096+1;
        if(!state->used && (!prop_occlusion_valid[i] || memcmp(prop_occlusion_positions[i],state->position,sizeof(state->position)))) {
            prop_occlusion_hidden[i]=(unsigned char)scene_box_occluded(&bsp_scene,retail_camera.position,state->position,extent);
            memcpy(prop_occlusion_positions[i],state->position,sizeof(state->position));prop_occlusion_valid[i]=1;
        }
    }
    uint8_t rank[PROP_INSTANCE_COUNT];
    uint32_t distances[PROP_INSTANCE_COUNT];
    const int close_range=(int)((int64_t)loaded_map.unit_scale_q16*420/65536);
    int32_t f[3],r[3],u[3];scene_axes(&retail_camera,f,r,u);
    for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++) {
        const PropInstance *instance=&prop_instances[i];const PropMesh *m=&prop_meshes[instance->mesh];
        const ActorState *s=&campaign.states[instance->actor];
        if(s->used || (!s->enabled && loaded_map.actors[instance->actor].type==ACTOR_HEALTH) || (loaded_map.actors[instance->actor].flags&ACTOR_HIDDEN)){retained[i]=0;continue;}
        int grid_reject=RENDER_CPU_CULL && bsp_scene.node_mask && i<64 &&
           !(bsp_scene.node_mask[512+(i>>3)]&(1u<<(i&7))) &&
           loaded_map.actors[instance->actor].type!=ACTOR_SKAARJ;
        int depth=0,side=0,vertical=0;
        for(int j=0;j<3;j++){int delta=s->position[j]-retail_camera.position[j];depth+=f[j]*delta;side+=r[j]*delta;vertical+=u[j]*delta;}
        int radius=(int)m->radius*7100;
        if(RENDER_CPU_CULL && (depth+radius<bsp_scene.near_clip*4096 || depth-radius>bsp_scene.far_clip*4096 ||
           (int64_t)(abs(side)-radius)*4096>(int64_t)(depth+radius)*3825 ||
           (int64_t)(abs(vertical)-radius)*4096>(int64_t)(depth+radius)*vertical_limit))continue;
        /* A grid or portal boundary may split a visible mesh. Check a
         * nearby or recently drawn model before accepting a coarse rejection. */
        int rescue=retained[i] || (depth>0 && depth<close_range*4096 &&
                   abs(side)<depth && abs(vertical)<depth);
        if(grid_reject && !rescue){prop_occlusion_culled++;continue;}
        if(RENDER_CPU_CULL && (!prop_zones_valid[i] || memcmp(prop_zone_position[i],s->position,sizeof(s->position)))) {
            int32_t extent[3]={radius/4096+1,radius/4096+1,radius/4096+1};
            prop_zones[i]=scene_box_zones(&bsp_scene,s->position,extent);
            memcpy(prop_zone_position[i],s->position,sizeof(s->position));prop_zones_valid[i]=1;
        }

        int32_t extent[3]={radius/4096+1,radius/4096+1,radius/4096+1};
        if(RENDER_CPU_CULL && m->frames==1 && prop_animations[instance->mesh].mode!=3 &&
           loaded_map.actors[instance->actor].type!=ACTOR_SKAARJ &&
           !(campaign.role[instance->actor]==ROLE_BODY && s->timer>campaign.ticks)){
            const SceneBounds *b=rigid_bounds+i;
            int32_t center[3];
            for(int j=0;j<3;j++){
                center[j]=s->position[j]+(b->low[j]+b->high[j])/2;
                extent[j]=(b->high[j]-b->low[j])/2+8;
            }
            if(model_outside(b,f,r,u,depth,side,vertical,vertical_limit) ||
               behind_cover(center,extent)){prop_occlusion_culled++;continue;}
            /* Portal tests use the original actor origin. */
            for(int j=0;j<3;j++)extent[j]=radius/4096+1;
        }else if(behind_cover(s->position,extent)){prop_occlusion_culled++;continue;}
        int rescued=0;
        if(RENDER_CPU_CULL && (grid_reject || !(prop_zones[i]&zones) ||
           !scene_model_visible(&bsp_scene,&retail_camera,s->position,extent,prop_zones[i]))){
            if(!rescue || !prop_in_sight(i,s,&loaded_map.actors[instance->actor])){
                if(grid_reject)prop_occlusion_culled++;else prop_portal_culled++;
                continue;
            }
            rescued=1;
        }
        if(RENDER_CPU_CULL && prop_occlusion_valid[i] && prop_occlusion_hidden[i] && !memcmp(prop_occlusion_positions[i],s->position,sizeof(s->position))){prop_occlusion_culled++;continue;}
        /* Sort by actual distance. Signed view depth can put off-axis props
         * or a large model behind the eye ahead of a visible character. */
        int64_t distance_sq=0;
        for(int k=0;k<3;k++){
            int32_t delta=s->position[k]-retail_camera.position[k];
            distance_sq+=(int64_t)delta*delta;
        }
        const ActorDef *actor=&loaded_map.actors[instance->actor];
        int runner=actor->type==ACTOR_SKAARJ && s->health>0;
        int body=campaign.role[instance->actor]==ROLE_BODY || actor->type==ACTOR_CHAIR;
        unsigned role=campaign.role[instance->actor];
        int pickup=(actor->type>=ACTOR_HEALTH && actor->type<=ACTOR_WEAPON_POWERUP) || role>=ROLE_FLARE;
        int offset=abs(side)>abs(vertical)?abs(side):abs(vertical);
        int central=depth>0 && offset<depth/3;
        int focused=depth>0 && offset<depth/6;
        int in_range=distance_sq<=(int64_t)close_range*close_range;
        /* Centered pickups and tightly focused props passed the visibility
         * tests. Let them use spare model slots even when a door or rail
         * obscures their origin. Confirmed sightlines take precedence. */
        unsigned priority=focused || (central && pickup)?4:5;
        if(rescued || (depth>0 && (runner || focused || pickup || (retained[i] && central) ||
           (in_range && (body || central || retained[i]))) && prop_in_sight(i,s,actor))){
            if(runner)priority=0;
            else if(pickup && (central || in_range))priority=1;
            else if(central || (pickup && retained[i]) || (body && retained[i] && in_range))priority=2;
            else if(body || pickup || retained[i])priority=3;
            else priority=3;
        }
        rank[i]=priority;
        /* A drawn model keeps its place across small camera movements.
         * Hidden, collected and destroyed actors still leave immediately. */
        if(retained[i])distance_sq-=distance_sq/2;
        distances[i]=(uint32_t)(distance_sq>UINT32_MAX?UINT32_MAX:distance_sq);
        unsigned at=visible_prop_count++;
        while(at){
            unsigned prev=visible_props[at-1];
            if(rank[prev]<priority || (rank[prev]==priority && distances[prev]<=distances[i]))break;
            visible_props[at]=prev;at--;
        }
        visible_props[at]=(uint16_t)i;
    }
    for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++)if(retained[i])retained[i]--;
    unsigned kept,deferred=0;
    unsigned enemies=vortex_enemies(rank,retained,budget,vertex_budget,borrow,
                                   pickup_polys,pickup_points,&kept);
    uint16_t retry[PROP_INSTANCE_COUNT];
    /* Keep confirmed actors and the ordinary distance order first. Retry
     * only after every model that fits the original policy has a slot. */
    unsigned extra=bsp_scene.node_mask ? (borrow<16?borrow:16) : 0;
    for(unsigned pass=0;pass<2;pass++){
        unsigned total=pass?deferred:visible_prop_count;
        for(unsigned j=pass?0:enemies;j<total;j++){
            unsigned instance=pass?retry[j]:visible_props[j];
            unsigned mesh=prop_instances[instance].mesh;
            unsigned faces=prop_meshes[mesh].polygons;
            unsigned points=character_streams[mesh].vertices;
            unsigned credit=pass?extra:model_credit(rank[instance],kept,borrow);
            if(!model_fits(prop_polygons+pickup_polys+faces,prop_points+pickup_points+points,
                           budget,vertex_budget,credit)){
                if(!pass && credit<extra)retry[deferred++]=instance;
                else prop_omitted+=faces;
                continue;
            }
            prop_polygons+=faces;
            prop_points+=points;
            reduced_mesh[instance]=NULL;
            if(!pass)retained[instance]=6;
            visible_props[kept++]=(uint16_t)instance;
        }
    }
    lod_near=kept-lod_medium-lod_far;
    visible_prop_count=kept;
}
/* Original poses are stored on the card. Only current visible animation
 * frames occupy the two cache slots. Frame zero is also the I/O fallback. */
static __attribute__((noinline)) const short (*prop_frame(unsigned mesh,unsigned frame))[3] {
    const PropMesh *m=&prop_meshes[mesh];
    if(prop_clip_offsets[mesh]<0)return m->positions+frame*m->vertices;
    if(!frame)return m->positions;
    static FILE *poses,*warrior;
    static struct {
        unsigned mesh,frame,valid;
        short points[PROP_CLIP_VERTICES][3];
    } slots[2];
    static unsigned victim;
    for(unsigned i=0;i<2;i++)if(slots[i].valid && slots[i].mesh==mesh && slots[i].frame==frame)
        return slots[i].points;
    int extra=frame>=m->frames;
    FILE **bank=extra?&warrior:&poses;
    if(!*bank)*bank=fopen(extra?"nitro:/textures/skaarj.bin":"nitro:/textures/poses.bin","rb");
    unsigned offset=extra?((mesh==58?SK_BANK_FRAMES:0)+frame-m->frames)*m->vertices*6:
                          prop_clip_offsets[mesh]+frame*m->vertices*6;
    unsigned i=victim++%2;
    slots[i].valid=0;
    if(!*bank || fseek(*bank,offset,SEEK_SET) ||
       fread(slots[i].points,6,m->vertices,*bank)!=m->vertices)return m->positions;
    slots[i].mesh=mesh;slots[i].frame=frame;slots[i].valid=1;
    return slots[i].points;
}
static inline void prop_material(unsigned tex,unsigned flags,unsigned tint,unsigned fog,int silhouette){
    glColor((flags&8) && !silhouette?RGB15(23,23,23):tint);
    glBindTexture(0,prop_texture_for(tex));
    glTexParameter(0,TEXGEN_TEXCOORD|(flags&4?GL_TEXTURE_COLOR0_TRANSPARENT:0));
    int alpha=(flags&8) && prop_animation_slot[tex]<0?18:31;
    glPolyFmt(fog|POLY_ALPHA(alpha)|POLY_CULL_NONE|POLY_ID(flags&8?23:0));
}

/* The draw pass has the real pose, including a card-read fallback. Never
 * reduce the whole-model reservation on the strength of a predicted pose. */
static __attribute__((target("arm"),noinline)) const unsigned char *character_trim(
    const PropInstance *instance,const ActorState *s,const short (*points)[3],unsigned frame){
    unsigned mesh=instance->mesh;
    const PropMesh *m=prop_meshes+mesh;
    if(!RENDER_CPU_CULL || !backface_enabled || prop_animations[mesh].mode==3 ||
       (campaign.role[instance->actor]==ROLE_BODY && s->timer>campaign.ticks))return NULL;
    int eye[3],distance=0;
    for(int k=0;k<3;k++){
        eye[k]=retail_camera.position[k]-s->position[k];
        if(abs(eye[k])>distance)distance=abs(eye[k]);
    }
    if(distance<=2*(int)m->radius+bsp_scene.near_clip)return NULL;
    if(loaded_map.actors[instance->actor].type==ACTOR_SKAARJ){
        int angle=s->yaw-loaded_map.actors[instance->actor].data[6];
        int x=eye[0],z=eye[2],co=cosLerp(angle),si=sinLerp(angle);
        eye[0]=(co*x+si*z)>>12;
        eye[2]=(co*z-si*x)>>12;
    }
    if(points==m->positions)frame=0;
    /* Reuse a plan only inside the guard band of the original eye. Slots
     * store no card-cache pointers. A collision simply recomputes the plan. */
    static CharacterPlan cache[8];
    CharacterPlan *plan=cache+(mesh&7);
    if(plan->mesh!=mesh+1 || plan->frame!=frame || abs(plan->eye[0]-eye[0])>8 ||
       abs(plan->eye[1]-eye[1])>8 || abs(plan->eye[2]-eye[2])>8){
        plan->mesh=mesh+1;
        plan->frame=frame;
        memcpy(plan->eye,eye,sizeof(eye));
        plan_strips(plan,character_streams+mesh,backface_masks[mesh],points,distance);
    }
    prop_polygons-=plan->faces;
    prop_points-=plan->vertices;
    return plan->vertices?plan->trim:NULL;
}

static RENDER_HOT void props_draw(void) {
    if(current_map){ny_draw();return;}
    glEnable(GL_TEXTURE_2D);glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE);glColor(RGB15(23,23,23));
    for(unsigned i=0;i<visible_prop_count;i++) {
        const PropInstance *instance=&prop_instances[visible_props[i]];const PropMesh *m=&prop_meshes[instance->mesh];
        const ActorState *s=&campaign.states[instance->actor];unsigned frame=0;
        const PropAnimation *anim=&prop_animations[instance->mesh];
        if(anim->mode==1){frame=s->phase ? (unsigned)((uint64_t)(campaign.ticks-s->timer)*anim->rate/(60*256)) : 0;if(frame>=m->frames)frame=m->frames-1;}
        else if(anim->mode==2)frame=(unsigned)((uint64_t)campaign.ticks*anim->rate/(60*256))%m->frames;
        else if(loaded_map.actors[instance->actor].type==ACTOR_SKAARJ){
            int phase=s->phase==2?SK_DEATH_CLIP:s->touched>campaign.ticks?SK_HIT:s->phase;
            if(phase>=SK_CLAW && phase<=SK_DEATH_CLIP){
                SkClip clip=sk_clips[phase-SK_CLAW];
                unsigned age=campaign.ticks-s->timer;
                AttackClip attack=sk_attack(phase);
                unsigned index=attack.frames?attack_sample(attack,age,clip.count):
                               age>=clip.ticks?clip.count-1u:age*clip.count/clip.ticks;
                frame=m->frames+clip.first+index;
            }else frame=(phase==1 || phase==SK_HUNT) && m->run_frames?m->idle_frames+(campaign.ticks/4)%m->run_frames:(campaign.ticks/10)%m->idle_frames;
        }
        else if(m->frames>1)frame=s->phase==1 && m->run_frames ? m->idle_frames+(campaign.ticks/4)%m->run_frames : (campaign.ticks/10)%m->idle_frames;
        const short (*points)[3]=prop_frame(instance->mesh,frame);
        if(loaded_map.actors[instance->actor].type==ACTOR_SKAARJ && s->health>0 && s->phase>=SK_READY)
            points=pose_transition(scene_generation,instance->actor,campaign.ticks,
                                   s->phase,s->timer,points,m->vertices);
        int lift=loaded_map.actors[instance->actor].type==ACTOR_SKAARJ && s->phase==NY_DEAD?
            corpse_offset(points,m->vertices,6):0;
        /* Preserve the original mesh, breathing poses and masked texels.
         * Backlit silhouettes must not inherit the green distance fog. */
        int silhouette=loaded_map.actors[instance->actor].type==ACTOR_SKAARJ &&
            (s->phase==SKAARJ_DUCT_WAIT || s->phase==SKAARJ_DUCT_GLIMPSE);
        unsigned fog=silhouette?0:object_fog(s->position);
        unsigned type=loaded_map.actors[instance->actor].type;
        int pickup=(type>=ACTOR_HEALTH && type<=ACTOR_WEAPON_POWERUP) ||
                   campaign.role[instance->actor]>=ROLE_FLARE;
        unsigned tint=silhouette?RGB15(1,2,1):RGB15(23,23,23);
        if(!silhouette && lighting.count)
            tint=model_light(&prop_lights[visible_props[i]],&bsp_scene,&lighting,
                             s->position,campaign.ticks,pickup?12:7);
        MeshLight field={.base=tint};
        if(!silhouette && flashes.count){
            int32_t origin[3]={s->position[0],s->position[1]+lift,s->position[2]};
            mesh_lights(&field,&flashes,&bsp_scene,s->position,origin,m->radius*7/4+3,tint);
        }
        glPushMatrix();glTranslate3f32(s->position[0],s->position[1]+lift,s->position[2]);
        if(campaign.role[instance->actor]==ROLE_BODY && s->timer>campaign.ticks){
            unsigned remaining=s->timer-campaign.ticks;
            if(remaining<=10)mesh_rotate(&field,2,(int)remaining*54);
        }
        if(anim->mode==3){
            mesh_rotate(&field,1,anim->rotation[1]/2);mesh_rotate(&field,2,anim->rotation[0]/2);
            mesh_rotate(&field,0,-(anim->rotation[2]/2+(int)((int64_t)campaign.ticks*anim->roll_rate/120)));
        }
        if(loaded_map.actors[instance->actor].type==ACTOR_SKAARJ)mesh_rotate(&field,1,-(s->yaw-loaded_map.actors[instance->actor].data[6]));
        const EnemyMesh *lod=reduced_mesh[visible_props[i]];
        const CharacterStream *stream=lod?&lod->stream:&character_streams[instance->mesh];
        const unsigned short *cmd=stream->data,*end=cmd+stream->words;
        const unsigned char *trim=!lod && backface_masks[instance->mesh] && !silhouette ?
            character_trim(instance,s,points,frame):NULL;
        int last=-1;
        while(cmd<end){
            int key=*cmd++,count=(int16_t)*cmd++;
            unsigned tail=0;
            if(trim){
                int head=*trim++;
                tail=*trim++;
                cmd+=head*2;
                count-=head+(int)tail;
                if(!count)continue;
            }
            if(key!=last){
                prop_material(key>>4,key&15,field.base,fog,silhouette);
                last=key;
            }
            glBegin(count>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
            for(int v=abs(count);v;v--){
                const short *p=points[*cmd++];
                if(field.count && !(key&8))glColor(mesh_color(&field,&flashes,p[0],p[1],p[2]));
                unsigned uv=*cmd++;
                glTexCoord2t16((uv&255)*4,(uv>>8)*4);
                glVertex3v16(p[0],p[1],p[2]);
            }
            glEnd();
            cmd+=tail*2;
        }
        glPopMatrix(1);
    }
}
#endif
#ifdef HAVE_DEBRIS
#include "../prebuilt/wood128.h"
_Static_assert(sizeof(wood_meshes)/sizeof(*wood_meshes)==WOOD_VARIANTS &&
               sizeof(wood_streams)/sizeof(*wood_streams)==WOOD_VARIANTS,"wood variants");
_Static_assert(sizeof(debris_streams)/sizeof(*debris_streams)==DEBRIS_MESH_COUNT,"debris streams");
static int debris_texture_ids[DEBRIS_TEXTURE_COUNT];
static unsigned debris_drawn,debris_points,debris_omitted;
static void debris_init(void) {
    vram_pool_select(VRAM_POOL_MODEL);
    glGenTextures(DEBRIS_TEXTURE_COUNT,debris_texture_ids);
    for(unsigned i=0;i<DEBRIS_TEXTURE_COUNT;i++) {
        const DebrisTexture *t=&debris_textures[i];glBindTexture(0,debris_texture_ids[i]);
        tracked_texture(t->alpha ? GL_RGB8_A5 : GL_RGB256,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,TEXGEN_TEXCOORD,t->pixels,NULL);
        tracked_palette(t->alpha ? 8 : 256,t->palette);
    }
}
/* Freeze the selection before world visibility. Every accepted mesh
 * costs at least one polygon. No simulation runs until after submission. */
static struct { uint16_t index,wood; int scale; } debris_list[DEBRIS_DRAW_LIMIT];
static unsigned debris_count;
static const CampaignDebris *debris_at(unsigned i,CampaignDebris *placed) {
    if(i<32)return &campaign.debris[i];
    unsigned actor=campaign.touch_actors[i-32];
    if(campaign.role[actor]!=ROLE_FLARE || campaign.states[actor].used)return NULL;
    *placed=(CampaignDebris){.kind=6,.life=1,.size=256,.mesh=14};
    for(int j=0;j<3;j++)placed->position[j]=campaign.states[actor].position[j]*65536;
    return placed;
}
static int rabbit_fragment(const CampaignDebris *d){
    return d->kind==3 && ny_ready && d->owner<loaded_map.actor_count &&
           loaded_map.actors[d->owner].type==ACTOR_RABBIT;
}
static void debris_visibility(const int32_t f[3],const int32_t r[3],const int32_t u[3]) {
    debris_count=debris_drawn=debris_points=debris_omitted=0;
    unsigned placed_count=current_map && !ny_ready?campaign.touch_actor_count:0;
    for(unsigned i=0;i<32+placed_count;i++) {
        CampaignDebris placed;
        const CampaignDebris *d=debris_at(i,&placed);
        if(!d || !d->life || d->kind==ACTOR_MOTION || d->mesh>=DEBRIS_MESH_COUNT || d->texture>=DEBRIS_TEXTURE_COUNT)continue;
        int depth=0,side=0,vertical=0;
        for(int j=0;j<3;j++){int delta=d->position[j]/65536-retail_camera.position[j];depth+=f[j]*delta/4096;side+=r[j]*delta/4096;vertical+=u[j]*delta/4096;}
        /* Keep one-based mesh numbers in saves. Older shards can be 10 or 11. */
        unsigned wood=0;
        if(d->kind==CONTAINER_FRAGMENT && d->mesh && d->owner<loaded_map.actor_count &&
           loaded_map.actors[d->owner].data[12])wood=1+(d->mesh-1)%WOOD_VARIANTS;
        int rabbit=rabbit_fragment(d);
        const PropMesh *m=rabbit?&rabbit_chunk:wood?wood_meshes+wood-1:&debris_meshes[d->mesh];
        int scale=(int)((int64_t)d->size*16*loaded_map.unit_scale_q16/DEBRIS_UNIT_SCALE);
        int radius=m->radius*scale/4096;
        if(depth+radius<bsp_scene.near_clip || depth-radius>bsp_scene.far_clip || abs(side)>depth+radius*2 || abs(vertical)>depth+radius*2)continue;
        if(debris_drawn+m->polygons>DEBRIS_DRAW_LIMIT){debris_omitted+=m->polygons;continue;}
        if(!m->polygons)continue;
        debris_drawn+=m->polygons;
        debris_points+=rabbit?rabbit_stream.vertices:wood?wood_streams[wood-1].vertices:debris_streams[d->mesh].vertices;
        debris_list[debris_count].wood=wood;
        debris_list[debris_count].index=(uint16_t)i;
        debris_list[debris_count++].scale=scale;
    }
}
static void debris_draw(void) {
    for(unsigned j=0;j<debris_count;j++) {
        unsigned i=debris_list[j].index;
        int scale=debris_list[j].scale;
        CampaignDebris placed;
        const CampaignDebris *d=debris_at(i,&placed);
        unsigned wood=debris_list[j].wood;
        int rabbit=rabbit_fragment(d);
        const PropMesh *m=rabbit?&rabbit_chunk:wood?wood_meshes+wood-1:&debris_meshes[d->mesh];
        glPushMatrix();glTranslate3f32(d->position[0]/65536,d->position[1]/65536,d->position[2]/65536);
        glRotateYi(-d->yaw);if(d->kind==WALL_CHIP || d->kind==CONTAINER_FRAGMENT || d->kind==2 || d->kind==3 || d->kind==5)glRotateXi(d->pitch);
        glScalef32(scale,scale,scale);
        int fragment=d->kind==CONTAINER_FRAGMENT;
        int texture=rabbit?ny_textures[NY_SKINS]:d->kind==WALL_CHIP?0:fragment?ny_fragment_texture(d->owner,wood):debris_texture_ids[d->texture];
        glBindTexture(0,texture);
        if(fragment && texture)glTexParameter(0,TEXGEN_TEXCOORD);
        int32_t position[3]={d->position[0]/65536,d->position[1]/65536,d->position[2]/65536};
        glColor(d->kind==WALL_CHIP?RGB15(14,13,11):fragment && !texture?RGB15(23,14,7):debris_light(gib_lights,i,d,&bsp_scene,&lighting,&flashes,position,campaign.ticks));
        glPolyFmt(object_fog(position)|POLY_ALPHA(d->kind==2 ? 24 : d->kind==4 ? 25 : 31)|POLY_CULL_NONE|POLY_ID(16+i%8));
        unsigned frame=0;
        if(d->kind==1)frame=(campaign.ticks/10)%m->frames;
        if(d->kind==4)frame=(12-d->life)/2;
        if(d->kind==5 && d->life<=585)frame=DEBRIS_FLARE_OUT_FRAME;
        const short (*positions)[3]=m->positions+frame*m->vertices;
        const CharacterStream *stream=rabbit?&rabbit_stream:wood?wood_streams+wood-1:&debris_streams[d->mesh];
        const unsigned short *cmd=stream->data,*end=cmd+stream->words;
        unsigned bound=0;
        while(cmd<end){
            unsigned glow=*cmd++>>4;
            int count=(int16_t)*cmd++;
            if(glow!=bound){
                glBindTexture(0,glow?prop_texture_for(PROP_FLARE_GLOW):texture);
                bound=glow;
            }
            glBegin(count>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
            /* The reused ceramic shard UVs address a 32px debris skin. */
            int uv_scale=fragment && !wood?2:1+glow;
            for(int v=abs(count);v;v--,cmd+=3){
                const short *p=positions[cmd[0]];
                glTexCoord2t16((int16_t)cmd[1]*uv_scale,(int16_t)cmd[2]*uv_scale);
                glVertex3v16(p[0],p[1],p[2]);
            }
            glEnd();
        }
        glPopMatrix(1);
    }
}
#endif
#ifdef HAVE_WEAPONS
#ifdef HAVE_WEAPON_STRIPS
#include "weapon_strips.h"
#else
#include "weapons.h"
#endif
static unsigned weapon_cost(unsigned weapon) {
#ifdef HAVE_WEAPON_STRIPS
    return weapon ? MAG_COST : PISTOL_COST;
#else
    return weapon_meshes[weapon].polygons*3;
#endif
}
#ifdef HAVE_DISPERSION_ASSETS
#include "dispersion_assets.h"
#define POSE_VERTICES (DISP_VERTICES > MAG_VERTICES ? DISP_VERTICES : MAG_VERTICES)
static FILE *weapon_streams[2];
static short pose_frames[2][POSE_VERTICES][3],last_pose[POSE_VERTICES][3],tween_pose[POSE_VERTICES][3];
static int frame_ids[2]={-1,-1}, pose_weapon=-1;
static unsigned last_serial;
static FILE *open_weapon_stream(const char *path,unsigned vertices,unsigned frames) {
    FILE *stream=fopen(path,"rb");
    unsigned header[4];
    if(stream && (fread(header,4,4,stream)!=4 || header[0]!=0x50575344 ||
                  header[1]!=1 || header[2]!=vertices || header[3]!=frames)){
        fclose(stream);return NULL;
    }
    return stream;
}
static const short (*weapon_frame(unsigned frame,unsigned preserve))[3] {
    const WeaponMesh *mesh=&weapon_meshes[combat.weapon];
    FILE *stream=weapon_streams[combat.weapon];
    if(!stream || frame>=(combat.weapon?MAG_FRAMES:DISP_FRAMES))return mesh->positions;
    for(unsigned i=0;i<2;i++)if(frame_ids[i]==(int)frame)return pose_frames[i];
    unsigned slot=frame_ids[0]==(int)preserve;
    frame_ids[slot]=-1;
    if(fseek(stream,16+frame*mesh->vertices*6,SEEK_SET) ||
       fread(pose_frames[slot],6,mesh->vertices,stream)!=mesh->vertices)return mesh->positions;
    frame_ids[slot]=(int)frame;
    return pose_frames[slot];
}
static __attribute__((target("arm"),noinline)) void weapon_pose(void) {
    unsigned a,b,mix;dispersion_pose(&combat,&a,&b,&mix);
    unsigned count=weapon_meshes[combat.weapon].vertices;
    int changed=pose_weapon!=combat.weapon;
    if(changed){pose_weapon=combat.weapon;frame_ids[0]=frame_ids[1]=-1;}
    if(last_serial!=combat.pose_serial){
        if(!changed)memcpy(tween_pose,last_pose,count*sizeof(*last_pose));
        last_serial=combat.pose_serial;
    }
    const short (*pa)[3]=weapon_frame(a,b),(*pb)[3]=weapon_frame(b,a);
    if(changed)memcpy(tween_pose,pa,count*sizeof(*pa));
    unsigned tween=combat.tween_ticks && combat.anim_ticks<combat.tween_ticks ? combat.anim_ticks*4096/combat.tween_ticks : 4096;
    submit_pose(last_pose,pa,pb,tween_pose,count,(int)mix,(int)tween);
}

#endif
static int weapon_texture_ids[2];
/* Shared staging is only touched during level / weapon setup. */
static uint8_t weapon_pixels64[4096] __attribute__((aligned(4)));
static int weapon_texture(unsigned i) {
    FILE *f=fopen("nitro:/weapons/weapon64.bin","rb");
    if(!f)return 0;
    int ok=!fseek(f,i*4096,SEEK_SET) && fread(weapon_pixels64,4096,1,f)==1;
    fclose(f);
    if(!ok)return 0;
    vram_pool_select(VRAM_POOL_MODEL);
    glGenTextures(1,&weapon_texture_ids[i]);
    glBindTexture(0,weapon_texture_ids[i]);
    if(!tracked_texture(GL_RGB256,64,64,TEXGEN_TEXCOORD,weapon_pixels64,NULL)
       || !tracked_palette(256,weapon_meshes[i].palette)){
        glDeleteTextures(1,&weapon_texture_ids[i]);weapon_texture_ids[i]=0;return 0;
    }
    int w,h;glGetInt(GL_GET_TEXTURE_WIDTH,&w);glGetInt(GL_GET_TEXTURE_HEIGHT,&h);
    weapon_texture_sizes[i*2]=w;weapon_texture_sizes[i*2+1]=h;
    DC_FlushRange(weapon_texture_sizes,sizeof(weapon_texture_sizes));
    return 1;
}
#ifdef HAVE_CAMPAIGN
typedef struct {
    short pose[MAG_VERTICES][3];
#ifdef HAVE_WEAPON_STRIPS
    short stream[MAG_WORDS];
#else
    unsigned short triangles[MAG_POLYGONS][3];
    short uv[MAG_POLYGONS][6];
#endif
    unsigned short palette[256] __attribute__((aligned(4)));
    unsigned char pixels[ASSET_TEXTURE_TEXELS];
} MagModel;
static MagModel *mag_model;
static int mag_sounds[2];
static unsigned mag_retry_tick;
static void release_automag(void) {
    mag_retry_tick=0;
    if(!mag_model)return;
#ifdef HAVE_DISPERSION_ASSETS
    if(weapon_streams[1]){fclose(weapon_streams[1]);weapon_streams[1]=NULL;}
    pose_weapon=-1;
#endif
#ifdef HAVE_AUDIO
    if(mag_sounds[0])mmUnloadEffect(SFX_MAG_SHOT);
    if(mag_sounds[1])mmUnloadEffect(SFX_WEAPON_SELECT);
#endif
    mag_sounds[0]=mag_sounds[1]=0;
#ifdef HAVE_UNREAL_HUD
    if(hud_ready)unreal_mag_hud(0);
#endif
    glDeleteTextures(1,&weapon_texture_ids[1]);weapon_texture_ids[1]=0;
    weapon_texture_sizes[2]=weapon_texture_sizes[3]=0;
    weapon_meshes[1]=(WeaponMesh){.vertices=MAG_VERTICES,.polygons=MAG_POLYGONS};
    free(mag_model);mag_model=NULL;
}
static void acquire_automag(void) {
    if(mag_model)return;
    MagModel *m=malloc(sizeof(*m));
    if(!m)return;
    FILE *f=fopen("nitro:/weapons/automag-model.bin","rb");
    int ok=f && fread(m,1,sizeof(*m),f)==sizeof(*m);
    if(f)fclose(f);
#ifdef HAVE_WEAPON_STRIPS
    /* Validate the external command stream once, before the draw loop. */
    unsigned pos=0,vertices=0,faces=0;
    while(ok && pos+2<=MAG_WORDS){
        int n=m->stream[pos+1];
        unsigned count=abs(n);
        if(m->stream[pos] || count<3 || (n<0 && count%3) || pos+2+3*count>MAG_WORDS){ok=0;break;}
        vertices+=count;faces+=n<0?count/3:count-2;
        pos+=2;
        for(unsigned j=0;j<count;j++,pos+=3)if((unsigned)m->stream[pos]>=MAG_VERTICES)ok=0;
    }
    ok=ok && pos==MAG_WORDS && vertices==MAG_COST && faces==MAG_POLYGONS;
#endif
    if(!ok){free(m);return;}
    weapon_meshes[1]=(WeaponMesh){.positions=m->pose,
#ifndef HAVE_WEAPON_STRIPS
        .triangles=m->triangles,.uv=m->uv,
#endif
        .pixels=m->pixels,.palette=m->palette,.vertices=MAG_VERTICES,.polygons=MAG_POLYGONS};
    if(!weapon_texture(1)){
        weapon_meshes[1]=(WeaponMesh){.vertices=MAG_VERTICES,.polygons=MAG_POLYGONS};free(m);return;
    }
    mag_model=m;
#ifdef HAVE_DISPERSION_ASSETS
    weapon_streams[1]=open_weapon_stream("nitro:/weapons/automag.bin",MAG_VERTICES,MAG_FRAMES);
    if(!weapon_streams[1]){release_automag();return;}
#endif
#ifdef HAVE_UNREAL_HUD
    if(hud_ready && !unreal_mag_hud(1)){release_automag();return;}
#endif
#ifdef HAVE_AUDIO
    mag_sounds[0]=!mmLoadEffect(SFX_MAG_SHOT);
    mag_sounds[1]=!mmLoadEffect(SFX_WEAPON_SELECT);
    if(!mag_sounds[0] || !mag_sounds[1])release_automag();
#endif
}
#endif
static void weapons_init(void) {
#ifndef HAVE_TEXTURES
    texture_banks_init();
#endif
#ifdef HAVE_DISPERSION_ASSETS
    weapon_streams[0]=open_weapon_stream("nitro:/weapons/dispersion.bin",DISP_VERTICES,DISP_FRAMES);
#ifndef HAVE_CAMPAIGN
    weapon_streams[1]=open_weapon_stream("nitro:/weapons/automag.bin",MAG_VERTICES,MAG_FRAMES);
#endif
#endif
    weapon_texture(0);
#ifndef HAVE_CAMPAIGN
    weapon_texture(1);
#endif
}
#ifdef HAVE_SURFACE_DETAIL
static int door_pages[DOOR_PAGES];
static inline void door_coord(const SurfaceDetail *d,const short *uv){
    const unsigned char *a=door_uv64[d->patch];
    int x=uv[0]*a[3],y=uv[1]*a[4];
    int xmax=a[3]*512-1,ymax=a[4]*512-1;
    glTexCoord2t16(a[1]*16+(x<0?0:x>xmax?xmax:x),a[2]*16+(y<0?0:y>ymax?ymax:y));
}
static void detail_release(void) {
    if(!current_map)glDeleteTextures(DOOR_PAGES,door_pages);
    for(unsigned i=DETAIL_DOOR_TEXTURES;i<DETAIL_TEXTURES;i++)if(detail_ids[i])glDeleteTextures(1,&detail_ids[i]);
    detail_uploads=0;
    memset(detail_ids,0,sizeof(detail_ids));
}
static void detail_init(void) {
    if(!current_map){
        vram_pool_select(VRAM_POOL_MAP);
        FILE *f=fopen("nitro:/textures/doors64.bin","rb");
        glGenTextures(DOOR_PAGES,door_pages);
        for(unsigned i=0;i<DOOR_PAGES;i++){
            if(!vx_read(f,125+i,door_pages[i],0,-1,1,0,0)){textures_ready=0;break;}
            remember_binding(door_pages[i]);detail_uploads++;
        }
        if(f)fclose(f);
        for(unsigned i=0;i<DETAIL_DOOR_TEXTURES;i++)detail_ids[i]=door_pages[door_uv64[i][0]];
    }
    FILE *weapon=fopen("nitro:/weapons/weapon64.bin","rb");
    vram_pool_select(VRAM_POOL_MODEL);
    for(unsigned i=DETAIL_DOOR_TEXTURES;i<DETAIL_TEXTURES;i++){
        if(!weapon || fseek(weapon,(i-DETAIL_DOOR_TEXTURES+2)*4096,SEEK_SET) ||
           fread(weapon_pixels64,4096,1,weapon)!=1)break;
        int id;glGenTextures(1,&id);glBindTexture(0,id);
        if(!tracked_texture(GL_RGB256,64,64,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD,weapon_pixels64,NULL)){glDeleteTextures(1,&id);continue;}
        glAssignColorTable(0,weapon_texture_ids[0]);
        detail_ids[i]=id;detail_uploads++;
    }
    if(weapon)fclose(weapon);
    DC_FlushRange(detail_ids,sizeof(detail_ids));
}
static const SurfaceDetail *door_detail(unsigned primitive,int mover) {
    if(current_map)return NULL;
    const SurfaceDetail *d=surface_detail_find(mover?detail_mover:detail_world,mover?DETAIL_MOVER_COUNT:DETAIL_WORLD_COUNT,primitive);
    return d && detail_ids[d->patch] ? d : NULL;
}
#endif

#ifdef HAVE_CAMPAIGN
/* Weapon poses are camera-space presentation meshes with a separate
 * projection. Sample the physical eye-to-muzzle segment in eight steps
 * and use pose depth to interpolate the lighting along the barrel. */
static int weapon_lights(unsigned base,uint16_t colors[9]){
    if(!flashes.count)return 0;
    int32_t tip[3];
    campaign_muzzle(&campaign,&retail_camera,tip);
    const int32_t *eye=retail_camera.position;
    int radius=0;
    for(int k=0;k<3;k++)radius+=abs(tip[k]-eye[k]);
    MeshLight q;
    mesh_lights(&q,&flashes,&bsp_scene,eye,eye,radius,base);
    if(!q.count)return 0;
    for(int i=0;i<=8;i++)
        colors[i]=mesh_color(&q,&flashes,(tip[0]-eye[0])*i/8,
                             (tip[1]-eye[1])*i/8,(tip[2]-eye[2])*i/8);
    return 1;
}
static inline void weapon_vertex_light(const uint16_t colors[9],int z){
    /* The Automag pose bank stores half-scale coordinates. */
    int sample=(-z+(combat.weapon?640:1536))/(combat.weapon?1280:3072);
    glColor(colors[sample<0?0:sample>8?8:sample]);
}
#endif
static __attribute__((target("arm"),noinline)) void weapon_draw(void) {
    weapon_polygons=weapon_vertices=0;
#ifdef HAVE_CAMPAIGN
    if(campaign.dead)return;
#endif
    if (combat.weapon<0 || combat.weapon>1 || !weapon_texture_ids[combat.weapon]) return;
    const WeaponMesh *mesh=&weapon_meshes[combat.weapon];
    weapon_polygons=mesh->polygons+2;weapon_vertices=weapon_cost(combat.weapon)+8;
    if(combat.flash && combat.weapon){weapon_polygons+=2;weapon_vertices+=6;}
    unsigned animation=(unsigned)combat.animation;
    if (animation>3) animation=0;
#ifdef HAVE_DISPERSION_ASSETS
    weapon_pose();
#endif
    m4x4 projection_matrix={{0}};
    projection_matrix.m[0]=floattof32(1.0f);
    projection_matrix.m[5]=floattof32(4.0f/3.0f);
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
    if(hud_ready)projection_matrix.m[5]=floattof32(256.0f/HUD_VIEW_HEIGHT);
#endif
    /* Compress depth into the nearest 5% so the viewmodel stays in front. */
    projection_matrix.m[10]=floattof32(.95f-.05f*8.1f/7.9f);
    projection_matrix.m[11]=-4096;
    projection_matrix.m[14]=floattof32(-.05f*1.6f/7.9f);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadMatrix4x4(&projection_matrix);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
#ifdef HAVE_CAMPAIGN
    glTranslate3f32(weapon_bob_x,weapon_bob_y,0);
#endif
    if(!combat.weapon && combat.charge_ticks) {
        static unsigned jitter=1998;int amount=(int)combat.charge_ticks*286/60;
        jitter=jitter*1664525u+1013904223u;int x=(int)((jitter>>16)&255)*amount/255;
        jitter=jitter*1664525u+1013904223u;int y=(int)((jitter>>16)&255)*amount/255;
        jitter=jitter*1664525u+1013904223u;int z=(int)((jitter>>16)&255)*amount/255;
        glTranslate3f32(x,y,-z);
    }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(0,weapon_texture_ids[combat.weapon]);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(61));
    unsigned tint=RGB15(31,31,31);
#ifdef HAVE_CAMPAIGN
    if(lighting.count)tint=model_light(&view_light,&bsp_scene,&lighting,
                                      retail_camera.position,campaign.ticks,11);
    if(current_map && valley.wet)
        tint=air_color(tint,RGB15(6,16,19),valley.wet,2*DIVE_TICKS);
    uint16_t barrel[9];
    int lit=weapon_lights(tint,barrel);
#endif
    glColor(tint);
#ifdef HAVE_WEAPON_STRIPS
    /* Positive counts are oriented strips, negative counts batch leftovers.
     * Each vertex stores a pose index, skin UV and optional patch UV. */
    const short *cmd=combat.weapon?mag_model->stream:pistol_stream;
    const short *end=cmd+(combat.weapon?MAG_WORDS:sizeof(pistol_stream)/sizeof(short));
    int base=weapon_texture_ids[combat.weapon],bound=base;
    while(cmd<end){
        int patch=*cmd++,n=*cmd++;
        int detail=patch?detail_ids[patch-1]:0;
        int texture=detail?detail:base;
        if(texture!=bound){glBindTexture(0,texture);bound=texture;}
        int stride=patch?5:3,uv=detail?3:1;
        glBegin(n>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
        for(int j=abs(n);j;j--,cmd+=stride){
            const short *p=last_pose[cmd[0]];
            glTexCoord2t16(cmd[uv]*2,cmd[uv+1]*2);
#ifdef HAVE_CAMPAIGN
            if(lit)weapon_vertex_light(barrel,p[2]);
#endif
            glVertex3v16(p[0],p[1],p[2]);
        }
        glEnd();
    }
#else
    glBegin(GL_TRIANGLES);
    int weapon_bound=weapon_texture_ids[combat.weapon];
    for (unsigned at=0;at<mesh->polygons;at++) {
        unsigned i=at;const short *uv;
#ifdef HAVE_SURFACE_DETAIL
        if(!combat.weapon)i=detail_weapon_order[at];
#endif
        uv=mesh->uv[i];int texture=weapon_texture_ids[combat.weapon];
#ifdef HAVE_SURFACE_DETAIL
        if(!combat.weapon && detail_weapon_patch[i]>=0 && detail_ids[detail_weapon_patch[i]]){texture=detail_ids[detail_weapon_patch[i]];uv=detail_weapon_uv[i];}
#endif
        if(texture!=weapon_bound){glEnd();glBindTexture(0,texture);glBegin(GL_TRIANGLES);weapon_bound=texture;}
        for (int j=0;j<3;j++) {
#ifdef HAVE_DISPERSION_ASSETS
        const short *p=last_pose[mesh->triangles[i][j]];
#else
        const short *p=mesh->positions[(mesh->muzzle?animation:0)*mesh->vertices+mesh->triangles[i][j]];
#endif
#ifdef HAVE_CAMPAIGN
        if(lit)weapon_vertex_light(barrel,p[2]);
#endif
        glTexCoord2t16(uv[j*2]*2,uv[j*2+1]*2);
        glVertex3v16(p[0],p[1],p[2]);
    }
    }
    glEnd();
#endif
    glBindTexture(0,0);
    if (combat.flash && combat.weapon) {
        const short *muzzle=mesh->muzzle?mesh->muzzle[animation]:mesh->positions[mag_muzzle_indices[0]];
        int x=muzzle[0],y=muzzle[1],z=muzzle[2]+32;
#ifdef HAVE_DISPERSION_ASSETS
        int sum[3]={0};
        for(unsigned v=0;v<sizeof(mag_muzzle_indices);v++)for(unsigned axis=0;axis<3;axis++)
            sum[axis]+=last_pose[mag_muzzle_indices[v]][axis];
        x=sum[0]/(int)sizeof(mag_muzzle_indices);y=sum[1]/(int)sizeof(mag_muzzle_indices);z=sum[2]/(int)sizeof(mag_muzzle_indices)+32;
#endif
        int radius=combat.weapon ? 320 : 500;
        glColor(combat.weapon ? RGB15(31,25,5) : RGB15(8,24,31));
        glPolyFmt(POLY_ALPHA(25)|POLY_CULL_NONE|POLY_ID(62));
        glBegin(GL_TRIANGLES);
        glVertex3v16(x,y+radius,z); glVertex3v16(x-radius,y-radius/2,z); glVertex3v16(x+radius,y-radius/2,z);
        glVertex3v16(x,y-radius,z); glVertex3v16(x-radius,y+radius/2,z); glVertex3v16(x+radius,y+radius/2,z);
        glEnd();
    }
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
    if(hud_ready){weapon_polygons-=2;weapon_vertices-=8;}
    else
#endif
    {
        /* Keep the reticle at screen centre during weapon sway and charge. */
        glLoadIdentity();
        glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(62));
        glColor(RGB15(24,31,27));
        glBegin(GL_QUADS);
        glVertex3v16(-55,-7,-4096); glVertex3v16(55,-7,-4096); glVertex3v16(55,7,-4096); glVertex3v16(-55,7,-4096);
        glVertex3v16(-7,-55,-4096); glVertex3v16(7,-55,-4096); glVertex3v16(7,55,-4096); glVertex3v16(-7,55,-4096);
        glEnd();
    }
    glPopMatrix(1);
    glMatrixMode(GL_PROJECTION); glPopMatrix(1);
    glMatrixMode(GL_MODELVIEW);
}
#if defined(HAVE_AUDIO) && defined(HAVE_CAMPAIGN)
static mm_sfxhand disp_charge_handle,disp_fly_handle;
static unsigned disp_fly_started;
static int disp_fly_loaded,disp_power_loaded=-1;
static unsigned disp_power_until;
static mm_sfxhand disp_power_handle;
static void dispersion_audio(void) {
    unsigned flags=combat.sound_flags;combat.sound_flags=0;
    if(disp_power_loaded>=0 && campaign.ticks>=disp_power_until){mmEffectCancel(disp_power_handle);mmUnloadEffect((unsigned)disp_power_loaded);disp_power_loaded=-1;}
    /* DS Maxmod has no mmEffectActive; refresh the 1.643-second sample. */
    if(disp_fly_handle && campaign.ticks-disp_fly_started>=96){mmEffectCancel(disp_fly_handle);disp_fly_handle=0;}
    if((!combat.charge_ticks || combat.weapon!=0 || retail_camera.paused) && disp_charge_handle){mmEffectCancel(disp_charge_handle);disp_charge_handle=0;}
    if(flags&DISP_SOUND_SELECT)mmEffect(SFX_DISP_SELECT);
    if(flags&DISP_SOUND_CHARGE)disp_charge_handle=mmEffect(SFX_DISP_CHARGE);
    if(flags&(DISP_SOUND_PRIMARY|DISP_SOUND_ALT)){
        mm_sound_effect effect={.id=SFX_DISP_SHOT,.rate=(mm_hword)(flags&DISP_SOUND_PRIMARY ? 1229 : 1024),.handle=0,.volume=255,.panning=128};mmEffectEx(&effect);
    }
    const unsigned power_sounds[]={SFX_DISP_POWER1,SFX_DISP_POWER2,SFX_DISP_POWER3,SFX_DISP_POWER4};
    for(unsigned i=0;i<4;i++)if(flags&(DISP_SOUND_POWER1<<i)){
        if(disp_power_loaded>=0){mmEffectCancel(disp_power_handle);mmUnloadEffect((unsigned)disp_power_loaded);}
        disp_power_loaded=(int)power_sounds[i];mmLoadEffect(power_sounds[i]);disp_power_handle=mmEffect(power_sounds[i]);disp_power_until=campaign.ticks+150;
    }
    if(campaign.ticks%6 && !flags)return;
    int volume=0,pan=128;
    if(!retail_camera.paused)for(unsigned i=0;i<12;i++)if(campaign.projectiles[i].life){
        int64_t d=0;int32_t delta[3],f[3],r[3],u[3];scene_axes(&retail_camera,f,r,u);
        for(int j=0;j<3;j++){delta[j]=campaign.projectiles[i].position[j]/65536-retail_camera.position[j];d+=(int64_t)delta[j]*delta[j];}
        int radius=(int)((int64_t)campaign_player.scale*250/65536),distance=(int)sqrt64((uint64_t)d);if(radius<1 || distance>=radius)continue;
        int v=218*(radius-distance)/radius;if(v>volume){volume=v;int side=0;for(int j=0;j<3;j++)side+=r[j]*delta[j]/4096;pan=128+(distance?side*96/distance:0);}
    }
    if(volume && !disp_fly_handle){if(!disp_fly_loaded){mmLoadEffect(SFX_DISP_FLY);disp_fly_loaded=1;}mm_sound_effect effect={.id=SFX_DISP_FLY,.rate=1024,.handle=0,.volume=(mm_byte)volume,.panning=(mm_byte)pan};disp_fly_handle=mmEffectEx(&effect);disp_fly_started=campaign.ticks;}
    if(disp_fly_handle){if(!volume){mmEffectCancel(disp_fly_handle);disp_fly_handle=0;}else{mmEffectVolume(disp_fly_handle,(unsigned)volume);mmEffectPanning(disp_fly_handle,(unsigned)pan);}}
    if(!volume && disp_fly_loaded){mmUnloadEffect(SFX_DISP_FLY);disp_fly_loaded=0;}
}
#endif
#endif
#ifdef HAVE_BSP
static int effect_texture,effect_texture_ready;
static unsigned fx_limit=FX_LIMIT;
static unsigned fx_polygons,fx_vertices,fx_omitted;
static int fx_reserve(unsigned polys,unsigned vertices){if(fx_polygons+polys>fx_limit || fx_vertices+vertices>224){fx_omitted+=polys;return 0;}fx_polygons+=polys;fx_vertices+=vertices;return 1;}
static void effects_init(void) {
    vram_pool_select(VRAM_POOL_EFFECT);
#if !defined(HAVE_TEXTURES) && !defined(HAVE_WEAPONS)
    texture_banks_init();
#endif
    static unsigned char pixels[64*64] __attribute__((aligned(4)));
    static unsigned short palette[8] __attribute__((aligned(4)));
    for (int i=0;i<8;i++) palette[i]=RGB15(31,31,31);
    for (int y=0;y<64;y++) for (int x=0;x<64;x++) {
        int dx=2*x-63,dy=2*y-63,d=dx*dx+dy*dy;
        int alpha=d>=3969 ? 0 : (3969-d)*31/3969;
        pixels[y*64+x]=(unsigned char)(alpha<<3);
    }
    glGenTextures(1,&effect_texture);
    glBindTexture(0,effect_texture);
    effect_texture_ready=tracked_texture(GL_RGB8_A5,64,64,TEXGEN_TEXCOORD,pixels,NULL) && tracked_palette(8,palette);
#ifdef HAVE_CAMPAIGN
    if(effect_texture_ready){
        int id;
        horizon_pixels(pixels);
        glGenTextures(1,&id);
        glBindTexture(0,id);
        if(tracked_texture(GL_RGB8_A5,8,64,TEXGEN_TEXCOORD,pixels,NULL) &&
           glAssignColorTable(0,effect_texture))horizon_texture=id;
        else glDeleteTextures(1,&id);
    }
#endif
    glEnable(GL_TEXTURE_2D);
    glBindTexture(0,0);
}
static void effect_quad(const int32_t position[3], int radius, int color) {
    int32_t f[3],r[3],u[3];
    scene_axes(&retail_camera,f,r,u);
    int32_t depth=0;
    for (int j=0;j<3;j++) depth+=f[j]*(position[j]-retail_camera.position[j])/4096;
    if (depth<bsp_scene.near_clip) return;
    if(!fx_reserve(1,4))return;
    int max_radius=depth/16;
    if (max_radius<1) max_radius=1;
    if (radius>max_radius) radius=max_radius;
    glBindTexture(0,effect_texture_ready ? effect_texture : 0);
    glColor(color);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(60));
    const int signs[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
    glBegin(GL_QUADS);
    for (int i=0;i<4;i++) {
        int32_t p[3];
        for (int j=0;j<3;j++) p[j]=position[j]+(r[j]*signs[i][0]+u[j]*signs[i][1])*radius/4096;
        glTexCoord2t16(signs[i][0]>0 ? 1024 : 0,signs[i][1]>0 ? 0 : 1024);
        glVertex3v16((int16_t)p[0],(int16_t)p[1],(int16_t)p[2]);
    }
    glEnd();
}
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
#include "vortex_effects.h"
static int explosion_ids[EXPLOSION_FRAMES],blue_ids[BLUE_FRAMES],smoke_ids[SMOKE_FRAMES],smoke_alt_ids[SMOKE_ALT_FRAMES],blast_alt_ids[BLAST_ALT_FRAMES];
static void sprite_set_init(int ids[8],const unsigned char pixels[][ASSET_TEXTURE_TEXELS],const unsigned short *palette);
#ifdef HAVE_DISPERSION_ASSETS
static int disp_bolt_ids[10][2],disp_hit_ids[3][8],disp_power_skin,disp_power_ids[2];
static uint16_t visible_powerups[16];static unsigned powerup_count,powerup_polygons,powerup_vertices;
static void dispersion_effects_init(void) {
    for(unsigned t=0;t<10;t++){glGenTextures(2,disp_bolt_ids[t]);for(unsigned f=0;f<2;f++){glBindTexture(0,disp_bolt_ids[t][f]);tracked_texture(GL_RGB8_A5,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD,disp_fx_pixels[t][f],NULL);if(!f)tracked_palette(8,disp_fx_palettes[t]);else glAssignColorTable(0,disp_bolt_ids[t][0]);}}
    for(unsigned t=0;t<3;t++)sprite_set_init(disp_hit_ids[t],disp_hit_pixels[t],disp_hit_palettes[t]);
    vram_pool_select(VRAM_POOL_MODEL);
    glGenTextures(1,&disp_power_skin);glBindTexture(0,disp_power_skin);tracked_texture(GL_RGB256,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,TEXGEN_TEXCOORD,disp_power_pixels,NULL);tracked_palette(256,disp_power_palette);
    vram_pool_select(VRAM_POOL_EFFECT);
    glGenTextures(2,disp_power_ids);for(unsigned f=0;f<2;f++){glBindTexture(0,disp_power_ids[f]);tracked_texture(GL_RGB8_A5,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,TEXGEN_TEXCOORD,disp_power_glow[f],NULL);if(!f)tracked_palette(8,disp_power_glow_palette);else glAssignColorTable(0,disp_power_ids[0]);}
}
static void powerups_visibility(unsigned budget,unsigned vertices) {
    powerup_count=powerup_polygons=powerup_vertices=0;int32_t f[3],r[3],u[3];scene_axes(&retail_camera,f,r,u);
    for(unsigned i=0;i<loaded_map.actor_count && powerup_count<16;i++)if(loaded_map.actors[i].type==ACTOR_WEAPON_POWERUP && campaign.states[i].enabled && !campaign.states[i].used) {
        int depth=0,side=0,vertical=0;for(int j=0;j<3;j++){int d=campaign.states[i].position[j]-retail_camera.position[j];depth+=f[j]*d;side+=r[j]*d;vertical+=u[j]*d;}
        int margin=80*loaded_map.unit_scale_q16/65536*4096;
        if(RENDER_CPU_CULL && (depth+margin<bsp_scene.near_clip*4096 || depth-margin>bsp_scene.far_clip*4096 || abs(side)>depth+margin || abs(vertical)>depth+margin))continue;
        if(powerup_polygons+DISP_POWER_POLYGONS>budget || powerup_vertices+power_stream.vertices>vertices)continue;
        visible_powerups[powerup_count++]=(uint16_t)i;powerup_polygons+=DISP_POWER_POLYGONS;powerup_vertices+=power_stream.vertices;
    }
}
static void powerups_draw(void) {
    for(unsigned n=0;n<powerup_count;n++) {
        unsigned actor=visible_powerups[n],frame=(campaign.ticks/5)%20;const int32_t *position=campaign.states[actor].position;int last=-1;
        glEnable(GL_TEXTURE_2D);glColor(RGB15(31,31,31));
        const unsigned short *cmd=power_stream.data,*end=cmd+power_stream.words;
        const short (*points)[3]=disp_power_points+frame*DISP_POWER_VERTICES;
        while(cmd<end){
            int material=*cmd++>>4,count=(int16_t)*cmd++;
            if(material!=last){
                last=material;
                glBindTexture(0,material?disp_power_skin:disp_power_ids[(campaign.ticks/6)%2]);
                glTexParameter(0,TEXGEN_TEXCOORD);
                glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(material?0:22));
            }
            glBegin(count>0?GL_TRIANGLE_STRIP:GL_TRIANGLES);
            for(int j=abs(count);j;j--,cmd+=3){
                const short *p=points[cmd[0]];
                glTexCoord2t16((int16_t)cmd[1],(int16_t)cmd[2]);
                glVertex3v16(position[0]+(int)((int64_t)p[0]*loaded_map.unit_scale_q16/(64*65536)),
                             position[1]+(int)((int64_t)p[2]*loaded_map.unit_scale_q16/(64*65536)),
                             position[2]-(int)((int64_t)p[1]*loaded_map.unit_scale_q16/(64*65536)));
            }
            glEnd();
        }
    }
}
#endif
static void sprite_set_init(int ids[8],const unsigned char pixels[][ASSET_TEXTURE_TEXELS],const unsigned short *palette) {
    glGenTextures(8,ids);
    for(int i=0;i<8;i++){glBindTexture(0,ids[i]);tracked_texture(GL_RGB8_A5,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,TEXGEN_TEXCOORD,pixels[i],NULL);if(!i)tracked_palette(8,palette);else glAssignColorTable(0,ids[0]);}
}
static void sprite_file_init(int *ids,int frames,FILE *stream,unsigned offset,const unsigned short *palette) {
    unsigned char pixels[ASSET_TEXTURE_TEXELS] __attribute__((aligned(4)));
    if(fseek(stream,(long)offset,SEEK_SET)){textures_ready=0;return;}
    glGenTextures(frames,ids);
    for(int i=0;i<frames;i++){
        if(fread(pixels,1,sizeof(pixels),stream)!=sizeof(pixels)){textures_ready=0;break;}
        glBindTexture(0,ids[i]);tracked_texture(GL_RGB8_A5,ASSET_TEXTURE_SIZE,ASSET_TEXTURE_SIZE,TEXGEN_TEXCOORD,pixels,NULL);
        if(!i)tracked_palette(8,palette);else glAssignColorTable(0,ids[0]);
    }
}
static int bubble_id;
static void bubble_texture(void){
    /* Small A5I3 sprite with a transparent centre and an off-axis glint. */
    static const unsigned short pal[8]={0,RGB15(11,20,22),RGB15(19,27,30),RGB15(31,31,31)};
    unsigned char pixels[256] __attribute__((aligned(4)));
    for(int y=0;y<16;y++)for(int x=0;x<16;x++){
        int dx=2*x-15,dy=2*y-15,d=dx*dx+dy*dy;
        int glint=(dx+6)*(dx+6)+(dy+8)*(dy+8)<18;
        pixels[16*y+x]=d>225?0:glint?251:d>162?146:d>110?65:17;
    }
    glGenTextures(1,&bubble_id);glBindTexture(0,bubble_id);
    tracked_texture(GL_RGB8_A5,16,16,TEXGEN_TEXCOORD,pixels,NULL);
    tracked_palette(8,pal);
}
static void world_effects_init(void) {
    vram_pool_select(VRAM_POOL_EFFECT);
    FILE *stream=fopen("nitro:/textures/effects.bin","rb");
    if(stream){sprite_file_init(explosion_ids,EXPLOSION_FRAMES,stream,EXPLOSION_TEXTURE_OFFSET,explosion_palette);sprite_file_init(blue_ids,BLUE_FRAMES,stream,BLUE_TEXTURE_OFFSET,blue_palette);sprite_file_init(smoke_ids,SMOKE_FRAMES,stream,SMOKE_TEXTURE_OFFSET,smoke_palette);
        sprite_file_init(smoke_alt_ids,SMOKE_ALT_FRAMES,stream,SMOKE_ALT_TEXTURE_OFFSET,smoke_alt_palette);
        sprite_file_init(blast_alt_ids,BLAST_ALT_FRAMES,stream,BLAST_ALT_TEXTURE_OFFSET,blast_alt_palette);fclose(stream);}
    else textures_ready=0;
#ifdef HAVE_DISPERSION_ASSETS
    dispersion_effects_init();
#endif
    bubble_texture();
}
/* DS fog is applied after blending. A translucent polygon without
 * POLY_FOG clears the destination fog bit even at near-zero coverage. */
typedef struct {
    int32_t p[3];
    int radius,texture,alpha,color,size;
    unsigned fog,id;
} BlendSprite;
static BlendSprite sprites[FX_LIMIT-FX_BASE];
static BlendEntry blends[BLEND_CAP];
static unsigned blend_count,sprite_count;
static int32_t blend_f[3],blend_r[3],blend_u[3];
static int blend_depth(const int32_t p[3]){
    int dot=0;
    for(int k=0;k<3;k++)dot+=(p[k]-retail_camera.position[k])*blend_f[k];
    return dot/4096;
}
/* Each admitted FX polygon owns a distinct ID in 8..59. Reusing the
 * last translucent ID at a pixel suppresses the next blend on DS. */
static void sprite_quad(const int32_t p[3],int radius,int texture,int alpha,int color,int size,unsigned fog){
    int depth=blend_depth(p);
    if(depth<bsp_scene.near_clip || depth>bsp_scene.far_clip || alpha<=0 || !fx_reserve(1,4))return;
    sprites[sprite_count]=(BlendSprite){{p[0],p[1],p[2]},radius,texture,alpha,color,size,fog,8+fx_polygons-FX_BASE-1};
    blend_insert(blends,blend_count++,(BlendEntry){depth,sprite_count++,UINT16_MAX});
}
static void emit_sprite(const BlendSprite *sprite){
    const int32_t *p=sprite->p,*r=blend_r,*u=blend_u;
    int radius=sprite->radius,texture=sprite->texture,color=sprite->color,size=sprite->size;
    unsigned alpha=sprite->alpha,polygon_id=sprite->id,fog=sprite->fog;
    glEnable(GL_TEXTURE_2D);glBindTexture(0,texture);glColor(color);glPolyFmt(fog|POLY_ALPHA(alpha)|POLY_CULL_NONE|POLY_ID(polygon_id));
    const int signs[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};glBegin(GL_QUADS);
    for(int k=0;k<4;k++){int32_t q[3];for(int j=0;j<3;j++)q[j]=p[j]+(r[j]*signs[k][0]+u[j]*signs[k][1])*radius/4096;glTexCoord2t16(signs[k][0]>0?size*16:0,signs[k][1]>0?0:size*16);glVertex3v16((int16_t)q[0],(int16_t)q[1],(int16_t)q[2]);}glEnd();
}
static void colored_sprite(const int32_t p[3],int radius,int texture,int alpha,int color){
    sprite_quad(p,radius,texture,alpha,color,ASSET_TEXTURE_SIZE,object_fog(p));
}
static void world_sprite(const int32_t p[3],int radius,int texture,int alpha) {
    colored_sprite(p,radius,texture,alpha,RGB15(31,31,31));
}
enum { BLEND_BOLT=0x8000, BLEND_RING=0x4000 };
#ifdef HAVE_DISPERSION_ASSETS
static void emit_bolt(const CampaignProjectile *bolt,int full,unsigned id){
    unsigned stage=(bolt->charged>>1)&7;
    if(stage>4)stage=0;
    int32_t p[3];
    for(int j=0;j<3;j++)p[j]=bolt->position[j]/65536;
    SceneCamera direction={.yaw=(int)(atan2((double)bolt->velocity[0],(double)-bolt->velocity[2])*5215.189175),.pitch=(int)(atan2((double)bolt->velocity[1],hypot((double)bolt->velocity[0],(double)bolt->velocity[2]))*5215.189175)};
    int32_t f[3],r[3],u[3];scene_axes(&direction,f,r,u);unsigned scale=(bolt->charged>>8)&1023;if(!scale)scale=205;
    glEnable(GL_TEXTURE_2D);glColor(RGB15(31,31,31));glPolyFmt(object_fog(p)|POLY_ALPHA(28)|POLY_CULL_NONE|POLY_ID(id));
    for(unsigned t=0;t<DISP_BOLT_POLYGONS;t++){
        if(!full && disp_bolt_material[t])continue;
        glBindTexture(0,disp_bolt_ids[stage*2+disp_bolt_material[t]][(campaign.ticks/6)%2]);glTexParameter(0,GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T|TEXGEN_TEXCOORD);glBegin(GL_TRIANGLES);
        for(int v=0;v<3;v++){const short *a=disp_bolt_points[disp_bolt_triangles[t][v]];int32_t q[3];for(int j=0;j<3;j++)q[j]=p[j]+(int)(((int64_t)f[j]*a[0]+(int64_t)r[j]*a[1]+(int64_t)u[j]*a[2])*loaded_map.unit_scale_q16*scale/(4096LL*64*65536*256));glTexCoord2t16(disp_bolt_uv[t][v*2],disp_bolt_uv[t][v*2+1]);glVertex3v16(q[0],q[1],q[2]);}glEnd();
    }
}
#endif
static void emit_ring(const CampaignEffect *e,unsigned id){
    const int32_t *p=e->position;
    /* A flat expanding octagon stays on the surface as the eye turns. */
    static const int circle[9][2]={{256,0},{181,181},{0,256},{-181,181},{-256,0},{-181,-181},{0,-256},{181,-181},{256,0}};
    int outer=(int)((int64_t)(30-e->life)*loaded_map.unit_scale_q16/65536);
    glBindTexture(0,0);glColor(RGB15(18,23,26));glPolyFmt(object_fog(p)|POLY_ALPHA(e->life/2+1)|POLY_CULL_NONE|POLY_ID(id));
    glBegin(GL_QUADS);
    for(unsigned n=0;n<8;n++)for(unsigned k=0;k<4;k++){
        const int *dir=circle[n+(k==1 || k==2)];int r=k<2?outer:outer*4/5;
        glVertex3v16(p[0]+dir[0]*r/256,p[1],p[2]+dir[1]*r/256);
    }
    glEnd();
}
#include "../prebuilt/tentacle134/spike.h"
enum { STING_FACES=4 };
static volatile unsigned sting_drawn,sting_missed;
static int draw_sting(const CampaignProjectile *shot,const int32_t *p){
    if(!ny_ready || !ny_bank || !ny_bank->spike_texture ||
       fx_polygons+STING_FACES>fx_limit || fx_vertices+12>224)return 0;
    int x=shot->velocity[0]/4096,y=shot->velocity[1]/4096,z=shot->velocity[2]/4096;
    int h=(int)sqrt((double)(x*x+z*z)),len=(int)sqrt((double)(x*x+y*y+z*z));
    if(!len || !fx_reserve(STING_FACES,12))return 0;
    int forward[3]={x*256/len,y*256/len,z*256/len};
    int right[3]={h?-z*256/h:256,0,h?x*256/h:0};
    int up[3]={-right[2]*forward[1]/256,h*256/len,right[0]*forward[1]/256};
    int v[4][3];
    for(int i=0;i<4;i++)for(int k=0;k<3;k++)
        v[i][k]=p[k]+(spike_point[i][0]*forward[k]+spike_point[i][1]*right[k]+
                      spike_point[i][2]*up[k])/256;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(0,ny_bank->spike_texture);
    glTexParameter(0,TEXGEN_TEXCOORD);
    glColor(RGB15(31,31,31));
    glPolyFmt(object_fog(p)|POLY_ALPHA(31)|POLY_CULL_NONE);
    glBegin(GL_TRIANGLES);
    for(int i=0;i<4;i++)for(int j=0;j<3;j++){
        const unsigned char *t=spike_face[i][j];
        glTexCoord2t16(t[1]*4,t[2]*4);
        glVertex3v16(v[t[0]][0],v[t[0]][1],v[t[0]][2]);
    }
    glEnd();
    return 1;
}
static void world_effects_draw(void) {
    /* Six enemy slots cost at most 24 polygons and 72 vertices. Submit
     * the unlit PC mesh before dispersion bolts can consume the FX pool. */
    for(unsigned i=0;i<12;i++){
        const CampaignProjectile *shot=campaign.projectiles+i;
        if(!shot->life || shot->charged!=NY_STING)continue;
        int32_t p[3];
        for(int k=0;k<3;k++)p[k]=shot->position[k]/65536;
        if(draw_sting(shot,p))sting_drawn++;
        else sting_missed++;
    }
#ifdef HAVE_DISPERSION_ASSETS
    for(unsigned i=0;i<12;i++)if(campaign.projectiles[i].life){
        const CampaignProjectile *bolt=&campaign.projectiles[i];
        int32_t p[3];for(int j=0;j<3;j++)p[j]=bolt->position[j]/65536;
        if(bolt->charged==NY_STING)continue;
        if(bolt->charged&(NY_ROCKET|NY_STING)){
            int fire=(bolt->charged&NY_ROCKET);
            colored_sprite(p,fire?10:7,fire?explosion_ids[0]:blue_ids[0],29,
                           fire?RGB15(31,24,16):RGB15(15,24,31));
            continue;
        }
        unsigned count=DISP_BOLT_POLYGONS;
        int full=fx_polygons+count<=fx_limit;
        if(!full){
            count=0;
            for(unsigned t=0;t<DISP_BOLT_POLYGONS;t++)count+=!disp_bolt_material[t];
        }
        unsigned id=8+fx_polygons-FX_BASE;
        if(fx_reserve(count,count*3))
            blend_insert(blends,blend_count++,(BlendEntry){blend_depth(p),i,BLEND_BOLT|id|(full?64:0)});
    }
#endif
    for(unsigned pass=0;pass<2;pass++)for(unsigned i=0;i<32;i++){
        const CampaignEffect *e=&campaign.effects[i];if(!e->life)continue;
        if(!!(e->kind&0x10000)!=pass)continue;
        int32_t p[3];memcpy(p,e->position,sizeof(p));int radius=(int)((int64_t)loaded_map.unit_scale_q16*e->size*24/(65536*256));
#ifdef HAVE_DISPERSION_ASSETS
        if(e->kind&0x10000) {
            unsigned stage=(e->kind>>8)&7;if(stage>4)stage=0;unsigned age=15-e->life,phase=age*27*4096/600;
            unsigned samples=fx_polygons+4<=fx_limit ? 4 : 1;
            for(unsigned k=0;k<samples;k++){
                unsigned vertex=k*DISP_SPARK_VERTICES/4;const short *a=disp_spark_points[vertex],*b=disp_spark_points[DISP_SPARK_VERTICES+vertex];int32_t q[3];int local[3];for(int j=0;j<3;j++)local[j]=a[j]+(b[j]-a[j])*(int)phase/4096;
                int angle=(e->kind>>17)&32767,cs=cosLerp(angle),sn=sinLerp(angle);int x=(local[0]*cs-local[2]*sn)/4096,z=(local[0]*sn+local[2]*cs)/4096;
                q[0]=p[0]+(int)((int64_t)x*e->size*loaded_map.unit_scale_q16/(256LL*256*65536));q[1]=p[1]+(int)((int64_t)z*e->size*loaded_map.unit_scale_q16/(256LL*256*65536));q[2]=p[2]-(int)((int64_t)local[1]*e->size*loaded_map.unit_scale_q16/(256LL*256*65536));
                world_sprite(q,(int)((int64_t)32*e->size*loaded_map.unit_scale_q16/(256*65536)),disp_bolt_ids[stage*2][(campaign.ticks/6)%2],(int)e->life*26/15);
            }continue;
        }
        if((e->kind&255)==ACTOR_DISPERSION) {
            unsigned stage=(e->kind>>8)&7,frame=(24-e->life)/3;if(frame>7)continue;int texture=stage ? disp_hit_ids[stage==1?0:stage==2?1:2][frame] : blue_ids[(24-e->life)*BLUE_FRAMES/24];
            world_sprite(p,(int)((int64_t)32*e->size*loaded_map.unit_scale_q16/(256*65536)),texture,28);continue;
        }
#endif
        if(e->kind==FX_STING_SPARK){
            colored_sprite(p,radius,explosion_ids[(10-e->life)/2],e->life*3,RGB15(31,28,16));
            continue;
        }
        if(e->kind==FX_PUFF){
            unsigned age=24-e->life;
            p[1]+=(int)((int64_t)age*loaded_map.unit_scale_q16*50/(65536*60));
            colored_sprite(p,radius*(int)(12+age)/20,smoke_ids[age*SMOKE_FRAMES/24],
                           (int)e->life,RGB15(24,24,24));
        }else if(e->kind==FX_BUBBLE){
            int rad=(int)(e->size*loaded_map.unit_scale_q16/65536);
            if(rad<1)rad=1;
            sprite_quad(p,rad,bubble_id,e->life<24?e->life:24,RGB15(31,31,31),16,object_fog(p));
        }else if(e->kind==FX_RING) {
            unsigned id=8+fx_polygons-FX_BASE;
            if(fx_reserve(8,32))
                blend_insert(blends,blend_count++,(BlendEntry){blend_depth(p),i,BLEND_RING|id});
        } else if(e->kind==ACTOR_SMOKE || e->kind==FX_BLACK_SMOKE || e->kind==FX_SMOKE_ALT) {
            unsigned age=90-e->life,frame=age*(e->kind==ACTOR_SMOKE?SMOKE_FRAMES:SMOKE_ALT_FRAMES)/90;
            p[1]+=(int)((int64_t)age*loaded_map.unit_scale_q16*75/(65536*60));
            colored_sprite(p,radius*(int)(60+age)/100,(e->kind==ACTOR_SMOKE?smoke_ids:smoke_alt_ids)[frame],
                (int)(e->life*(e->kind==FX_BLACK_SMOKE?24:20)/90)+1,e->kind==FX_BLACK_SMOKE?RGB15(5,5,5):RGB15(31,31,31));
        } else {
            unsigned age=(e->kind==FX_BLAST_CHILD?24:42)-e->life,frame=age/3;
            if(frame<8){
                int size=radius*(int)(age<6?28+age*4:52-(age-6))/40;
                int alpha=age<=12?31:30-(int)(age-12)*2;
                int texture=(e->kind==FX_BLAST_ALT || e->kind==FX_BLAST_CHILD?blast_alt_ids:explosion_ids)[frame];
                if(inside_shaft && e->kind!=FX_BLAST_CHILD && campaign_zone(&bsp_scene,p)==VORTEX_SHAFT){
                    /* Keep the native A5 coverage and depth test. Smoke
                     * and child sparks still receive the local haze. */
                    sprite_quad(p,size*5/4,texture,alpha,RGB15(31,31,31),ASSET_TEXTURE_SIZE,0);
                }else world_sprite(p,size,texture,alpha);
            }
        }
    }
#ifndef HAVE_DISPERSION_ASSETS
    for(unsigned i=0;i<12;i++)if(campaign.projectiles[i].life && campaign.projectiles[i].charged!=NY_STING){int32_t p[3];for(int j=0;j<3;j++)p[j]=campaign.projectiles[i].position[j]/65536;effect_quad(p,(int)((int64_t)loaded_map.unit_scale_q16*5/65536),RGB15(7,23,31));}
#endif
}
#endif
static void effects_draw(void) {
    if (combat.impact_life && (combat.weapon || !combat.beam_life)) {
        int32_t position[3];
        for (int j=0;j<3;j++) position[j]=combat.impact.position[j]+combat.impact.normal[j]*bsp_scene.step/16384;
        int life=combat.impact_life;
        int color=combat.weapon ? RGB15(31*life/18,20*life/18,3*life/18) : RGB15(6*life/18,22*life/18,31*life/18);
        effect_quad(position,bsp_scene.step*(life/6+1),color);
    }
    if (!combat.weapon && combat.beam_life) {
        int32_t position[3];
        for (int j=0;j<3;j++) position[j]=combat.origin[j]+(combat.end[j]-combat.origin[j])*(9-combat.beam_life)/9;
        effect_quad(position,bsp_scene.step*3,RGB15(7,23,31));
    }
}
#endif

static void vertex(float x, float y, float z) {
    glVertex3v16(floattov16(x-6),floattov16(y),floattov16(z-6));
}
static void quad(float x, float z, int side, int color) {
    glColor(color);
    glBegin(GL_QUADS);
    if (side==0) {
        vertex(x,0,z); vertex(x+1,0,z); vertex(x+1,1.6f,z); vertex(x,1.6f,z);
    } else if (side==1) {
        vertex(x,0,z+1); vertex(x+1,0,z+1); vertex(x+1,1.6f,z+1); vertex(x,1.6f,z+1);
    } else if (side==2) {
        vertex(x,0,z); vertex(x,0,z+1); vertex(x,1.6f,z+1); vertex(x,1.6f,z);
    } else {
        vertex(x+1,0,z); vertex(x+1,0,z+1); vertex(x+1,1.6f,z+1); vertex(x+1,1.6f,z);
    }
    glEnd();
}
static void render(const World *w) {
    glBindTexture(0,0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(w->x-6,.65f,w->z-6,
              w->x-6+sinf(w->yaw)*cosf(w->pitch),.65f+sinf(w->pitch),
              w->z-6-cosf(w->yaw)*cosf(w->pitch),0,1,0);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE);
    for (int z=0;z<MAP_SIZE;z++) for (int x=0;x<MAP_SIZE;x++) {
        if (!world_solid(x,z)) {
            glColor((x+z)&1 ? RGB15(5,8,9) : RGB15(7,10,11));
            glBegin(GL_QUADS);
            vertex(x,0,z); vertex(x+1,0,z); vertex(x+1,0,z+1); vertex(x,0,z+1);
            glEnd();
            continue;
        }
        int tint=((x+z)&1)*3;
        if (!world_solid(x,z-1)) quad(x,z,0,RGB15(12+tint,15+tint,18+tint));
        if (!world_solid(x,z+1)) quad(x,z,1,RGB15(10+tint,13+tint,16+tint));
        if (!world_solid(x-1,z)) quad(x,z,2,RGB15(8+tint,11+tint,14+tint));
        if (!world_solid(x+1,z)) quad(x,z,3,RGB15(9+tint,12+tint,15+tint));
    }
    for (int i=0;i<BEACONS;i++) if (!(w->collected & (1u<<i))) {
        float x=beacons[i].x,z=beacons[i].z;
        glColor(RGB15(5,31,23));
        glBegin(GL_TRIANGLES);
        vertex(x-.2f,.25f,z); vertex(x+.2f,.25f,z); vertex(x,1.1f,z);
        vertex(x,.25f,z-.2f); vertex(x,.25f,z+.2f); vertex(x,1.1f,z);
        glEnd();
    }
    glFlush(0);
}
static void hud(const World *w) {
    printf("\x1b[0;0HUNREAL DS / PLATFORM PROTOTYPE\n");
    printf("Original level - no Unreal data\n\n");
    for (int z=0;z<MAP_SIZE;z++) {
        for (int x=0;x<MAP_SIZE;x++) {
            char c=level[z][x];
            for (int i=0;i<BEACONS;i++)
                if (!(w->collected&(1u<<i)) && (int)beacons[i].x==x && (int)beacons[i].z==z) c='*';
            if (x==(int)w->x && z==(int)w->z) c='@';
            putchar(c);
        }
        putchar('\n');
    }
    int n=!!(w->collected&1)+!!(w->collected&2)+!!(w->collected&4);
    printf("\nSignals %d/3. Return to spawn.\n",n);
    printf("D-pad move   L/R turn\nTouch drag aim   START pause\nSELECT restart   A tables\nX: retail BSP viewer\n");
    printf("%-30s",w->won ? "COMPLETE! SELECT to restart" : w->paused ? "PAUSED" : "Explore the test chamber");
}
static void package_hud(void) {
    printf("\x1b[0;0HUE200 PACKAGE READER\n\n");
#ifdef HAVE_PACKAGE
    if (!package_valid) { printf("Package failed validation.\n"); return; }
    printf("Version: %u\nNames: %u\nImports: %u\nExports: %u\n\n",
           (unsigned)loaded_package.version,(unsigned)loaded_package.names,
           (unsigned)loaded_package.imports,(unsigned)loaded_package.exports);
    unsigned n=loaded_package.exports<12 ? loaded_package.exports : 12;
    for (unsigned i=0;i<n;i++) {
        PackageExport e;
        if (package_export(&loaded_package,i,&e))
            printf("%2u %.24s\n",i+1,package_name(&loaded_package,(uint32_t)e.name));
    }
#else
    printf("No package embedded.\nUse tools/embed_package.py\nand rebuild.\n");
#endif
    printf("\nTables only; no BSP/VM yet.\nA: return to map\n");
}
#ifdef HAVE_CAMPAIGN
#include "mover_strips.h"
static uint16_t visible_movers[128];
static MoverCost mover_cost[128];
static uint8_t *mover_commands;
static unsigned mover_points;
static void index_movers(void) {
    unsigned end=0;
    int ordered=1;
    for(unsigned i=0;i<loaded_map.mover_count;i++){
        const MoverDef *m=&loaded_map.movers[i];
        if(m->first<end)ordered=0;
        end=m->first+m->count;
    }
    /* Overlapping ranges or allocation failure use ordinary triangles. */
    if(ordered)mover_commands=calloc(loaded_map.mover_triangle_count,1);
    for(unsigned i=0;i<loaded_map.mover_count;i++){
        const MoverDef *m=&loaded_map.movers[i];
        mover_cost[i]=mover_render_plan(loaded_map.mover_triangles+m->first,m,
            mover_commands?mover_commands+m->first:NULL,!current_map);
    }
}
static unsigned visible_mover_count,mover_drawn,mover_omitted;
#ifdef HAVE_WORLD_EFFECTS
#include "vortex_glows.h"
#endif
static volatile unsigned submitted_geometry,render_epoch;
static volatile unsigned submitted_vertices,world_source_triangles,world_omitted_triangles;
static RENDER_HOT void mover_visibility(void) {
    int vertical_limit=scene_vertical_tangent();
    int32_t f[3],r[3],u[3];scene_axes(&retail_camera,f,r,u);
    static struct {
        unsigned valid,generation,revision,count,points,faces,omitted;
        int near_clip,far_clip,vertical;
        SceneCamera camera;
        uint16_t ids[128];
    } cache;
    unsigned revision=movers_revision();
    if(cache.valid && cache.generation==scene_generation && cache.revision==revision &&
       cache.near_clip==bsp_scene.near_clip && cache.far_clip==bsp_scene.far_clip &&
       cache.vertical==vertical_limit && !memcmp(&cache.camera,&retail_camera,sizeof(retail_camera))){
        visible_mover_count=cache.count;mover_points=cache.points;
        mover_drawn=cache.faces;mover_omitted=cache.omitted;
        memcpy(visible_movers,cache.ids,cache.count*sizeof(*visible_movers));
    }else{
        int depths[128];visible_mover_count=0;mover_points=0;mover_drawn=0;mover_omitted=0;
        for(unsigned i=0;i<loaded_map.mover_count;i++) {
            const SceneBounds *b=&campaign.movers.states[i].bounds;
            int32_t center[3],extent[3];
            for(int j=0;j<3;j++){center[j]=(b->low[j]+b->high[j])/2-retail_camera.position[j];extent[j]=(b->high[j]-b->low[j]+1)/2;}
            int depth=0,side=0,vertical=0,rd=0,rs=0,ru=0;
            for(int j=0;j<3;j++){depth+=f[j]*center[j];side+=r[j]*center[j];vertical+=u[j]*center[j];rd+=abs(f[j])*extent[j];rs+=abs(r[j])*extent[j];ru+=abs(u[j])*extent[j];}
            if(RENDER_CPU_CULL && (depth+rd<bsp_scene.near_clip*4096 || depth-rd>bsp_scene.far_clip*4096 ||
               (int64_t)(abs(side)-rs)*4096>(int64_t)(depth+rd)*3825 ||
               (int64_t)(abs(vertical)-ru)*4096>(int64_t)(depth+rd)*vertical_limit))continue;
            unsigned at=visible_mover_count++;
            while(at && depths[at-1]>depth){depths[at]=depths[at-1];visible_movers[at]=visible_movers[at-1];at--;}
            depths[at]=depth;visible_movers[at]=(uint16_t)i;
        }
        unsigned kept=0;
        for(unsigned j=0;j<visible_mover_count;j++) {
            MoverCost cost=mover_cost[visible_movers[j]];
            unsigned count=cost.faces;
            if(!count)continue;
            if(mover_drawn+count>690){mover_omitted+=count;continue;}
            mover_points+=cost.vertices;mover_drawn+=count;visible_movers[kept++]=visible_movers[j];
        }
        visible_mover_count=kept;
        cache.valid=1;cache.generation=scene_generation;cache.revision=revision;
        cache.camera=retail_camera;cache.near_clip=bsp_scene.near_clip;
        cache.far_clip=bsp_scene.far_clip;cache.vertical=vertical_limit;
        cache.count=kept;cache.points=mover_points;cache.faces=mover_drawn;cache.omitted=mover_omitted;
        memcpy(cache.ids,visible_movers,kept*sizeof(*visible_movers));
    }
    unsigned weapon_polygons=0,weapon_points=0;
#ifdef HAVE_WEAPONS
    if(!campaign.dead && combat.weapon>=0 && combat.weapon<2){
        weapon_polygons=weapon_meshes[combat.weapon].polygons;
        weapon_points=weapon_cost(combat.weapon);
    }
#endif

    /* The effect pass always reserves muzzle/reticle space. Give its unused
     * slots back to world and models on quiet frames. No simulation tick
     * occurs between this reservation and the effect/debris draw. */
    unsigned demand=FX_BASE+!!combat.impact_life+!!combat.beam_life;
#ifdef HAVE_WORLD_EFFECTS
    for(unsigned i=0;i<32;i++){
        const CampaignEffect *e=campaign.effects+i;
        if(e->life)demand+=e->kind==FX_RING?8:(e->kind&0x10000)?4:1;
    }
    for(unsigned i=0;i<12;i++)if(campaign.projectiles[i].life){
        if(campaign.projectiles[i].charged==NY_STING){demand+=STING_FACES;continue;}
#ifdef HAVE_DISPERSION_ASSETS
        demand+=(campaign.projectiles[i].charged&(NY_ROCKET|NY_STING))?1:DISP_BOLT_POLYGONS;
#else
        demand++;
#endif
    }
    demand+=glow_prepare();
#endif
    fx_limit=demand>FX_LIMIT?FX_LIMIT:demand;
    unsigned debris=0,debris_vertices=0;
#ifdef HAVE_DEBRIS
    debris_visibility(f,r,u);
    debris=debris_drawn;debris_vertices=debris_points;
#endif
    unsigned triangles=debris+weapon_polygons+mover_drawn+ny_sky_count+ny_horizon();
    bsp_scene.draw_limit=SCENE_DRAW_LIMIT-triangles-fx_limit;
    bsp_scene.draw_vertex_limit=SCENE_VERTEX_LIMIT-ny_sky_vertices-4*ny_horizon()
        -debris_vertices-mover_points-weapon_points-(14+4*(fx_limit-FX_BASE));

}
#ifdef HAVE_TEXTURES
/* WaterFall2 sits almost flush against the cliff. A fixed world offset
 * rounds away in the DS Z buffer at long range. Scale only the constant
 * depth term of the perspective matrix, preserving screen XY and UVs. */
static void waterfall_begin(const uint16_t *order,unsigned start,unsigned end){
    int32_t f[3],r[3],u[3];
    scene_axes(&retail_camera,f,r,u);
    int depth=0;
    for(unsigned at=start;at<end;at++){
        unsigned i=order[at];
        const int16_t *p=bsp_scene.triangles[i];
        unsigned corners=(bsp_scene.flags[i]&16)?4:3;
        for(unsigned v=0;v<corners;v++){
            int16_t fourth[5];
            const int16_t *point=p+3*v;
            if(v==3){scene_fourth(&bsp_scene,i,fourth);point=fourth;}
            int d=0;
            for(int k=0;k<3;k++)d+=(point[k]-retail_camera.position[k])*f[k];
            if(d>depth)depth=d;
        }
    }
    /* A Q12 step shifts Z by ~8*near/depth codes. Aim for 2.5
     * codes at the farthest corner of this batch. */
    depth/=4096;
    int bias=depth>0?depth*5/(16*bsp_scene.near_clip):0;
    m4x4 offset={{4096,0,0,0, 0,4096,0,0, 0,0,4096,0, 0,0,0,4096+bias}};
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glMultMatrix4x4(&offset);
    glMatrixMode(GL_MODELVIEW);
}
static void waterfall_end(void){
    glMatrixMode(GL_PROJECTION);
    glPopMatrix(1);
    glMatrixMode(GL_MODELVIEW);
}
#endif
#ifdef HAVE_SURFACE_DETAIL
/* Keep cropped-material binding work out of the ordinary world hot loop. */
static __attribute__((target("arm"),noinline)) void detail_world_draw(unsigned world_fog,unsigned batch,const uint16_t *order,unsigned start,unsigned end) {
    unsigned material=batch/8;
    int waterfall=current_map && material==60;
    if(waterfall)waterfall_begin(order,start,end);
    int base=game_texture_for(material),bound=-1;
    unsigned alpha=31,id=alpha_material[material]?1+material%3:0;
    if(current_map && material==50){alpha=21;id=4;}
    if(current_map && material==59){alpha=14;id=5;}
    glPolyFmt(world_fog|POLY_RENDER_FAR_POLYS|POLY_ALPHA(alpha)|POLY_CULL_NONE|POLY_ID(id));
    for(unsigned at=start;at<end;at++){
        unsigned i=order[at];const SurfaceDetail *d=!current_map && detail_door_material[batch/8]?door_detail(i,0):NULL;
        int texture=d?detail_ids[d->patch]:base;
        if(texture!=bound){if(bound>=0)glEnd();bind_map(texture,batch&2);glBegin(batch&1?GL_QUADS:GL_TRIANGLES);bound=texture;}
        int speed=world_pan_materials[batch/8]?scene_pan_speed(&bsp_scene,i):0;int pan=speed?(int)(((campaign.ticks%61440)*(unsigned)speed/60)%512):0;
        const short *uv=d?d->uv:bsp_scene.uv[i];
        const short *p=bsp_scene.triangles[i];
        unsigned corners=3+(batch&1);
        for(unsigned v=0;v<corners;v++){
            int16_t q[5];
            const short *point,*tex;
            if(v==3){
                scene_fourth(&bsp_scene,i,q);
                point=q;tex=d?d->uv+6:q+3;
            }else{
                point=p+v*3;tex=uv+v*2;
            }
            glColor(illuminated_corner(i,v,point,0));
            if(d)door_coord(d,tex);else glTexCoord2t16(tex[0],tex[1]+pan*2);
            glVertex3v16(point[0],point[1],point[2]);
        }
    }
    if(bound>=0)glEnd();
    if(waterfall)waterfall_end();
}
#endif
static __attribute__((noinline,target("arm"))) void mover_field(MeshLight *q,const MoverProbe *m,
        const SceneBounds *b,const int32_t *center,unsigned tint){
    int32_t probe[3];
    int extent=0;
    for(int k=0;k<3;k++){
        probe[k]=center[k]+m->sample[k]-m->probe.anchor[k];
        extent+=(b->high[k]-b->low[k]+1)/2;
    }
    mesh_lights(q,&flashes,&bsp_scene,probe,center,extent,tint);
    /* The mover stream already has transformed world positions. */
    for(unsigned i=0;i<q->count;i++)
        for(int k=0;k<3;k++)q->lamp[i].p[k]+=center[k];
}
static inline void mover_vertex_light(const MeshLight *q,const short *v,unsigned *last){
    unsigned color=mesh_color(q,&flashes,v[0],v[1],v[2]);
    if(color!=*last){glColor(color);*last=color;}
}
static RENDER_HOT void movers_draw(void) {
    glEnable(GL_TEXTURE_2D);glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE);
    int last=-1,last_id=-1,mode=-1;
    int previous_material=-1,material_texture=0;
    unsigned last_fog=0,last_color=~0u;
    for(unsigned j=0;j<visible_mover_count;j++) {
        unsigned index=visible_movers[j];
        const SceneBounds *b=&campaign.movers.states[index].bounds;
        int32_t center[3];
        for(int k=0;k<3;k++)center[k]=(b->low[k]+b->high[k])/2;
        unsigned fog=object_fog(center);
        unsigned tint=0;
        if(mover_lights && mover_lights[index].probe.state!=PROBE_EMPTY)
            tint=mover_light(&mover_lights[index],&bsp_scene,&lighting,NULL,
                             &campaign.movers.states[index],center,campaign.ticks);
        MeshLight field={.base=tint};
        if(tint && flashes.count)mover_field(&field,mover_lights+index,b,center,tint);
        const MoverDef *d=&loaded_map.movers[visible_movers[j]];
        for(unsigned k=d->first;k<(unsigned)d->first+d->count;k++) {
            const MoverTriangle *t=&loaded_map.mover_triangles[k];if(t->flags&2)continue;
            const short *uv=t->uv;
            unsigned cmd=mover_commands?mover_commands[k]:0;
            /* Strip continuations share material, flags and color and
             * are never planned across detail patches. */
            if(cmd>=4 && cmd<MOVER_QUAD){
                unsigned a=cmd-4;
                const short *v=campaign.movers.triangles[k]+3*a;
                if(field.count && mover_lit_face(t))mover_vertex_light(&field,v,&last_color);
                glTexCoord2t16(uv[2*a]*2,uv[2*a+1]*2);glVertex3v16(v[0],v[1],v[2]);
                continue;
            }
            if(t->material!=previous_material){
                previous_material=t->material;
                material_texture=game_texture_for(t->material);
            }
            int texture=material_texture;
#ifdef HAVE_SURFACE_DETAIL
            const SurfaceDetail *detail=detail_door_material[t->material]?door_detail(k,1):NULL;
            if(detail){texture=detail_ids[detail->patch];uv=detail->uv;}
#endif
            int key=texture*2+!!(t->flags&4);
            int id=t->flags&8 ? 6+(index&1) : 0;
            int next=cmd&MOVER_QUAD?GL_QUADS:cmd?GL_TRIANGLE_STRIP:GL_TRIANGLES;
            if(next!=mode || next==GL_TRIANGLE_STRIP || key!=last || id!=last_id || fog!=last_fog){
                if(last>=0)glEnd();
                if(key!=last){
                    bind_map(texture,t->flags&4);
                    last=key;
                }
                last_fog=fog;
                glPolyFmt(fog|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(id));
                mode=next;
                glBegin(mode);last_id=id;
            }
            /* Glass and arcs are translucent. Vortex material 98 is
             * the animated sonar display, also self-illuminated. */
            int lit=tint && mover_lit_face(t);
            unsigned color=lit?field.base:t->color;
            int gradient=lit && field.count;
            if(!gradient && color!=last_color){glColor(color);last_color=color;}
            const short *v=campaign.movers.triangles[k];
            if(cmd&MOVER_QUAD){
                unsigned start=(cmd&~MOVER_QUAD)-1,append=mover_commands[k+1]-4;
                #pragma GCC unroll 4
                for(unsigned n=0;n<4;n++){
                    unsigned a=n==1?append:mover_quad_corner(start,n);
                    const short *p=(n==1?campaign.movers.triangles[k+1]:v)+3*a;
                    const short *tex=(n==1?t[1].uv:uv)+2*a;
                    if(gradient)mover_vertex_light(&field,p,&last_color);
                    glTexCoord2t16(tex[0]*2,tex[1]*2);glVertex3v16(p[0],p[1],p[2]);
                }
                k++;
                continue;
            }
            unsigned a=cmd?cmd-1:0;
            for(int n=0;n<3;n++){
                if(gradient)mover_vertex_light(&field,v+3*a,&last_color);
                if(detail)door_coord(detail,uv+2*a);else glTexCoord2t16(uv[2*a]*2,uv[2*a+1]*2);
                glVertex3v16(v[3*a],v[3*a+1],v[3*a+2]);
                if(++a==3)a=0;
            }
        }
    }
    if(last>=0)glEnd();
}

#endif
#if defined(HAVE_BSP) && defined(HAVE_TEXTURES)
/* Compute each key once. Counting backwards from cumulative ends keeps
 * the original front-to-back order within each material. The next frame
 * can reuse both the ranges and the dense list of non-empty batches. */
static uint16_t sorted_triangles[SCENE_DRAW_LIMIT];
#ifdef HAVE_CAMPAIGN
#include "world_strips.h"
static uint8_t *world_links;
static uint16_t *wide_links;
static uint8_t sorted_links[SCENE_DRAW_LIMIT];
#endif
#if defined(HAVE_CAMPAIGN) && defined(HAVE_VORTEX_PROPS)
/* Stable partition only dense views. Keep sorted_triangles intact for reuse.
 * Never sacrifice a sampled face for an off-screen model. */
static RENDER_HOT unsigned prioritize_world(unsigned count,const uint8_t *bits){
    if(count<=500)return count;
    /* Without a grid, retain the first 500 including every active occluder. */
    unsigned pinned=bits?0:500;
    static uint16_t partition[SCENE_DRAW_LIMIT];
    unsigned protected=pinned,large=0,tail=SCENE_DRAW_LIMIT;
    for(unsigned j=pinned;j<count;j++){
        unsigned i=visible_triangles[j];
        const SceneBounds *box=bsp_scene.bounds?bsp_scene.bounds+i:NULL;
        unsigned distance=box?scene_box_distance(box,retail_camera.position):UINT32_MAX;
        if((bits && (bits[520+(i>>3)]&(1u<<(i&7)))) || distance<SCENE_NEAR_BAND)
            visible_triangles[protected++]=i;
        else if(box && scene_prominent(box,distance))partition[large++]=i;
        else partition[--tail]=i;
    }
    memcpy(visible_triangles+protected,partition,large*sizeof(uint16_t));
    for(unsigned j=protected+large;j<count;j++)visible_triangles[j]=partition[tail+(count-1-j)];
    return protected;
}
#endif
/* The DS fog enable bit is latched at glBegin. A texture used in both
 * rooms needs separate batches, including masked, panning and door faces. */
#if defined(HAVE_PROCEDURAL_TEXTURES) && defined(HAVE_SURFACE_DETAIL) && defined(HAVE_WEAPONS) && defined(HAVE_CAMPAIGN)
#define HAVE_WORLD_MIPS
#include "world_mips.h"
#else
enum { MIP_LIMIT=0 };
#endif
enum { MATERIAL_BATCHES=GAME_TEXTURE_COUNT*8, MIP_FIRST=MATERIAL_BATCHES*2,
       WORLD_BATCHES=MIP_FIRST+MIP_LIMIT*4 };
static uint16_t batch_indices[WORLD_BATCHES+1];
static inline unsigned world_batch_key(unsigned i){
    unsigned f=bsp_scene.flags[i];
    return bsp_scene.materials[i]*8+((f>>5)&4)+((f>>1)&2)+((f>>4)&1);
}
static RENDER_HOT unsigned sort_world(unsigned count,uint16_t *offsets) {
    static uint16_t keys[SCENE_DRAW_LIMIT];
    unsigned size=MATERIAL_BATCHES;
#ifdef HAVE_CAMPAIGN
    const uint8_t (*shaft)[2]=fog_zone==FOG_SHAFT?bsp_scene.triangle_zones:NULL;
    if(shaft)size*=2;
#endif
#ifdef HAVE_WORLD_MIPS
    if(mip_faces)size=WORLD_BATCHES;
#endif
    /* Mark occupied buckets in MSB-first order. CLZ iterates only live
     * material keys, still in ascending order. The extra key terminates
     * the final range, including the empty-world case. */
    unsigned live[(WORLD_BATCHES+31)/32]={0};
    memset(offsets,0,size*sizeof(*offsets));
    for(unsigned j=0;j<count;j++){
        unsigned i=visible_triangles[j];
#ifdef HAVE_VORTEX_PROPS
        unsigned key=world_keys?world_keys[i]&0x7fff:world_batch_key(i);
#else
        unsigned key=world_batch_key(i);
#endif
#ifdef HAVE_CAMPAIGN
        if(shaft && shaft_face(shaft[i]))key+=MATERIAL_BATCHES;
#endif
#ifdef HAVE_WORLD_MIPS
        if(mip_faces && key<MATERIAL_BATCHES && mip_slot[key/8] && mip_faces[i]){
            unsigned state=mip_faces[i],match=state&16383;
            unsigned range=mip_range(bsp_scene.bounds+i,retail_camera.position);
            unsigned level=mip_choose(range,match,state>>14);
            mip_faces[i]=match|(level<<14);
            if(level)key=MIP_FIRST+2*((level-1)*MIP_LIMIT+mip_slot[key/8]-1)+(key&1);
        }
#endif
        keys[j]=(uint16_t)key;
        if(!offsets[key]++)live[key>>5]|=0x80000000u>>(key&31);
    }
    unsigned sum=0,batches=0;
    for(unsigned block=0;block<(size+31)/32;block++){
        unsigned bits=live[block];
        while(bits){
            unsigned bit=__builtin_clz(bits);
            unsigned key=block*32+bit;
            bits^=0x80000000u>>bit;
            batch_indices[batches++]=(uint16_t)key;
            offsets[key]=(uint16_t)(sum+=offsets[key]);
        }
    }
    batch_indices[batches]=(uint16_t)size;
    offsets[size]=(uint16_t)sum;
    while(count){
        --count;
        unsigned at=--offsets[keys[count]],id=visible_triangles[count];
        sorted_triangles[at]=id;
#ifdef HAVE_CAMPAIGN
        /* Reverse counting sort has already placed the next face in this
         * batch. Never read a neighbor beyond this batch on the draw path. */
        unsigned link=0;
        if(world_links && at+1<SCENE_DRAW_LIMIT){
            unsigned next=sorted_triangles[at+1];
            unsigned lower=id<next?id:next;
            unsigned code=strip_lookup(world_links,wide_links,lower);
            if(code)link=strip_sorted(id,next,code,code);
        }
        sorted_links[at]=link;
#endif
    }
    return batches;
}
#ifdef HAVE_CAMPAIGN
/* Each validated .uds UV triplet is 4-byte aligned (12 bytes per face).
 * Loading the packed Q12.4 pair avoids two halfword loads and a shift. */
static inline uint32_t packed_uv(const int16_t *uv) {
    uint32_t pair;
    __builtin_memcpy(&pair,__builtin_assume_aligned(uv,4),sizeof(pair));
    return pair;
}
/* Index sparse fourth vertices by blocks of 16 primitives. A block has
 * at most 16 entries, so linear search is short and stays local. */
static uint16_t quad_block[4096];
typedef struct { uint32_t uv,xy;int16_t z;uint16_t tag; } FourthVertex;
static FourthVertex fourth_cache[1024];
static void index_quads(void) {
    memset(fourth_cache,0,sizeof(fourth_cache));
    unsigned at=0;
    for(unsigned i=0;i<bsp_scene.triangle_count;i+=16){
        while(at<bsp_scene.quad_count && bsp_scene.quads[at].primitive<i)at++;
        quad_block[i>>4]=(uint16_t)at;
    }
}
/* The DS position and UV of a static fourth corner never change.
 * Keep the full face tag, bypass for dynamic UVs and live light splits.
 * The .uds limit of 65535 faces leaves tag zero for an empty slot. */
static __attribute__((target("arm"),noinline)) void fill_fourth(unsigned id,FourthVertex *v){
    const int16_t *p,*uv;
    int16_t corner[5];
    if(bsp_scene.flags[id]&32){
        const SceneQuad *q=bsp_scene.quads+quad_block[id>>4];
        while(q->primitive!=id)q++;
        p=q->point;uv=q->uv;
    }else{
        scene_fourth(&bsp_scene,id,corner);
        p=corner;uv=corner+3;
    }
    v->uv=(uint16_t)uv[0]|((uint32_t)(uint16_t)uv[1]<<16);
    v->xy=(uint16_t)p[0]|((uint32_t)(uint16_t)p[1]<<16);
    v->z=p[2];v->tag=(uint16_t)(id+1);
}
static inline __attribute__((always_inline)) void emit_fourth(unsigned id,int half){
    FourthVertex *v=&fourth_cache[id&1023];
    if(v->tag!=id+1)fill_fourth(id,v);
    GFX_TEX_COORD=half?submit_half_uv(v->uv):v->uv;
    GFX_VERTEX16=v->xy;
    GFX_VERTEX16=v->z;
}
/* Small per-submission cache in ARM9 local RAM. Offset collisions only
 * evict a result, since the high half stores the entire corner tag. */
static DTCM_DATA uint32_t corner_cache[256];
static inline unsigned gradient_color(unsigned tag) {
    if(!(tag&32768))return tag;
    uint32_t cached=corner_cache[tag&255];
    if((cached>>16)==tag)return cached&32767;
    unsigned color=light_color(&lighting,tag);
    corner_cache[tag&255]=(tag<<16)|color;
    return color;
}

/* Keep static gradients out of the animated light cache. Specialize
 * the UV layout at the caller so the first three vertices need no
 * per-vertex texture-size tests or calls for baked colours. */
static inline __attribute__((always_inline)) unsigned draw_gradient(
    unsigned i,unsigned color,int half_uv,int quads,unsigned last) {
    const uint16_t *tags=lighting.corners+(color&32767);
    const int16_t *p=bsp_scene.triangles[i],*uv=bsp_scene.uv[i];
    unsigned colors[3]={tags[0],tags[1],tags[2]};
    if((colors[0]|colors[1]|colors[2])&32768){
        for(int v=0;v<3;v++)colors[v]=gradient_color(colors[v]);
    }
    #pragma GCC unroll 3
    for(int v=0;v<3;v++,p+=3,uv+=2){
        if(colors[v]!=last){glColor(colors[v]);last=colors[v];}
        GFX_TEX_COORD=half_uv?submit_half_uv(packed_uv(uv)):packed_uv(uv);
        glVertex3v16(p[0],p[1],p[2]);
    }
    if(quads){
        unsigned next=gradient_color(tags[3]);
        if(next!=last)glColor(next);
        last=next;
        emit_fourth(i,half_uv);
    }
    return last;
}
#endif
#ifdef HAVE_CAMPAIGN
/* Coarse Vortex floors can span an entire bolt light. Insert one
 * interior sample only when a small light reaches a large face. Keep
 * all boundary vertices unchanged to avoid cracks in adjacent walls. */
static unsigned flash_extra_polys,flash_extra_vertices,flash_spare_polys,flash_spare_vertices;
static unsigned small_lights;
static unsigned fan_step,fan_extra_polys,fan_extra_vertices;
static inline void flash_vertex(const int16_t *p,const int16_t *uv,unsigned color,int half_uv){
    glColor(color);
    glTexCoord2t16(half_uv?uv[0]/2:uv[0],half_uv?uv[1]/2:uv[1]);
    glVertex3v16(p[0],p[1],p[2]);
}
/* Subdivide the large fan platform only when geometry is available.
 * Each strip samples the same baked grid, with the original UV mapping
 * and any weapon light at the interpolated world position. */
static __attribute__((target("arm"),noinline)) void draw_fan_panel(unsigned i,int half_uv){
    const int16_t *p=bsp_scene.triangles[i],*uv=bsp_scene.uv[i];
    const uint16_t *tags=lighting.records-81;
    unsigned mask=flashes.count?flashes.mask[i]:0;
    unsigned step=fan_step;
    glEnd();
    for(unsigned row=0;row<8;row+=step){
        glBegin(GL_QUAD_STRIP);
        for(int x=0;x<=8;x+=step)for(unsigned j=0;j<2;j++){
            int y=row+j*step;
            int16_t point[3],tex[2];
            for(int k=0;k<3;k++)
                point[k]=p[k]+((x*(p[k+3]-p[k])+y*(p[k+6]-p[k+3])+4)>>3);
            for(int k=0;k<2;k++)
                tex[k]=uv[k]+((x*(uv[k+2]-uv[k])+y*(uv[k+4]-uv[k+2])+4)>>3);
            unsigned color=light_color(&lighting,tags[y*9+x]);
            if(mask)color=flash_color(&flashes,mask,point[0],point[1],point[2],color);
            flash_vertex(point,tex,color,half_uv);
        }
        glEnd();
    }
    glBegin(GL_QUADS);
    fan_extra_polys=step==1?63:15;
    fan_extra_vertices=step==1?140:36;
}
static __attribute__((target("arm"),noinline)) int flash_interior(
    unsigned i,unsigned shade,int half_uv,int quads,unsigned *last){
    unsigned n=3+quads;
    if(flash_extra_polys+n-1>flash_spare_polys ||
       flash_extra_vertices+2*n>flash_spare_vertices)return 0;
    const SceneBounds *b=bsp_scene.bounds+i;
    if(b->high[0]-b->low[0]<512 && b->high[1]-b->low[1]<512 &&
       b->high[2]-b->low[2]<512)return 0;
    const int16_t *p=bsp_scene.triangles[i],*uv=bsp_scene.uv[i];
    int16_t mid[5],fourth[5];
    /* Use the DS quad diagonal or triangle centroid, including UVs. */
    for(int k=0;k<3;k++){
        int sum=p[k]+p[k+6];
        mid[k]=quads?sum/2:(sum+p[k+3])/3;
    }
    unsigned mask=flashes.mask[i];
    if(!flash_color(&flashes,mask&small_lights,mid[0],mid[1],mid[2],0))return 0;
    for(int k=0;k<2;k++){
        int sum=uv[k]+uv[k+4];
        mid[3+k]=quads?sum/2:(sum+uv[k+2])/3;
    }
    unsigned base=shade;
    if(!base){
        unsigned a=world_color(i,0),b1=quads?0:world_color(i,1),c=world_color(i,2);
        for(unsigned shift=0;shift<15;shift+=5){
            unsigned sum=((a>>shift)&31)+((b1>>shift)&31)+((c>>shift)&31);
            base|=((sum+1)/(quads?2:3))<<shift;
        }
    }
    unsigned centre=flash_color(&flashes,mask,mid[0],mid[1],mid[2],base);
    const int16_t *point[4]={p,p+3,p+6,fourth},*tex[4]={uv,uv+2,uv+4,fourth+3};
    if(quads)scene_fourth(&bsp_scene,i,fourth);
    unsigned corner[4];
    for(unsigned k=0;k<n;k++)corner[k]=illuminated_corner(i,k,point[k],shade);
    if(quads){glEnd();glBegin(GL_TRIANGLES);}
    for(unsigned k=0;k<n;k++){
        unsigned next=k+1==n?0:k+1;
        flash_vertex(point[k],tex[k],corner[k],half_uv);
        flash_vertex(point[next],tex[next],corner[next],half_uv);
        flash_vertex(mid,mid+3,centre,half_uv);
    }
    if(quads){glEnd();glBegin(GL_QUADS);}
    *last=centre;
    flash_extra_polys+=n-1;flash_extra_vertices+=2*n;
    return 1;
}
/* Only affected faces take this path. Preserve the existing shaft shade,
 * UV scaling, geometry and fog. Light the shared world-space corners. */
static RENDER_HOT unsigned draw_flash(unsigned i,unsigned shade,int half_uv,int quads,unsigned last){
    if((flashes.mask[i]&small_lights) && flash_interior(i,shade,half_uv,quads,&last))return last;
    const int16_t *p=bsp_scene.triangles[i],*uv=bsp_scene.uv[i];
    int16_t fourth[5];
    for(int v=0;v<3+quads;v++,p+=3,uv+=2){
        if(v==3){scene_fourth(&bsp_scene,i,fourth);p=fourth;uv=fourth+3;}
        unsigned color=illuminated_corner(i,v,p,shade);
        if(last!=color){glColor(color);last=color;}
        glTexCoord2t16(half_uv?uv[0]/2:uv[0],half_uv?uv[1]/2:uv[1]);
        glVertex3v16(p[0],p[1],p[2]);
    }
    return last;
}
#endif
#ifdef HAVE_CAMPAIGN


static unsigned world_saved;
/* Strip adjacency is fixed by the map, UVs and lighting tags. Use the
 * build-time copy when present. Keep the original scan for custom maps. */
static int load_world_links(unsigned faces){
    FILE *f=fopen(current_map?"nitro:/maps/nyleve.links":"nitro:/maps/vortex.links","rb");
    if(!f)return 0;
    int ok=fread(world_links,1,faces,f)==faces;
    unsigned count=0;
    if(ok){
        for(unsigned i=0;i<faces;i++)if(world_links[i] && world_links[i]<16)count++;
        if(count){
            unsigned words=(faces+STRIP_BLOCK-1)/STRIP_BLOCK+count;
            wide_links=malloc(words*sizeof(*wide_links));
            ok=wide_links && fread(wide_links,sizeof(*wide_links),words,f)==words;
            for(unsigned i=0;ok && i<faces;i++){
                unsigned code=world_links[i];
                if(code && code<16 && (unsigned)wide_links[i/STRIP_BLOCK]+code>words)ok=0;
            }
        }
    }
    fclose(f);
    if(!ok){
        free(wide_links);wide_links=NULL;
        memset(world_links,0,faces);
    }
    return ok;
}
static void index_world_links(void){
    const Scene *s=&bsp_scene;
    world_links=calloc(s->triangle_count,1);
    if(!world_links || load_world_links(s->triangle_count))return;
    unsigned panel=lighting.count?lighting.panel:s->triangle_count;
    _Static_assert(SCENE_DRAW_LIMIT>=1280,"strip index scratch");
    unsigned count=strip_index(s,lighting.corners,panel,world_links,sorted_triangles);
    if(!count)return;
    unsigned blocks=(s->triangle_count+STRIP_BLOCK-1)/STRIP_BLOCK;
    wide_links=calloc(blocks+count,sizeof(*wide_links));
    if(wide_links)strip_extend(s,lighting.corners,panel,world_links,wide_links);
}
static RENDER_HOT unsigned draw_world_strip(const uint16_t *order,unsigned *cursor,unsigned end,
                                           unsigned shade,int half,int quad,unsigned last){
    unsigned start=*cursor,link=sorted_links[start];
    glEnd();glBegin(quad?GL_QUAD_STRIP:GL_TRIANGLE_STRIP);
    for(unsigned pass=0;;pass++){
        unsigned id=order[start+pass],edge=pass?link&3:(link>>2)&3;
        const short *xyz=bsp_scene.triangles[id],*tex=bsp_scene.uv[id];
        unsigned base=shade?shade:bsp_scene.colors[id];
        const uint16_t *tags=base&32768?lighting.corners+(base&32767):NULL;
        if(!tags && last!=base){glColor(base);last=base;}
        unsigned sequence=strip_sequence(edge,quad,pass!=0);
        do{
            unsigned a=sequence&3;
            if(tags){
                unsigned color=gradient_color(tags[a]);
                if(color!=last){glColor(color);last=color;}
            }
            if(a==3){
                emit_fourth(id,half);
            }else{
                const short *p=xyz+3*a,*uv=tex+2*a;
                GFX_TEX_COORD=half?submit_half_uv(packed_uv(uv)):packed_uv(uv);
                glVertex3v16(p[0],p[1],p[2]);
            }
            sequence>>=2;
        }while(sequence!=1);
        if(!pass)continue;
        unsigned at=start+pass;
        *cursor=at;
        if(at+1>=end)break;
        link=sorted_links[at];
        if(!link || ((link>>2)&3)!=strip_exit(edge,quad,pass+1) ||
           (flashes.count && flashes.mask[order[at+1]]))break;
    }
    glEnd();glBegin(quad?GL_QUADS:GL_TRIANGLES);
    world_saved+=2*(*cursor-start);
    return last;
}
#endif
/* Each batch has one texture size. Specialize the two loops so even the
 * 16x16 path preserves signed UV truncation without a runtime divide. */
static inline __attribute__((always_inline)) void draw_textured_world_faces(
    const uint16_t *order,unsigned start,unsigned end,int half_uv,int quads) {
    unsigned previous_color=UINT32_MAX;
#ifdef HAVE_CAMPAIGN
    /* Preserve texture contrast at the mouth, even at pulse minimum. */
    unsigned shade=0;
    if(fog_zone==FOG_SHAFT && shaft_face(bsp_scene.triangle_zones[order[start]])){
        unsigned level=duct_color.g/3;
        unsigned floor=inside_shaft?10:9;
        shade=RGB15(4+floor+duct_color.r/3,5+floor+level,5+floor+duct_color.b/3);
    }
#endif
    for(unsigned j=start;j<end;j++){
        unsigned i=order[j];
        const int16_t *p=bsp_scene.triangles[i],*uv=bsp_scene.uv[i];
        unsigned color=bsp_scene.colors[i];
#ifdef HAVE_CAMPAIGN
        unsigned link=sorted_links[j];
        if(link && j+1<end &&
           (!flashes.count || !(flashes.mask[i]|flashes.mask[order[j+1]]))){
            previous_color=draw_world_strip(order,&j,end,shade,half_uv,quads,previous_color);
            continue;
        }
        if(quads && fan_step && i==lighting.panel && !shade){
            draw_fan_panel(i,half_uv);
            previous_color=UINT32_MAX;
            continue;
        }
        if(flashes.count && flashes.mask[i]){
            previous_color=draw_flash(i,shade,half_uv,quads,previous_color);
            continue;
        }
        if(shade)color=shade;
        else if(color&32768){
            previous_color=draw_gradient(i,color,half_uv,quads,previous_color);
            continue;
        }
#endif
        if(color!=previous_color){
            previous_color=color;glColor(previous_color);
        }
        for(int v=0;v<3;v++,p+=3,uv+=2){
#ifdef HAVE_CAMPAIGN
            GFX_TEX_COORD=half_uv?submit_half_uv(packed_uv(uv)):packed_uv(uv);
#else
            glTexCoord2t16(half_uv?uv[0]/2:uv[0],half_uv?uv[1]/2:uv[1]);
#endif
            glVertex3v16(p[0],p[1],p[2]);
        }
        if(quads){
#ifdef HAVE_CAMPAIGN
            emit_fourth(i,half_uv);
#else
            int16_t fourth[5];scene_fourth(&bsp_scene,i,fourth);
            glTexCoord2t16(half_uv?fourth[3]/2:fourth[3],half_uv?fourth[4]/2:fourth[4]);
            glVertex3v16(fourth[0],fourth[1],fourth[2]);
#endif
        }
    }
}
static ITCM_CODE __attribute__((target("arm"),noinline)) void draw_textured_world_batch(
    const uint16_t *order,unsigned start,unsigned end,unsigned batch) {
    draw_textured_world_faces(order,start,end,0,batch&1);
}
#endif
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
#ifdef HAVE_SURFACE_DETAIL
/* Keep a whole bucket together on overflow. Never discard geometry or
 * consume the slots reserved for the sprite pool. */
static int queue_surface(const uint16_t *order,unsigned start,unsigned end,unsigned key){
    if(!bsp_scene.bounds || end-start>BLEND_CAP-(FX_LIMIT-FX_BASE)-blend_count)return 0;
    for(unsigned j=start;j<end;j++){
        const SceneBounds *b=bsp_scene.bounds+order[j];
        int32_t p[3];
        for(int k=0;k<3;k++)p[k]=(b->low[k]+b->high[k])/2;
        blend_insert(blends,blend_count++,(BlendEntry){blend_depth(p),j,key});
    }
    return 1;
}
#endif
static void draw_blends(const uint16_t *order){
    for(unsigned j=0;j<blend_count;j++){
        BlendEntry e=blends[j];
        if(e.key==UINT16_MAX){
            emit_sprite(sprites+e.index);
            continue;
        }
#ifdef HAVE_DISPERSION_ASSETS
        if(e.key&BLEND_BOLT){
            emit_bolt(campaign.projectiles+e.index,e.key&64,e.key&63);
            continue;
        }
#endif
        if(e.key&BLEND_RING){
            emit_ring(campaign.effects+e.index,e.key&63);
            continue;
        }
#ifdef HAVE_SURFACE_DETAIL
        _Static_assert(MATERIAL_BATCHES*2<BLEND_RING,"reserved blend keys");
        /* Regroup adjacent equal materials after sorting. No reordering
         * across water, glass, fog boundaries or interleaved effects. */
        static uint16_t faces[BLEND_CAP-(FX_LIMIT-FX_BASE)];
        unsigned n=0;
        faces[n++]=order[e.index];
        while(j+1<blend_count && blends[j+1].key==e.key)
            faces[n++]=order[blends[++j].index];
        unsigned batch=e.key%MATERIAL_BATCHES;
        unsigned fog=e.key>=MATERIAL_BATCHES || fog_zone>=FOG_BROWN?POLY_FOG:0;
        detail_world_draw(fog,batch,faces,0,n);
        /* Raw map binds bypass the libnds active-texture cache. */
        if(j+1==blend_count || blends[j+1].key>=BLEND_RING)glBindTexture(0,0);
#endif
    }
}
#endif
static void bsp_view(void) {
#ifdef HAVE_BSP
#ifdef HAVE_CAMPAIGN
    DC_InvalidateRange((const void *)renderer_probe.request,32);
    unsigned probe_sequence=0;
    if(renderer_probe.request[0]==0x4d495252) {
        probe_sequence=(unsigned)renderer_probe.request[7];
        for(int j=0;j<3;j++)retail_camera.position[j]=renderer_probe.request[j+1];
        retail_camera.yaw=renderer_probe.request[4];retail_camera.pitch=renderer_probe.request[5];retail_camera.paused=1;
#ifdef RENDER_BENCHMARK
        unsigned setting=(unsigned)renderer_probe.request[6];
        static unsigned previous_probe;
        if(previous_probe!=probe_sequence){memset(prop_occlusion_valid,0,sizeof(prop_occlusion_valid));previous_probe=probe_sequence;}
        unsigned far_units=setting&0xffffff,armed=setting>>24;
        if(far_units>=100 && far_units<=10000) {
            int far_clip=(int)((int64_t)far_units*loaded_map.unit_scale_q16/65536);
            if(far_clip!=bsp_scene.far_clip){bsp_scene.far_clip=far_clip;projection(1);}
        }
        if(armed && combat.weapon!=0){combat.owned=1;combat.weapon=0;combat.power_level=0;dispersion_select(&combat);for(int i=0;i<90;i++)dispersion_tick(&combat,0,0,0);combat.sound_flags=0;}
        if(!armed)combat.weapon=-1;
#endif
    }
    unsigned view_start=TIMER_DATA(0);
    render_epoch++; /* Odd while CPU render counters are being updated. */
#endif
    static int visibility_valid;
    static SceneCamera last_camera;
    static SceneStats cached_stats;
#if defined(HAVE_CAMPAIGN) && defined(HAVE_VORTEX_PROPS)
    static unsigned protected_faces;
#endif
#ifdef HAVE_CAMPAIGN
    light_tick(&lighting,&campaign);
#ifdef HAVE_TEXTURES
    if(lighting.count)memset(corner_cache,0,sizeof(corner_cache));
#endif
    static unsigned last_generation,last_draw_limit,last_vertex_limit;
#ifdef RENDER_BENCHMARK
    static int last_far_clip;if(last_far_clip!=bsp_scene.far_clip){visibility_valid=0;last_far_clip=bsp_scene.far_clip;}
#endif
    mover_visibility();
    if(last_draw_limit!=bsp_scene.draw_limit || last_vertex_limit!=bsp_scene.draw_vertex_limit){
        /* A complete list that still fits needs no traversal on an FX
         * reservation change. Always retry an incomplete list. */
        if(cached_stats.omitted || cached_stats.drawn>bsp_scene.draw_limit ||
           cached_stats.vertices>bsp_scene.draw_vertex_limit)visibility_valid=0;
        last_draw_limit=bsp_scene.draw_limit;last_vertex_limit=bsp_scene.draw_vertex_limit;
    }
    if (last_generation!=scene_generation) { visibility_valid=0;last_generation=scene_generation; }
#endif
    int visibility_changed=!visibility_valid || retail_camera.yaw!=last_camera.yaw || retail_camera.pitch!=last_camera.pitch;
    for (int j=0;j<3;j++) if (retail_camera.position[j]!=last_camera.position[j]) visibility_changed=1;
    if (visibility_changed) {
#ifdef HAVE_CAMPAIGN
        bsp_scene.node_mask=grid_mask(&grid,retail_camera.position);
#endif
#if defined(HAVE_CAMPAIGN) && defined(HAVE_VORTEX_PROPS) && defined(HAVE_TEXTURES)
        cached_stats=scene_occluded_packed(&bsp_scene,&retail_camera,visible_triangles,
            bsp_scene.node_mask?bsp_scene.node_mask+520:NULL,alpha_material,cull_records);
#else
        cached_stats=scene_visible(&bsp_scene,&retail_camera,visible_triangles);
#endif
#if defined(HAVE_CAMPAIGN) && defined(HAVE_VORTEX_PROPS)
        protected_faces=cached_stats.omitted && bsp_scene.bounds && bsp_scene.triangle_count<=16384 ?
            cached_stats.protected_count :
            prioritize_world(cached_stats.drawn,bsp_scene.node_mask);
        select_covers(cached_stats.drawn);
#endif
        last_camera=retail_camera;
        visibility_valid=1;
    }
    SceneStats stats=cached_stats;
#ifdef HAVE_CAMPAIGN
    flash_tick(&flashes,&campaign,stats.zones,&combat,&retail_camera);
    zone_fog(stats.zones);
#ifdef HAVE_TEXTURES
    flash_extra_polys=flash_extra_vertices=flash_spare_polys=flash_spare_vertices=0;
    fan_step=fan_extra_polys=fan_extra_vertices=0;
    small_lights=0;
    if(bsp_scene.bounds)for(unsigned j=0;j<flashes.count;j++)
        if(flashes.lights[j].radius<=HIT_RADIUS || flashes.lights[j].moving==2)small_lights|=1u<<j;
#endif
#endif
#if defined(HAVE_CAMPAIGN) && defined(HAVE_VORTEX_PROPS)
    /* Preserve room surfaces before spending spare geometry on props.
     * Frustum-visible meshes can still be hidden behind solid walls. */
    unsigned prop_budget=bsp_scene.draw_limit-stats.drawn,prop_vertices=bsp_scene.draw_vertex_limit-stats.vertices;
    /* Only release reservations for completely obscured boxes. Use
     * the transformed bounds every frame, including in-flight doors. */
    unsigned kept=0;
    for(unsigned j=0;j<visible_mover_count;j++){
        unsigned id=visible_movers[j];
        const SceneBounds *b=&campaign.movers.states[id].bounds;
        int32_t p[3],e[3];
        for(int k=0;k<3;k++){
            p[k]=(b->low[k]+b->high[k])/2;
            e[k]=(b->high[k]-b->low[k]+1)/2+4;
        }
        if(behind_cover(p,e)){
            mover_drawn-=mover_cost[id].faces;mover_points-=mover_cost[id].vertices;
            prop_budget+=mover_cost[id].faces;prop_vertices+=mover_cost[id].vertices;
        }else visible_movers[kept++]=id;
    }
    visible_mover_count=kept;
    unsigned borrow=stats.drawn>500?stats.drawn-500:0;
    /* A sampled cell gives us an explicit list of protected surfaces.
     * Without that proof cap the loan at one full Skaarj. The tail
     * is trimmed only if the selected whole models actually need it. */
    unsigned cap=stats.drawn-protected_faces;
    if(!bsp_scene.node_mask && cap>676)cap=676;
    if(borrow>cap)borrow=cap;
    unsigned pickup_polys=0,pickup_points=0;
#ifdef HAVE_DISPERSION_ASSETS
    powerups_visibility(prop_budget+borrow,prop_vertices+3*borrow);
    pickup_polys=powerup_polygons;pickup_points=powerup_vertices;
#endif
    props_visibility(prop_budget,prop_vertices,stats.zones,borrow,pickup_polys,pickup_points);
    unsigned models=prop_polygons+pickup_polys,model_vertices=prop_points+pickup_points;
    /* Trim only the far end of the selected world list when a visible model
     * actually needs its reserved space. */
    while(stats.drawn>protected_faces && (prop_budget<models || prop_vertices<model_vertices)){
        unsigned id=visible_triangles[--stats.drawn];
        unsigned count=bsp_scene.flags[id]&16?4:3;
        stats.vertices-=count;stats.source_triangles-=count-2;
        stats.omitted++;stats.omitted_source_triangles+=count-2;
        prop_budget++;prop_vertices+=count;
    }
#ifdef HAVE_TEXTURES
    /* Never displace a model, world primitive or reserved effect. */
    if(small_lights && prop_budget>models && prop_vertices>model_vertices){
        flash_spare_polys=prop_budget-models;
        if(flash_spare_polys>24)flash_spare_polys=24;
        flash_spare_vertices=prop_vertices-model_vertices;
        if(flash_spare_vertices>64)flash_spare_vertices=64;
    }
    if(lighting.count && prop_budget>models && prop_vertices>model_vertices){
        unsigned room=prop_budget-models-flash_spare_polys;
        unsigned vertices=prop_vertices-model_vertices-flash_spare_vertices;
        /* Include clipping headroom above the actual strip cost. */
        if(room>=80 && vertices>=192)fan_step=1;
        else if(room>=24 && vertices>=64)fan_step=2;
    }
#endif
    static unsigned previous_submitted_world;
    if(previous_submitted_world!=stats.drawn)visibility_changed=1;
    previous_submitted_world=stats.drawn;
#endif
    world_source_triangles=stats.source_triangles;world_omitted_triangles=stats.omitted_source_triangles;
    int32_t f[3],r[3],u[3];
    scene_axes(&retail_camera,f,r,u);
    glMatrixMode(GL_MODELVIEW);
    m4x4 view_matrix={{r[0],u[0],-f[0],0,r[1],u[1],-f[1],0,r[2],u[2],-f[2],0,0,0,0,4096}};
    glLoadMatrix4x4(&view_matrix);
    if(ny_sky_count && textures_ready)ny_sky_draw(f[1],u[1]);
    glScalef32(bsp_scene.view_scale,bsp_scene.view_scale,bsp_scene.view_scale);
    glTranslate3f32(-retail_camera.position[0],-retail_camera.position[1],-retail_camera.position[2]);
    glBindTexture(0,0);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE);
    unsigned texture_binds=0;
    unsigned batch_count=1;
    const uint16_t *draw_order=visible_triangles;
#ifdef HAVE_TEXTURES
    static uint16_t offsets[WORLD_BATCHES+1];
    static unsigned active_batches;
    _Static_assert(WORLD_BATCHES<=UINT16_MAX,"Material table too large");
    if (textures_ready) {
        /* Small changes of pose often produce exactly the same ordered
         * list. Reuse its buckets and strip links only on a full match. */
        static uint16_t prior_order[SCENE_DRAW_LIMIT];
        static unsigned prior_count,prior_generation;
        static int prior_shaft;
        int shaft=fog_zone==FOG_SHAFT;
#ifdef HAVE_WORLD_MIPS
        static int32_t prior_eye[3];
        int moved=mip_faces && memcmp(prior_eye,retail_camera.position,sizeof(prior_eye));
        if(moved)memcpy(prior_eye,retail_camera.position,sizeof(prior_eye));
#else
        int moved=0;
#endif
        if(moved || prior_generation!=scene_generation || prior_shaft!=shaft || prior_count!=stats.drawn ||
           (visibility_changed && memcmp(prior_order,visible_triangles,stats.drawn*sizeof(*prior_order)))){
            memcpy(prior_order,visible_triangles,stats.drawn*sizeof(*prior_order));
            prior_count=stats.drawn;prior_generation=scene_generation;prior_shaft=shaft;
            active_batches=sort_world(stats.drawn,offsets);
        }
        batch_count=active_batches;
        draw_order=sorted_triangles;
        glEnable(GL_TEXTURE_2D);
    } else
#else
    static uint16_t offsets[2];
#endif
    {
        offsets[0]=0;offsets[1]=(uint16_t)stats.drawn;
        if(!stats.drawn)batch_count=0;
    }
#ifdef HAVE_CAMPAIGN
    profile_visibility=timer_elapsed(view_start);
    unsigned submission_start=TIMER_DATA(0);
#endif
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
    unsigned glow_materials=0;
    blend_count=sprite_count=0;
    scene_axes(&retail_camera,blend_f,blend_r,blend_u);
#endif
#if defined(HAVE_CAMPAIGN) && defined(HAVE_TEXTURES)
    world_saved=0;
#endif
#ifdef HAVE_TEXTURES
    int previous_binding=-1;
#ifdef HAVE_WORLD_MIPS
    unsigned mip_level=0;
    mip_stats[2]=mip_stats[3]=mip_stats[4]=0;
#endif
#endif
    for (unsigned slot=0;slot<batch_count;slot++) {
        unsigned batch_end=offsets[1];
        unsigned key=slot,world_fog=0;
#ifdef HAVE_CAMPAIGN
        if(fog_zone>=FOG_BROWN)world_fog=POLY_FOG;
#endif
#ifdef HAVE_TEXTURES
        unsigned batch=slot;
        if (textures_ready) {
            key=batch_indices[slot];
            batch_end=offsets[batch_indices[slot+1]];
            batch=key;
            int mip_name=0;
#ifdef HAVE_WORLD_MIPS
            if(key>=MIP_FIRST){
                unsigned index=(key-MIP_FIRST)>>1;
                unsigned level=1+index/MIP_LIMIT;
                const WorldMip *tile=mip_tiles+index%MIP_LIMIT;
                if(level!=mip_level){mip_matrix(level);mip_level=level;}
                mip_name=tile->names[level-1];
                batch=tile->material*8+4+(key&1);
            }else
#endif
            if(key>=MATERIAL_BATCHES){batch-=MATERIAL_BATCHES;world_fog=POLY_FOG;}
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
            if(batch/8==MAT_LAMPS)glow_materials|=1;
            if(batch/8==MAT_ARC)glow_materials|=2;
#ifdef HAVE_SURFACE_DETAIL
            if((alpha_material[batch/8] || (current_map && (batch/8==50 || batch/8==59))) &&
               queue_surface(draw_order,offsets[key],batch_end,key))continue;
#endif
#endif
            /* Triangle and quad buckets share texture state. Detail
             * batches issue their own binds, so invalidate after those. */
#ifdef HAVE_WORLD_MIPS
            mip_stats[2+mip_level]+=batch_end-offsets[key];
#endif
            int binding=(int)((mip_name?key:batch)&~1u);
            if(binding!=previous_binding){
                bind_map(mip_name?mip_name:game_texture_for(batch/8),batch&2);
                previous_binding=binding;texture_binds++;
            }
        }
#endif
#ifdef HAVE_SURFACE_DETAIL
        if(!(batch&4) && ((!current_map && detail_door_material[batch/8]) || world_pan_materials[batch/8])){previous_binding=-1;detail_world_draw(world_fog,batch,draw_order,offsets[key],batch_end);continue;}
#endif
        unsigned first=draw_order[offsets[key]];
        unsigned alpha=31,id=bsp_scene.flags[first]&8 ? 1+bsp_scene.materials[first]%15 : 0;
        if(current_map && batch/8==50){alpha=21;id=32;}
        if(current_map && batch/8==59){alpha=14;id=33;}
#ifdef HAVE_TEXTURES
        int waterfall=textures_ready && current_map && batch/8==60;
        if(waterfall)waterfall_begin(draw_order,offsets[key],batch_end);
#endif
        glPolyFmt(world_fog|POLY_RENDER_FAR_POLYS|POLY_ALPHA(alpha)|POLY_CULL_NONE|POLY_ID(id));
        glBegin(bsp_scene.flags[first]&16 ? GL_QUADS : GL_TRIANGLES);
#ifdef HAVE_TEXTURES
        if(textures_ready){
            draw_textured_world_batch(draw_order,offsets[key],batch_end,batch);
            glEnd();
            if(waterfall)waterfall_end();
            continue;
        }
#endif
        for(unsigned j=offsets[key];j<batch_end;j++){
            unsigned i=draw_order[j];
            const int16_t *p=bsp_scene.triangles[i];
            for(int v=0;v<3;v++,p+=3){glColor(world_color(i,v));glVertex3v16(p[0],p[1],p[2]);}
            if(bsp_scene.flags[i]&16){
                glColor(world_color(i,3));
                int16_t fourth[5];scene_fourth(&bsp_scene,i,fourth);
                glVertex3v16(fourth[0],fourth[1],fourth[2]);
            }
        }
        glEnd();
    }
#ifdef HAVE_WORLD_MIPS
    if(mip_level)mip_matrix(0);
    if(probe_sequence)DC_FlushRange(mip_stats,sizeof(mip_stats));
#endif
    #ifdef HAVE_CAMPAIGN
    movers_draw();
#ifdef HAVE_TEXTURES
    glBindTexture(0,0);
    GFX_TEX_FORMAT=0;
    GFX_PAL_FORMAT=0;
#endif
#ifdef HAVE_VORTEX_PROPS
    props_draw();
#endif
#ifdef HAVE_DISPERSION_ASSETS
    powerups_draw();
#endif
    submitted_geometry=stats.drawn+mover_drawn+ny_sky_count+ny_horizon()
#ifdef HAVE_TEXTURES
        +flash_extra_polys+fan_extra_polys
#endif
#ifdef HAVE_VORTEX_PROPS
        +prop_polygons
#endif
#ifdef HAVE_DISPERSION_ASSETS
        +powerup_polygons
#endif
        ;
    submitted_vertices=stats.vertices+mover_points+ny_sky_vertices+4*ny_horizon()
#ifdef HAVE_TEXTURES
        +flash_extra_vertices+fan_extra_vertices-world_saved
#endif
#ifdef HAVE_VORTEX_PROPS
        +prop_points
#endif
#ifdef HAVE_DISPERSION_ASSETS
        +powerup_vertices
#endif
        ;
    #endif
    fx_polygons=FX_BASE;fx_vertices=14;fx_omitted=0;
    effects_draw();
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
    world_effects_draw();
    unsigned reserved=0,reserved_vertices=0;
#ifdef HAVE_DEBRIS
    reserved+=debris_drawn;reserved_vertices+=debris_points;
#endif
#ifdef HAVE_WEAPONS
    if(!campaign.dead && combat.weapon>=0 && combat.weapon<2){
        reserved+=weapon_meshes[combat.weapon].polygons;
        reserved_vertices+=weapon_cost(combat.weapon);
    }
#endif
    glow_pass(glow_materials,submitted_geometry+reserved,submitted_vertices+reserved_vertices);
    draw_blends(draw_order);
#endif
#ifdef HAVE_DEBRIS
    debris_draw();
#endif
#ifdef HAVE_WEAPONS
    weapon_draw();
#endif
    unsigned polygons=weapon_polygons+fx_polygons-FX_BASE;
    unsigned vertices=weapon_vertices+fx_vertices-14;
    unsigned omitted=stats.omitted+fx_omitted;
#ifdef HAVE_CAMPAIGN
    polygons+=submitted_geometry;vertices+=submitted_vertices;
    omitted+=mover_omitted;
#ifdef HAVE_VORTEX_PROPS
    omitted+=prop_omitted;
#endif
#else
    polygons+=stats.drawn;vertices+=stats.vertices;
#endif
#ifdef HAVE_DEBRIS
    polygons+=debris_drawn;vertices+=debris_points;
    omitted+=debris_omitted;
#endif
    total_scene_polygons=polygons;total_scene_vertices=vertices;total_scene_omissions=omitted;
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
    if(hud_ready){
        unreal_status_draw(campaign_player.health,campaign_player.armor,campaign.armor_absorption==80,
            combat.weapon,combat.owned,combat.ammo,dispersion_max_ammo(&combat));
    }
#endif
    static unsigned diagnostic_frame;
    if(diagnostic_frame++%6==0)diagnostics_geometry();
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
    glFlush(GL_TRANS_MANUALSORT);
#else
    glFlush(0);
#endif
#ifdef HAVE_CAMPAIGN
    profile_submission=timer_elapsed(submission_start);
    sample.visibility+=profile_visibility;
    sample.submission+=profile_submission;
    sample.frames++;
    render_epoch++; /* Even: telemetry describes one completed submission. */
    if(probe_sequence) {
        memory_stats();unsigned values[32]={probe_sequence,render_epoch,stats.drawn,stats.omitted,stats.visited,
            0,0,0,0,0,0,0,0, /* 8..12 count selected enemy meshes by tier. */
            fps,profile_visibility,profile_submission,ram_free_bytes,submitted_vertices,world_source_triangles,world_omitted_triangles,
            prop_polygons,prop_omitted,mover_drawn,lod_near,lod_medium,lod_far,prop_portal_culled,prop_occlusion_culled,texture_vram_bytes,palette_vram_bytes,
            enemy_candidates,enemy_missed};
        for(unsigned j=0;j<enemy_candidates;j++)
            if(threats[j].level<ENEMY_SKIP)values[8+threats[j].level]++;
        for(unsigned j=0;j<32;j++)renderer_probe.result[j]=values[j];
        DC_FlushRange((const void *)renderer_probe.result,128);
#ifdef RENDER_BENCHMARK
        unsigned extra[32]={retail_camera.position[0],retail_camera.position[1],retail_camera.position[2],retail_camera.yaw,retail_camera.pitch,
            (unsigned)bsp_scene.far_clip,RENDER_CPU_CULL,RENDER_MODEL_LOD,submitted_geometry,ram_used_bytes,prop_lod_saved,
            bsp_scene.draw_limit,bsp_scene.draw_vertex_limit,visible_prop_count,visible_mover_count,mover_omitted,
            combat.weapon>=0?weapon_meshes[combat.weapon].polygons:0};
        int gpu_vertices=0,gpu_polygons=0;glGetInt(GL_GET_VERTEX_RAM_COUNT,&gpu_vertices);glGetInt(GL_GET_POLYGON_RAM_COUNT,&gpu_polygons);
        extra[17]=(GFX_CONTROL&GL_POLY_OVERFLOW)?1:0;extra[18]=(unsigned)gpu_vertices;extra[19]=(unsigned)gpu_polygons;
        GFX_CONTROL|=GL_POLY_OVERFLOW;extra[31]=render_epoch;
        for(unsigned j=0;j<32;j++)renderer_probe.result[j+32]=extra[j];
        DC_FlushRange((const void *)visible_triangles,stats.drawn*sizeof(visible_triangles[0]));
        DC_FlushRange((const void *)(renderer_probe.result+32),128);
#endif
    }
#endif
    (void)texture_binds;
    fps_frames++;
    if (vblank_counter-fps_start>=60) {
        unsigned elapsed=vblank_counter-fps_start;
        fps=(unsigned)(((uint64_t)fps_frames*598261+elapsed*5000)/(elapsed*10000));
#ifdef HAVE_CAMPAIGN
        sample.fps10=(unsigned)(((uint64_t)fps_frames*598261+elapsed*500)/(elapsed*1000));
#endif
        fps_frames=0; fps_start=vblank_counter;
    }
    static unsigned hud_frame;
    int page_changed=0;
#ifdef HAVE_CAMPAIGN
    static unsigned shown_generation;
    if(shown_generation!=scene_generation){shown_generation=scene_generation;page_changed=1;}
#endif
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
    if(hud_ready){
        static int previous_view=-1;
        int view=campaign.show_message && campaign.has_translator ? 2 : console_open ? 1 : 0;
        page_changed|=view!=previous_view;previous_view=view;
        if(view!=2)translator_restore(bottom);
        unreal_touch_draw(!view,combat.owned,combat.weapon,campaign.has_translator,&campaign.items);
    }
#endif
    if (page_changed || (int)(vblank_counter-hud_frame)>=30) {
        hud_frame=vblank_counter;
#ifdef HAVE_CAMPAIGN
        static int previous_message,previous_text=-1,previous_hint=-1;
        /* Keep sampling even when the translator or inventory covers the panel. */
        memory_stats();
        sample.free_ram=ram_free_bytes;
        sample.nyleve=current_map;
        sample.world_skips=stats.omitted;
        sample.dropped=campaign.dropped_sounds;
#ifdef HAVE_VORTEX_PROPS
        sample.prop_skips=prop_omitted;
#endif
#ifdef HAVE_ACTOR_AUDIO
        sample.sfx_bytes=sound_cache_bytes;
        sample.load_errors=audio_load_errors;
#endif
#ifdef HAVE_UNREAL_HUD
        sample.hud=hud_ready;
#endif
        diagnostics_sample(&sample);
        int message_changed=page_changed || previous_message!=campaign.show_message ||
            previous_text!=campaign.message || previous_hint!=campaign.hint;
        if(message_changed){
            consoleClear();previous_message=campaign.show_message;
            previous_text=campaign.message;previous_hint=campaign.hint;
        }
        if (campaign.show_message && campaign.has_translator) {
            if(!message_changed)return;
            translator_draw(bottom,campaign_string(&campaign,campaign.message),
                            campaign_string(&campaign,campaign.hint));
            return;
        }
#endif
#ifdef HAVE_CAMPAIGN
#ifdef HAVE_UNREAL_HUD
        if(hud_ready && !console_open)return;
#endif
        diagnostics_draw(bottom,&sample);
#else
        printf("\x1b[0;0HFPS:%u\n",fps);
#endif
    }
#ifdef HAVE_CAMPAIGN
    if(!(campaign.show_message && campaign.has_translator)
#ifdef HAVE_UNREAL_HUD
       && (!hud_ready || console_open)
#endif
    )diagnostics_pose(bottom,campaign_player.position,retail_camera.yaw,retail_camera.pitch);
#endif
#else
    printf("\x1b[0;0HNo BSP geometry embedded.\nRun tools/export_bsp.py\nand rebuild.\nX return to test chamber\n");
#endif
}
static void projection(int retail) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
#ifdef HAVE_BSP
    if (retail) {
        float factor=bsp_scene.view_scale/16777216.0f;
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
        if(hud_ready){
            gluPerspective(60.52766f,256.0f/HUD_VIEW_HEIGHT,bsp_scene.near_clip*factor,bsp_scene.far_clip*factor);
            return;
        }
#endif
        gluPerspective(70,256.0f/192.0f,bsp_scene.near_clip*factor,bsp_scene.far_clip*factor);
        return;
    }
#else
    (void)retail;
#endif
    gluPerspective(70,256.0f/192.0f,.1f,24);
}
#ifdef HAVE_CAMPAIGN
#ifdef HAVE_GAME_MENU
static void apply_distance(void){
    // Retain full gameplay trace distances. Only the render copy is clipped.
    fog_range=-1; /* Flyby and campaign share the hardware fog table. */
    int far=campaign_range(loaded_map.scene.far_clip,menu_settings.distance);
    if(far!=bsp_scene.far_clip){
        bsp_scene.far_clip=far;
        scene_generation++;
        projection(1);
    }
}
int menu_save(unsigned slot){
    return save_game(slot,current_map,&campaign,&campaign_player,&combat,&retail_camera);
}
#endif
static int open_campaign_map(int index) {
    flash_reset(&flashes,NULL);
#ifdef HAVE_TEXTURES
#ifdef HAVE_VORTEX_PROPS
    free(cull_records);cull_records=NULL;
    free(world_keys);world_keys=NULL;
#endif
    free(world_links);world_links=NULL;
    free(wide_links);wide_links=NULL;
#endif
    free(mover_commands);mover_commands=NULL;
    free(mover_lights);mover_lights=NULL;
    memset(&view_light,0,sizeof(view_light));
#ifdef HAVE_VORTEX_PROPS
    memset(prop_lights,0,sizeof(prop_lights));
#endif
    light_close(&lighting);
#ifdef HAVE_GAME_MENU
    loading_progress(25);
#endif
    const char *path=index ? "nitro:/maps/nyleve.uds" : "nitro:/maps/vortex.uds";
    if (!(loaded_map.allocation ? map_file_reload_resident(&loaded_map,path) : map_file_load_resident(&loaded_map,path))) return 0;
#ifdef HAVE_GAME_MENU
    loading_progress(42);
#endif
    loaded_map.scene.far_clip+=(loaded_map.scene.far_clip*15+50)/100;
    bsp_scene=loaded_map.scene;scene_occlusion_reset();
    grid_close(&grid);
    inside_shaft=0;duct_color=(DuctColor){0};
    set_fog(FOG_CLEAR,0);
    if(!index)vortex_fog=vortex_fog_index(&bsp_scene);
    /* Match each offline visibility bake. A missing grid falls back to BVH traversal. */
    if(RENDER_CPU_CULL)grid_load(&grid,index?"nitro:/maps/nyleve.pvs":"nitro:/maps/vortex.pvs",&bsp_scene);
    loaded_map.scene.far_clip=bsp_scene.far_clip=index?27000:9600;
    if(!light_load(&lighting,&loaded_map,index?"nitro:/maps/nyleve.lit":"nitro:/maps/vortex.lit"))return 0;
    if(lighting.count)flash_reset(&flashes,&loaded_map);
    if(lighting.count)mover_lights=calloc(loaded_map.mover_count,sizeof(*mover_lights));
    current_map=index;scene_generation++;
    ny_sky_count=ny_sky_vertices=0;
    if(index){nyleve_prepare(&loaded_map);ny_sky_index(&loaded_map);}
#ifdef HAVE_GAME_MENU
    apply_distance();
#endif
    index_movers();
#ifdef HAVE_TEXTURES
    index_quads();index_world_links();
#ifdef HAVE_VORTEX_PROPS
    /* Bound the acceleration tables to the Vortex-sized working set.
     * Both lookups have exact fallbacks for large maps or low memory. */
    if(bsp_scene.triangle_count<=16384){
        unsigned n=bsp_scene.triangle_count;
        cull_records=malloc(n*sizeof(*cull_records));
        if(!scene_pack_culling(&bsp_scene,cull_records)){
            free(cull_records);cull_records=NULL;
        }
        world_keys=malloc(n*sizeof(*world_keys));
        if(world_keys)for(unsigned i=0;i<n;i++){
            unsigned key=world_batch_key(i);
            /* The two edges of an eligible cover must each span at
             * least 128 units plus the eight-unit inset at both ends. */
            if((bsp_scene.flags[i]&~128u)==16){
                const int16_t *p=bsp_scene.triangles[i];
                unsigned spans=0;
                for(int k=0;k<3;k++)spans+=abs(p[k]-p[k+6])>=144;
                if(spans>=2)key|=0x8000;
            }
            world_keys[i]=(uint16_t)key;
        }
    }
#endif
#endif
    return 1;
}
/* Warm the fixed placements while loading rather than all at once
 * when a door opens. No RGB evaluation until the first light tick. */
static void prepare_model_lights(void) {
    if(!lighting.count)return;
    view_light.state=PROBE_EMPTY;
#ifdef HAVE_DEBRIS
    memset(gib_lights,0,sizeof(gib_lights));
#endif
    lighting.last_tick=UINT32_MAX;
#ifdef HAVE_VORTEX_PROPS
    if(!current_map)for(unsigned i=0;i<PROP_INSTANCE_COUNT;i++){
        ModelProbe *q=&prop_lights[i];
        probe_gather(q,&bsp_scene,&lighting,campaign.states[prop_instances[i].actor].position);
        q->changed=campaign.ticks-PROBE_BLEND;q->state=PROBE_WARM;
    }
#endif
    if(mover_lights)for(unsigned i=0;i<loaded_map.mover_count;i++){
        const MoverDef *d=&loaded_map.movers[i];
        unsigned face=0;
        while(face<d->count && !mover_lit_face(&loaded_map.mover_triangles[d->first+face]))face++;
        if(face==d->count)continue;
        MoverProbe *m=&mover_lights[i];
        const SceneBounds *b=&campaign.movers.states[i].bounds;
        int32_t center[3];
        for(int k=0;k<3;k++)center[k]=(b->low[k]+b->high[k])/2;
        mover_gather(m,&bsp_scene,&lighting,&campaign.movers.states[i],center,campaign.ticks);
        m->probe.state=PROBE_WARM;
    }
}
static void switch_campaign_map(int next,const char *portal) {
    unsigned skill=campaign.skill;
    int health=campaign_player.health,armor=campaign_player.armor,translator=campaign.has_translator;
    ItemAmounts items=campaign.items;
    Survival carried=campaign.survival;
    int armor_absorption=campaign.armor_absorption;
    translator_restore(bottom);
#ifdef HAVE_GAME_MENU
    loading_begin("Loading",next?"NYLEVE FALLS":"VORTEX RIKERS");
#endif
    campaign_release(&campaign);
#ifdef HAVE_AUDIO
    #ifdef HAVE_ACTOR_AUDIO
    campaign_audio_reset();
    #endif
    mmStop();mmUnload(current_map ? MOD_DUSK : MOD_VORTEX);
#endif
#ifdef HAVE_PROCEDURAL_TEXTURES
    procedural_release();
#endif
#ifdef HAVE_SURFACE_DETAIL
    detail_release();
#endif
#ifdef HAVE_WORLD_MIPS
    mip_release();
#endif
    props_release();
    ny_release();
    glDeleteTextures((int)uploaded_texture_count,game_texture_ids);
    map_texture_bytes=map_palette_bytes=0;
    if (!open_campaign_map(next)) {
#ifdef HAVE_GAME_MENU
        loading_end();
#endif
        printf("Map load failed.\n");
        while (1) swiWaitForVBlank();
    }
#ifdef HAVE_GAME_MENU
    loading_progress(65);
#endif
    textures_init();
#ifdef HAVE_SURFACE_DETAIL
    detail_init();
#endif
    props_init();
#ifdef HAVE_WORLD_MIPS
    mip_load();
#endif
    scene_reset(&bsp_scene,&retail_camera);
    if (!player_reset(&campaign_player,&bsp_scene,loaded_map.unit_scale_q16) || !campaign_init(&campaign,&loaded_map,translator)) {
#ifdef HAVE_GAME_MENU
        loading_end();
#endif
        printf("Cannot place campaign player.\n");while(1)swiWaitForVBlank();
    }
    prepare_model_lights();
#ifdef HAVE_GAME_MENU
    loading_progress(90);
#endif
    campaign_start_skill(&campaign,skill,vblank_counter);
    campaign.items=items;campaign.armor_absorption=armor_absorption;
    campaign.survival.vest=carried.vest;campaign.survival.kevlar=carried.kevlar;
    campaign.survival.light_ticks=carried.light_ticks;
    if(carried.submerged)campaign.items.active&=~(1u<<ITEM_SCUBA);
    campaign_player.health=health;campaign_player.armor=armor;
    campaign_player.dynamic_open=campaign_open;campaign_player.dynamic_context=&campaign;
    if (portal && *portal) {
        for (unsigned i=0;i<loaded_map.actor_count;i++) {
            const ActorDef *a=&loaded_map.actors[i];
            if (a->type==ACTOR_TELEPORTER && !strcasecmp(campaign_string(&campaign,a->data[1]),portal)) {
                for (int j=0;j<3;j++) campaign_player.position[j]=(int32_t)a->position[j]*65536;
                retail_camera.yaw=a->data[2];break;
            }
        }
    }
    player_camera(&campaign_player,&retail_camera);
    combat.cooldown=combat.animation=combat.flash=combat.impact_life=combat.beam_life=0;
    combat.charge_ticks=0;
    if(!combat.weapon && (combat.owned&1))dispersion_select(&combat);
    if(combat.weapon==1)automag_select(&combat);
    projection(1);
#ifdef HAVE_AUDIO
    mmLoad(current_map ? MOD_DUSK : MOD_VORTEX);
    start_map_music();
#ifdef HAVE_ACTOR_AUDIO
    audio_prepare_map();
#endif
#endif
#ifdef HAVE_GAME_MENU
    loading_end();
#endif
    consoleClear();reset_fps();
}
#ifdef HAVE_GAME_MENU
static void load_checkpoint(Snapshot *save){
    unsigned map=save_map(save);
    if(map!=(unsigned)current_map)switch_campaign_map(map,NULL);
    loading_progress(82);
    if(save_restore(save,&campaign,&campaign_player,&combat,&retail_camera)){
        scene_generation++;
        scene_occlusion_reset();
        flash_reset(&flashes,lighting.count?&loaded_map:NULL);
        prepare_model_lights();
#ifdef HAVE_WEAPONS
        if(combat.owned&2)acquire_automag();
        else release_automag();
#endif
#ifdef HAVE_ACTOR_AUDIO
        campaign_audio_reset();
        audio_prepare_map();
#endif
#ifdef HAVE_AUDIO
        music_reset(&music_fade,vblank_counter);
        apply_music(campaign.music_section,0);
#endif
    }
    free(save);
    loading_end();
    consoleClear();
}
static void test_loadout(void){
    if(!current_map)return;
    campaign.has_translator=1;
    combat.owned=1;combat.weapon=0;combat.ammo[0]=dispersion_max_ammo(&combat);
    dispersion_select(&combat);
}
static int choose_game(int playing,Snapshot **save){
    for(;;){
        unsigned target=0;
        int choice=game_menu(playing,&target);
        if(choice<MENU_LOAD)return choice;
        translator_restore(bottom);
        loading_begin("Restoring game",target?"NYLEVE FALLS":"VORTEX RIKERS");
        *save=save_read(choice-MENU_LOAD);
        if(*save){
            // Validate the target before releasing the running map.
            FILE *f=fopen(save_map(*save)?"nitro:/maps/nyleve.uds":"nitro:/maps/vortex.uds","rb");
            unsigned fields[24];
            int ok=f && fread(fields,sizeof(fields),1,f)==1 && fields[0]==0x4d534455 &&
                save_matches(*save,fields[21],fields[23]);
            if(f)fclose(f);
            if(ok)return choice;
            free(*save);*save=NULL;
        }
        loading_end();
        loading_begin("Unable to read save","LOAD FAILED");
        for(int i=0;i<60;i++)swiWaitForVBlank();
        loading_end();
    }
}
#endif
#endif
int main(void) {
    videoSetMode(MODE_0_3D);
    glInit();
    glEnable(GL_ANTIALIAS);
    glEnable(GL_BLEND);
    glClearColor(3,3,3,31);
    glClearPolyID(63);
    glClearDepth(0x7fff);
    glViewport(0,0,255,191);
    projection(0);
    texture_banks_init(); /* Remove the boot console C mapping before H writes. */
    videoSetModeSub(MODE_0_2D);
    setBrightness(2,0);
    vramSetBankH(VRAM_H_SUB_BG);
    /* Font tiles at 0, 2 KiB map at 8 KiB: both fit in bank H. */
#ifdef HAVE_CAMPAIGN
    bottom=consoleInit(NULL,0,BgType_Text4bpp,BgSize_T_256x256,4,0,false,true);
#else
    consoleInit(NULL,0,BgType_Text4bpp,BgSize_T_256x256,4,0,false,true);
#endif
    lcdMainOnTop();
    irqSet(IRQ_VBLANK,on_vblank);
    irqEnable(IRQ_VBLANK);
#ifdef HAVE_CAMPAIGN
    TIMER_DATA(0)=0;TIMER_CR(0)=TIMER_ENABLE|TIMER_DIV_1024;
    int mounted=nitroFSInit(NULL);
#ifdef HAVE_GAME_MENU
    if(mounted)loading_begin("Loading","UNREAL");
    storage_init(&menu_settings);
    // Keep the castle and the resident campaign map in separate heap lifetimes.
    Snapshot *save=NULL;
    int test_falls=0;
    if(mounted){
        loading_progress(25);
#ifdef HAVE_AUDIO
        audio_init();
#endif
        loading_progress(65);
        glEnable(GL_TEXTURE_2D);
        test_falls=choose_game(0,&save)==MENU_NYLEVE;
        if(!save)loading_begin("Loading",test_falls?"NYLEVE FALLS":"VORTEX RIKERS");
#ifdef HAVE_AUDIO
        mmStop();
        swiWaitForVBlank();swiWaitForVBlank();
        mmUnload(MOD_FLIGHT);
#endif
    }
#endif
    if (!mounted || !open_campaign_map(0)) {
#ifdef HAVE_GAME_MENU
        loading_end();
#endif
        printf("Cannot load campaign NitroFS.\n");
        while (1) swiWaitForVBlank();
    }
#endif
#ifdef HAVE_TEXTURES
#ifdef HAVE_GAME_MENU
    loading_progress(65);
#endif
    textures_init();
#endif
#ifdef HAVE_WEAPONS
#ifdef HAVE_GAME_MENU
    loading_progress(73);
#endif
    weapons_init();
#ifdef HAVE_SURFACE_DETAIL
    detail_init();
#endif
#ifdef HAVE_VORTEX_PROPS
    props_init();
#endif
#endif
#ifdef HAVE_BSP
    effects_init();
#if defined(HAVE_WORLD_EFFECTS) && defined(HAVE_CAMPAIGN)
    glow_init();
    world_effects_init();
#ifdef HAVE_DEBRIS
    debris_init();
#endif
#endif
#endif
#ifdef HAVE_WORLD_MIPS
    mip_load();
#endif
#if defined(HAVE_AUDIO) && !defined(HAVE_GAME_MENU)
    audio_init();
#endif
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
#ifdef HAVE_GAME_MENU
    loading_progress(86);
    hud_ready=loading_init_hud();
#else
    hud_ready=unreal_hud_init(NULL,NULL);
#endif
    if(hud_ready){
        console_open=0; /* Start with touch inventory. */
        /* GFX_VIEWPORT uses bottom-origin Y. BG tile maps use top-origin Y. */
        glViewport(0,192-HUD_VIEW_HEIGHT,255,191);
        scene_set_view_height(HUD_VIEW_HEIGHT);
    }
#endif
    World w;
    world_reset(&w);
#ifdef HAVE_BSP
    scene_reset(&bsp_scene,&retail_camera);
#ifdef HAVE_CAMPAIGN
    if (!player_reset(&campaign_player,&bsp_scene,loaded_map.unit_scale_q16) || !campaign_init(&campaign,&loaded_map,0)) {
#ifdef HAVE_GAME_MENU
        loading_end();
#endif
        printf("Cannot initialize campaign player.\n");while(1)swiWaitForVBlank();
    }
#ifdef HAVE_ACTOR_AUDIO
    audio_prepare_map();
#endif
    prepare_model_lights();
    campaign_player.health=12;retail_camera.pitch=8192;
    campaign_player.dynamic_open=campaign_open;campaign_player.dynamic_context=&campaign;
    player_camera(&campaign_player,&retail_camera);
    combat_campaign_reset(&combat);
#ifdef RENDER_BENCHMARK
    retail_camera.paused=1; /* Identical initial actor state for all variants. */
#endif
#else
    combat_reset(&combat);
#endif
#endif
#ifdef HAVE_PACKAGE
    package_valid=package_open(&loaded_package,package_data,sizeof(package_data));
#endif
    touchPosition previous={0};
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
    int captured_touch=0;
#endif
    int touching=0,frame=0,show_package=0,show_bsp=0;
#ifdef HAVE_BSP
    show_bsp=1;
    projection(show_bsp);
#endif
#ifdef HAVE_GAME_MENU
    apply_distance();
    campaign_start_skill(&campaign,menu_settings.skill,vblank_counter);
    console_open=menu_settings.stats;
#ifdef HAVE_AUDIO
    mmLoad(MOD_VORTEX);
    mmSetEffectsVolume(menu_settings.sound*128);
    start_map_music();
#endif
    /* Match checkpoint startup. Reserve the Vortex working set first so
     * returning from NyLeve never needs a larger contiguous allocation. */
    if(test_falls){
        campaign_player.health=100;
        switch_campaign_map(1,NULL);
        test_loadout();
    }
    if(save)load_checkpoint(save);
    loading_end();
#endif
    unsigned last_simulation_vblank=vblank_counter;
    reset_fps();
    while (1) {
        /* A long submission can cross one or more refreshes. Consume
         * elapsed ticks immediately instead of idling until another IRQ.
         * The render_interval check below still limits presentation. */
        if(vblank_counter==last_simulation_vblank)swiWaitForVBlank();
        unsigned now=vblank_counter,simulation_ticks=now-last_simulation_vblank;
        last_simulation_vblank=now;
        if (!simulation_ticks) simulation_ticks=1;
        if (simulation_ticks>4) simulation_ticks=4;
        scanKeys();
        diagnostics_poll();
        unsigned held=keysHeld(), down=keysDown();
#ifdef HAVE_GAME_MENU
        int new_game=0,retry=0;
        static int recovery_shown;
        if(!campaign.dead)recovery_shown=0;
        int recover=campaign.dead && campaign.death_ticks>=60 &&
            ((!recovery_shown && campaign.death_ticks>=120) || (down&(KEY_L|KEY_R|KEY_B|KEY_START)));
        if(recover || (!campaign.dead && (down&KEY_START) && !(held&KEY_SELECT))){
            recovery_shown=recover;
#ifdef HAVE_AUDIO
            sync_music_volume(1);
#ifdef HAVE_ACTOR_AUDIO
            campaign_audio_tick(1);
#endif
#endif
            int previous_stats=menu_settings.stats;
            save=NULL;
            int choice=choose_game(recover?2:1,&save);
            if(choice==MENU_RETRY){
                retry=1;choice=current_map?MENU_NYLEVE:MENU_NEW;
            }
            new_game=choice==MENU_NEW || choice==MENU_NYLEVE;
            apply_distance();
#ifdef HAVE_ACTOR_AUDIO
            if(!menu_settings.reverb)zone_reverb(0);
#endif
            if(save)load_checkpoint(save);
            if(new_game || previous_stats!=menu_settings.stats)console_open=menu_settings.stats;
#ifdef HAVE_AUDIO
            mmSetEffectsVolume(menu_settings.sound*128);
            sync_music_volume(0);
#endif
            touching=captured_touch=0;
            reset_fps();
            last_simulation_vblank=vblank_counter;
            if(!new_game)continue;
            translator_restore(bottom);
            int target=choice==MENU_NYLEVE;
            if(current_map!=target)switch_campaign_map(target,NULL);
            else loading_begin("Loading",target?"NYLEVE FALLS":"VORTEX RIKERS");
            down=held=0;
        }
#endif
#ifdef HAVE_CAMPAIGN
#ifdef HAVE_AUDIO
        if((down&KEY_X) && (held&KEY_R) && !(held&KEY_L)){
            music_muted=!music_muted;down&=~KEY_X;
#ifdef HAVE_GAME_MENU
            settings_write(&menu_settings);
#endif
        }
#endif
        if ((down&KEY_X) && (held&KEY_L) && !(held&KEY_R) && campaign.items.amount[ITEM_FLARE]) {
            campaign_throw_flare(&campaign,&campaign_player,&retail_camera);down&=~KEY_X;
        }
        if ((down&KEY_X) && campaign.has_translator) { campaign.show_message=!campaign.show_message;consoleClear(); }
#else
        if (down&KEY_X) {
            show_bsp=!show_bsp;
            consoleClear();
            projection(show_bsp);
            touching=0;
            reset_fps();
        }
#endif
        float key_turn=((held&KEY_R)!=0)*.035f-((held&KEY_L)!=0)*.035f;
#ifdef HAVE_CAMPAIGN
        key_turn=((held&KEY_A)!=0)*.035f-((held&KEY_Y)!=0)*.035f;
        unsigned fire_keys=(held&(KEY_X|KEY_SELECT)) ? 0 : held;
#endif
        float turn=key_turn,look=0;
#ifdef HAVE_CAMPAIGN
        int touch_change=0;
#endif
        if (held&KEY_TOUCH) {
            touchPosition now;
            touchRead(&now);
#if defined(HAVE_UNREAL_HUD) && defined(HAVE_CAMPAIGN)
            if(hud_ready){
                if(down&KEY_TOUCH){
                    captured_touch=0;
                    if(campaign.show_message && campaign.has_translator){
                        captured_touch=1;
                        if(tr_close_hit(now.px,now.py))campaign.show_message=0;
                    }else if(hud_view_tab(now.px,now.py)){
                        /* Consume this entire press, including any drag after
                         * the view changes. The next press can switch back. */
                        console_open=!console_open;
#ifdef HAVE_GAME_MENU
                        menu_settings.stats=console_open;
                        settings_write(&menu_settings);
#endif
                        captured_touch=1;
                    }else if(!console_open){
                        int slot=hud_touch_slot(now.px,now.py);
                        if(slot==HUD_TRANSLATOR_SLOT && campaign.has_translator){
                            campaign.show_message=1;captured_touch=1;
                        }else if(slot==HUD_FLARE_SLOT && campaign.items.amount[ITEM_FLARE]){
                            campaign_throw_flare(&campaign,&campaign_player,&retail_camera);
                            captured_touch=1;
                        }else if(slot>=HUD_WEAPONS && campaign.items.amount[slot-HUD_WEAPONS]){
                            if(!retail_camera.paused && !campaign.dead)campaign_toggle_item(&campaign,slot-HUD_WEAPONS);
                            captured_touch=1;
                        }else if(slot>=0 && slot<2 && (combat.owned&(1u<<slot))){
                            captured_touch=1;
                            if(combat.weapon!=slot && !retail_camera.paused && !campaign.dead)touch_change=1;
                        }
                    }
                }
                if(captured_touch)touching=0;
                else{
                    if(touching){
                        float speed=1;
                        int vertical=1;
#ifdef HAVE_GAME_MENU
                        speed=(menu_settings.sensitivity+4)*.125f;
                        if(menu_settings.inverted)vertical=-1;
#endif
                        turn+=(now.px-previous.px)*.008f*speed;
                        look-=(now.py-previous.py)*.006f*speed*vertical;
                    }
                    previous=now;touching=1;
                }
            }else
#endif
#if defined(HAVE_AUDIO) && !defined(HAVE_CAMPAIGN)
            if (now.py>170 && now.px>192) {
                if (down&KEY_TOUCH) {
                    music_muted=!music_muted;
                }
                touching=0;
            } else
#endif
            {
                if (touching) { turn+=(now.px-previous.px)*.008f; look-=(now.py-previous.py)*.006f; }
                previous=now;
                touching=1;
            }
        } else touching=0;
        if (show_bsp) {
#ifdef HAVE_CAMPAIGN
            if (!campaign.dead && (down&KEY_START) && (held&KEY_SELECT)) {
                switch_campaign_map(current_map^1,NULL);touching=0;last_simulation_vblank=vblank_counter;continue;
            }
#endif
#ifdef HAVE_BSP
            int reset=(down&KEY_SELECT) && (held&KEY_L) && (held&KEY_R);
#ifdef HAVE_CAMPAIGN
            if(campaign.dead)reset=0;
#endif
#ifdef HAVE_GAME_MENU
            reset|=new_game;
#endif
            if (reset) {
                scene_reset(&bsp_scene,&retail_camera);
#ifdef HAVE_CAMPAIGN
                player_reset(&campaign_player,&bsp_scene,loaded_map.unit_scale_q16);
#ifdef HAVE_ACTOR_AUDIO
                campaign_audio_reset();
                start_map_music();
#endif
                unsigned skill=campaign.skill;
#ifdef HAVE_GAME_MENU
                if(new_game && !retry)skill=menu_settings.skill;
#endif
                campaign_release(&campaign);campaign_init(&campaign,&loaded_map,0);
                campaign_start_skill(&campaign,skill,vblank_counter);
                prepare_model_lights();
#ifdef HAVE_ACTOR_AUDIO
                audio_prepare_map();
#endif
                campaign_player.dynamic_open=campaign_open;campaign_player.dynamic_context=&campaign;
                campaign_player.health=current_map ? 100 : 12;
                retail_camera.pitch=current_map ? bsp_scene.pitch : 8192;
                player_camera(&campaign_player,&retail_camera);combat_campaign_reset(&combat);
                reset_fps();
#ifdef HAVE_WEAPONS
                release_automag();
#endif
#else
                combat_reset(&combat);
#endif
            }
#ifdef HAVE_GAME_MENU
            if(new_game){
                test_loadout();
                loading_end();last_simulation_vblank=vblank_counter;continue;
            }
#else
            if (down&KEY_START) {
                retail_camera.paused=!retail_camera.paused;
            }
#endif
#ifdef HAVE_AUDIO
            sync_music_volume(retail_camera.paused);
#endif
            for (unsigned tick=0;tick<simulation_ticks;tick++) {
#ifdef HAVE_CAMPAIGN
                unsigned physics_start=TIMER_DATA(0);
#endif
#ifdef HAVE_AUDIO
                int32_t old_x=retail_camera.position[0],old_z=retail_camera.position[2];
#endif
#ifdef HAVE_CAMPAIGN
#ifdef HAVE_AUDIO
                int old_health=campaign_player.health;
                unsigned old_landings=campaign_player.landings;
#endif
                player_tick(&campaign_player,&bsp_scene,&retail_camera,!!(held&KEY_UP)-!!(held&KEY_DOWN),
                            !!(held&KEY_RIGHT)-!!(held&KEY_LEFT),campaign_player.swimming?!!(held&KEY_B):(tick==0 && !!(down&KEY_B)),
                            (int)((key_turn+(turn-key_turn)/simulation_ticks)*5215.189f),
                            (int)(look/simulation_ticks*5215.189f));
                tick_weapon_bob();
#ifdef HAVE_AUDIO
                int speed=campaign_player.landing_speed;
#endif
                campaign_tick(&campaign,&campaign_player,&combat,&retail_camera);
                if(campaign.dead){
                    campaign.show_message=0;
                    combat.flash=combat.beam_life=combat.impact_life=0;
                    campaign_death_view(&campaign,&campaign_player,&retail_camera,
                        (int)((key_turn+(turn-key_turn)/simulation_ticks)*5215.189f),
                        (int)(look/simulation_ticks*5215.189f));
                }
#ifdef HAVE_WEAPONS
                if((combat.owned&2) && !mag_model){
                    if((int)(campaign.ticks-mag_retry_tick)>=0 || campaign.ticks<2){
                        acquire_automag();mag_retry_tick=mag_model?0:campaign.ticks+60;
                    }
                }
#endif
#ifdef HAVE_AUDIO
                if(campaign_player.landings!=old_landings && !campaign.in_water){
                    if(speed>102){mmEffect(SFX_PLAYER_LAND);audio_landings++;}
                    if(speed>423)player_voice(SFX_PLAYER_LAND_GRUNT,1);
                }
                static unsigned last_pain;
                if(old_health>0 && campaign_player.health<=0){player_voice(SFX_PLAYER_DEATH,2);audio_deaths++;}
                else if(campaign_player.health<old_health && (!last_pain || campaign.ticks-last_pain>=18)){
                    int damage=old_health-campaign_player.health;
                    player_voice(damage<8?SFX_PLAYER_PAIN1:damage<25?SFX_PLAYER_PAIN2:SFX_PLAYER_PAIN3,damage<8?4:damage<25?8:16);last_pain=campaign.ticks;audio_pain++;
                }
                if (campaign.pickup_sound) {
                    const unsigned sounds[]={0,SFX_HEALTH_PICKUP,SFX_WEAPON_PICKUP,SFX_ARMOR_PICKUP,SFX_TRANSLATOR_MESSAGE,SFX_INVENTORY_PICKUP,SFX_SUIT_PICKUP};
                    mmEffect(sounds[campaign.pickup_sound]);
                }
#endif
#else
                scene_tick(&bsp_scene,&retail_camera,!!(held&KEY_UP)-!!(held&KEY_DOWN),
                           !!(held&KEY_RIGHT)-!!(held&KEY_LEFT),!!(held&KEY_Y)-!!(held&KEY_B),
                           (int)((key_turn+(turn-key_turn)/simulation_ticks)*5215.189f),
                           (int)(look/simulation_ticks*5215.189f));
#endif
#ifdef HAVE_CAMPAIGN
                int event=campaign_weapon_tick(&campaign,&combat,&loaded_map.scene,&retail_camera,!!(fire_keys&KEY_L),!!(fire_keys&KEY_R),tick==0 && (touch_change || !!(down&KEY_SELECT)) && !reset);
#else
                int event=combat_tick(&combat,&bsp_scene,&retail_camera,!!(held&KEY_A),
                                      tick==0 && !!(down&KEY_SELECT) && !reset);
#endif
#ifdef HAVE_CAMPAIGN
                if(event==1)campaign_shot(&campaign,&combat,combat.weapon ? 17 : 15);
#endif
#ifdef HAVE_AUDIO
                #ifdef HAVE_CAMPAIGN
                if(event==1 && combat.weapon && mag_sounds[0])mmEffect(SFX_MAG_SHOT);
                if(event==2 && combat.weapon && mag_sounds[1])mmEffect(SFX_WEAPON_SELECT);
#else
                if (event==1 && combat.weapon) mmEffect(SFX_MAG_SHOT);
                if (event==2 && combat.weapon) mmEffect(SFX_WEAPON_SELECT);
#endif
#ifdef HAVE_CAMPAIGN
                dispersion_audio();
                campaign.impact_sound=0;
                static unsigned heard_jumps;
                if(campaign_player.jumps!=heard_jumps){heard_jumps=campaign_player.jumps;mmEffect(SFX_PLAYER_JUMP);}
#endif
                static unsigned step_tick=0;
                if ((old_x!=retail_camera.position[0] || old_z!=retail_camera.position[2])
#ifdef HAVE_CAMPAIGN
                    && campaign_player.grounded
#endif
                    ) {
                    if (++step_tick%24==0) {
#ifdef HAVE_CAMPAIGN
                        if(campaign.skill>1 && !combat.flash)
                            campaign_noise(&campaign,retail_camera.position,50*campaign.skill);
                        const unsigned steps[]={SFX_STONE_STEP1,SFX_STONE_STEP2,SFX_STONE_STEP3};mmEffect(steps[(step_tick/24)%3]);
#else
                        mmEffect(SFX_METAL_STEP);
#endif
                    }
                }
#endif
                #ifdef HAVE_ACTOR_AUDIO
                campaign_audio_tick(retail_camera.paused);
                #endif
                (void)event;
#ifdef HAVE_CAMPAIGN
                profile_physics=timer_elapsed(physics_start);
                sample.simulation+=profile_physics;
#endif
            }
#endif
#ifdef HAVE_CAMPAIGN
            if (*campaign.travel_url) {
                char url[128],portal[64]={0};strncpy(url,campaign.travel_url,sizeof(url)-1);url[127]=0;
                char *tag=strchr(url,'#');
                if (tag) { *tag++=0;char *options=strchr(tag,'?');if(options)*options=0;strncpy(portal,tag,sizeof(portal)-1); }
                campaign.travel_url[0]=0;
                if (!strcasecmp(url,"nyleve")) { switch_campaign_map(1,portal);last_simulation_vblank=vblank_counter; }
            }
            // Only presentation is capped. Simulation and input above run
            // against elapsed VBlanks in both modes.
#ifdef HAVE_GAME_MENU
            if (vblank_counter-last_campaign_render<render_interval()) continue;
#else
            if (vblank_counter-last_campaign_render<2) continue;
#endif
            last_campaign_render=vblank_counter;
#endif
#ifdef HAVE_CAMPAIGN
            SceneCamera aim_camera=retail_camera;
            if(campaign.shake_ticks && !retail_camera.paused){int shake=(int)((campaign.ticks*1103515245u+12345u)>>16)&511;retail_camera.pitch+=(shake-256)*campaign.shake_magnitude/2000;}
#endif
            bsp_view();
#ifdef HAVE_CAMPAIGN
            retail_camera=aim_camera;
#endif
            continue;
        }
        if (down&KEY_A) { show_package=!show_package; consoleClear(); }
        if (down&KEY_SELECT) world_reset(&w);
        if (down&KEY_START) w.paused=!w.paused;
#ifdef HAVE_AUDIO
        sync_music_volume(w.paused);
#endif
        world_tick(&w,!!(held&KEY_UP)-!!(held&KEY_DOWN),
                   !!(held&KEY_RIGHT)-!!(held&KEY_LEFT),turn,look);
        render(&w);
        if (frame++%6==0) {
            if (show_package) package_hud(); else hud(&w);
        }
    }
}
