#include "campaign.h"
#include <assert.h>
#include <stdio.h>

/* The retail BSP alone admits a sight ray from outside the closed medical
 * corridor. The mover must hide the player until the encounter is reachable. */
static void check_pistol_escape(MapFile *map) {
    Campaign campaign;
    Player player;
    Combat combat;
    SceneCamera camera;
    assert(campaign_init(&campaign,map,0));
    assert(player_reset(&player,&map->scene,map->unit_scale_q16));
    scene_reset(&map->scene,&camera);
    combat_campaign_reset(&combat);
    unsigned runner=map->actor_count,pistol=map->actor_count;
    for(unsigned i=0;i<map->actor_count;i++){
        if(map->actors[i].export_index==7548)runner=i; /* SkaarjWarrior0 */
        if(map->actors[i].type==ACTOR_DISPERSION)pistol=i;
    }
    assert(runner<map->actor_count && pistol<map->actor_count);
    assert((unsigned)map->actors[runner].data[7]==pistol+1);
    const int outside[3]={3731,-3947,6596};
    for(int j=0;j<3;j++)player.position[j]=outside[j]*65536;
    ActorState *state=&campaign.states[runner];
    for(int tick=0;tick<160;tick++)campaign_tick(&campaign,&player,&combat,&camera);
    assert(!state->phase && !state->used && !combat.owned);
    /* Cross the medical door without ever touching the weapon. */
    const int corridor[3]={4268,-3947,4664};
    for(int j=0;j<3;j++)player.position[j]=corridor[j]*65536;
    int first_goal=-1,final_goal=-1;
    for(int tick=0;tick<200;tick++){
        campaign_tick(&campaign,&player,&combat,&camera);
        if(first_goal<0)first_goal=state->last_sound;
        if(!state->used)final_goal=state->last_sound;
    }
    assert(!combat.owned && !campaign.states[pistol].used);
    assert(first_goal>=0 && final_goal>=0 && first_goal!=final_goal);
    assert(map->actors[first_goal].data[0]==map->actors[final_goal].tag);
    assert(map->actors[final_goal].data[1] && state->used);
    assert(state->position[0]>map->actors[runner].position[0]+4000);
    campaign_release(&campaign);
}

int main(void) {
    const char *files[]={"build/campaign/vortex/Vortex2.uds","build/campaign/nyleve/NyLeve.uds"};
    for (int map_index=0;map_index<2;map_index++) {
        MapFile map;
        if (!map_file_load(&map,files[map_index])) { puts("SKIP absent campaign fixture");continue; }
        if(map_index==0)check_pistol_escape(&map);
        Player player;assert(player_reset(&player,&map.scene,map.unit_scale_q16));
        SceneCamera camera;scene_reset(&map.scene,&camera);
        for (int i=0;i<300;i++) player_tick(&player,&map.scene,&camera,0,0,0,0,0);
        assert(player.grounded);
        printf("Grounded %s at %d %d %d\n",files[map_index],camera.position[0],camera.position[1],camera.position[2]);
        Campaign campaign;assert(campaign_init(&campaign,&map,0));
        assert(campaign.dropped_sounds==0);
        unsigned expected=0;
        for(unsigned i=0;i<map.actor_count;i++){
            const ActorDef *a=&map.actors[i];
            if(a->type==ACTOR_DYNAMIC_SOUND && a->data[0] && a->data[10]){
                assert(expected<campaign.sound_count && !campaign.sounds[expected].loop);
                assert(campaign.sounds[expected].actor==i);
                expected++;
            }
        }
        assert(expected==campaign.sound_count && expected==(map_index?14u:21u));
        Combat combat;combat_campaign_reset(&combat);assert(combat.weapon==-1 && !combat.owned);
        player.health=12;
        unsigned tested=0,types=0;
        for (unsigned i=0;i<map.actor_count;i++) {
            const ActorDef *a=&map.actors[i];
            if (a->type!=ACTOR_HEALTH && a->type!=ACTOR_DISPERSION && a->type!=ACTOR_AUTOMAG && a->type!=ACTOR_TRANSLATOR) continue;
            if(types&(1u<<a->type))continue;
            types|=1u<<a->type;
            if(a->type==ACTOR_HEALTH)player.health=12;
            for (unsigned j=0;j<map.actor_count;j++) campaign.states[j].enabled=j==i;
            for (int j=0;j<3;j++) player.position[j]=(int32_t)a->position[j]*65536;
            campaign_tick(&campaign,&player,&combat,&camera);
            assert(campaign.states[i].used);
            if (a->type==ACTOR_HEALTH) assert(player.health>12);
            if (a->type==ACTOR_DISPERSION) assert(combat.owned&1);
            if (a->type==ACTOR_AUTOMAG) assert(combat.owned&2);
            if (a->type==ACTOR_TRANSLATOR) assert(campaign.has_translator);
            int health=player.health;unsigned ammo0=combat.ammo[0],ammo1=combat.ammo[1];
            campaign_tick(&campaign,&player,&combat,&camera);
            assert(player.health==health && combat.ammo[0]==ammo0 && combat.ammo[1]==ammo1);
            tested++;

        }
        assert(tested>=3 && (types&(1u<<ACTOR_TRANSLATOR)));
        assert(types&(1u<<(map_index ? ACTOR_AUTOMAG : ACTOR_DISPERSION)));
        campaign_release(&campaign);map_file_unload(&map);
    }
    puts("PASS: both retail spawns settle; unarmed inventory and original-location pickups consume once");
}
