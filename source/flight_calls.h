#ifndef FLIGHT_CALLS_H
#define FLIGHT_CALLS_H
// At the fixed camera poses, only these Bird1.Circle turns and one Nali
// cough are within earshot. Distances and camera-right offsets in Unreal units.
static const struct {u16 frame,distance; s16 right; u16 radius;} flight_cues[]={
    {320,1284,-87,1600},
    {400,1509,-997,1600},{400,1123,-912,1600},
    {480,1337,-1231,1600},{480,1125,-741,1600},
    {480,944,-635,1600},{480,1597,-1565,1600},
    {500,682,338,800}
};
// Bird1.PlayCall uses the same call1m sample as the Manta.
static const unsigned call_ids[]={SFX_NY_MANTA0,SFX_FLIGHT_CALL2B,SFX_FLIGHT_COUGH1N};
static mm_sfxhand call_handles[3];
static unsigned call_seed,call_loaded;
static volatile unsigned call_played[3];
static void calls_start(void){
    call_seed=2071;
    call_loaded=0;
    for(unsigned i=0;i<3;i++){
        call_handles[i]=call_played[i]=0;
        if(!mmLoadEffect(call_ids[i]))call_loaded|=1u<<i;
    }
}
static void calls_tick(unsigned previous,unsigned frame){
    for(unsigned i=0;i<sizeof(flight_cues)/sizeof(*flight_cues);i++){
        const __typeof__(*flight_cues) *c=&flight_cues[i];
        if(previous<=frame ? (c->frame<=previous || c->frame>frame)
                           : (c->frame<=previous && c->frame>frame))continue;
        int id=2,rate=1024,gain=255;
        if(c->radius==1600){
            // 20% per turn, then a 40/60 split and the PC pitch ranges.
            call_seed=call_seed*1664525u+1013904223u;
            if((call_seed>>16)%5)continue;
            id=(call_seed>>20)%5<2 ? 0:1;
            rate=id?819+call_seed%411:1024+call_seed%718;
            gain+=(call_seed>>8)&255;
        }
        if(!(call_loaded&(1u<<id)) || !menu_settings.sound || !(flight_effects&AMBIENT_ON))continue;
        int volume=gain*(c->radius-c->distance)/c->radius;
        if(!volume)continue;
        mm_sound_effect fx={.id=call_ids[id],.rate=rate,.volume=volume>255?255:volume,
                            .panning=128+104*c->right/(c->distance+64)};
        if(call_handles[id])mmEffectCancel(call_handles[id]);
        call_handles[id]=mmEffectEx(&fx);
        if(call_handles[id])call_played[id]++;
    }
}
static void calls_stop(void){
    for(unsigned i=0;i<3;i++)if(call_handles[i])mmEffectCancel(call_handles[i]);
    swiWaitForVBlank();
    for(unsigned i=0;i<3;i++)if(call_loaded&(1u<<i))mmUnloadEffect(call_ids[i]);
}
#endif
