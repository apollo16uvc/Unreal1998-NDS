#include <assert.h>
#include <math.h>
static int sinLerp(int angle) {
    return (int)lround(sin(angle*(6.28318530718/32768))*4096);
}
#include "model_lighting.h"
#include "vortex_props.h"

static void movement(void) {
    /* Two quads, front is translucent and far has an animated corner.
     * Their normals face the camera. The two halves share a diagonal. */
    const int16_t triangles[][9]={{-200,-200,20,200,-200,20,200,200,20},
                                   {-200,-200,0,200,-200,0,200,200,0}};
    SceneTree tree={{-200,-200,0},{200,200,20},0,2,0};
    SceneFace faces[]={{{0,0,16384},20},{{0,0,16384},0}};
    uint16_t colors[]={31,32768};
    uint16_t corners[]={6,6,6,32768},records[]={6,32768,24};
    uint8_t flags[]={24,16};
    Scene s={.tree=&tree,.faces=faces,.triangles=triangles,.colors=colors,.flags=flags};
    WorldLighting l={.corners=corners,.records=records};
    ModelProbe q={0};
    int32_t p[]={-180,180,60};
    assert(model_light(&q,&s,&l,p,10,0)==6);
    assert(q.count==1);
    l.level[0]=64;
    unsigned bright=model_light(&q,&s,&l,p,11,0);
    assert(bright>=27);
    p[0]+=50;
    assert(model_light(&q,&s,&l,p,12,0)==bright && q.anchor[0]==-180);
    p[0]=180;p[1]=-180;
    unsigned faded=model_light(&q,&s,&l,p,13,0);
    assert(faded<bright && faded>6);
    assert(model_light(&q,&s,&l,p,21,0)==6);
    assert(q.state==PROBE_STATIC);
    q.state=PROBE_WARM;q.last=0;p[0]=50;
    assert(model_light(&q,&s,&l,p,22,0)==6);
    q.state=PROBE_EMPTY;flags[0]=16;
    assert(model_light(&q,&s,&l,p,22,0)==31);
    q.state=PROBE_EMPTY;colors[0]=30*1057;
    assert(model_light(&q,&s,&l,p,23,0)==10*1057);
}

int main(void){
    movement();
    MapFile m={0};WorldLighting l={0};Campaign c;
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    assert(light_load(&l,&m,"build/nitrofs/maps/vortex.lit"));
    assert(campaign_init(&c,&m,0));light_tick(&l,&c);
    unsigned props=0,movers=0,animated=0;
    for(unsigned i=0;i<PROP_INSTANCE_COUNT+m.mover_count;i++){
        int32_t p[3];
        if(i<PROP_INSTANCE_COUNT){
            memcpy(p,c.states[prop_instances[i].actor].position,sizeof(p));
        }else{
            const SceneBounds *b=&c.movers.states[i-PROP_INSTANCE_COUNT].bounds;
            for(int j=0;j<3;j++)p[j]=(b->low[j]+b->high[j])/2;
        }
        ModelProbe q={0};
        int sampled=probe_gather(&q,&m.scene,&l,p);
        q.state=PROBE_WARM;q.changed=0u-PROBE_BLEND;
        unsigned rgb=model_light(&q,&m.scene,&l,p,0,0);
        assert(q.count<=18);
        for(unsigned j=0;j<q.count;j++)assert(q.tags[j]&32768);
        if(sampled){
            if(i<PROP_INSTANCE_COUNT)props++;else movers++;
        }
        for(unsigned tick=1;tick<=90;tick++){
            c.ticks=tick;light_tick(&l,&c);
            unsigned next=model_light(&q,&m.scene,&l,p,tick,0);
            assert(next<32768);
            if(next!=rgb){animated++;break;}
        }
        c.ticks=0;light_tick(&l,&c);
    }
    printf("%u/%u props and %u/%u movers sampled, %u changed under animation\n",
           props,PROP_INSTANCE_COUNT,movers,m.mover_count,animated);
    assert(props==PROP_INSTANCE_COUNT && movers>=30 && animated);
    campaign_release(&c);light_close(&l);map_file_unload(&m);
}
