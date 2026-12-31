#include "player.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

static int32_t fixed_world(const Player *p,int world) { return (int32_t)((int64_t)p->scale*world); }
static int32_t world_rate(const Player *p,int world,int divisor) { return (int32_t)((int64_t)p->scale*world/divisor); }
static int32_t rounded(int32_t fixed) { return (fixed+(fixed<0 ? -32768 : 32768))/65536; }
/* The map hull is immutable for a level. Reuse repeated ground, step and
 * jump probes across ticks, but always query the current movers and actors.
 * The existing per-tick cache below still handles identical dynamic probes. */
static struct { int32_t p[3]; int result; } hull[64];
static const Scene *hull_scene;
static int hull_scale;
static int static_clear(Player *p,const Scene *s,const int32_t at[3],const int32_t extent[3]){
    if(hull_scene!=s || hull_scale!=p->scale){
        memset(hull,0,sizeof(hull));hull_scene=s;hull_scale=p->scale;
    }
    unsigned h=((unsigned)at[0]*73u+(unsigned)at[1]*23u+(unsigned)at[2])&63;
    if(!hull[h].result || memcmp(hull[h].p,at,sizeof(hull[h].p))){
        memcpy(hull[h].p,at,sizeof(hull[h].p));
        hull[h].result=scene_box_open(s,at,extent)?1:-1;
    }
    return hull[h].result>0;
}
static int clear_at(Player *p,const Scene *scene,const int32_t position[3]) {
    int32_t point[3],extent[3]={rounded(fixed_world(p,17)),rounded(fixed_world(p,39)),rounded(fixed_world(p,17))};
    for (int j=0;j<3;j++) { point[j]=rounded(position[j]);if (extent[j]<1) extent[j]=1; }
    for(unsigned i=0;i<p->cache_count;i++) if(!memcmp(point,p->collision_cache[i].point,sizeof(point)))return p->collision_cache[i].open;
    int open=static_clear(p,scene,point,extent) && (!p->dynamic_open || p->dynamic_open(p->dynamic_context,point,extent));
    unsigned slot=p->cache_next++%8;
    memcpy(p->collision_cache[slot].point,point,sizeof(point));p->collision_cache[slot].open=open;
    if(p->cache_count<8)p->cache_count++;
    return open;
}
void player_camera(const Player *p,SceneCamera *camera) {
    for (int j=0;j<3;j++) camera->position[j]=rounded(p->position[j]+(j==1 ? p->eye : 0));
}
int player_reset(Player *p,const Scene *scene,int unit_scale_q16) {
    hull_scene=NULL;
    *p=(Player){.scale=unit_scale_q16,.health=100};
    if (unit_scale_q16<=0) return 0;
    for (int j=0;j<3;j++) p->position[j]=scene->spawn[j]*65536;
    p->position[1]-=fixed_world(p,24);
    p->eye=fixed_world(p,23);
    for (int i=0;i<65;i++) {
        if (clear_at(p,scene,p->position)) return 1;
        p->position[1]+=fixed_world(p,1);
    }
    return 0;
}
static int move_axis(Player *p,const Scene *scene,int axis,int32_t delta) {
    if (!delta) return 1;
    int32_t candidate[3];memcpy(candidate,p->position,sizeof(candidate));candidate[axis]+=delta;
    if (clear_at(p,scene,candidate)) { p->position[axis]=candidate[axis];return 1; }
    unsigned low=0,high=65536;
    for (int i=0;i<16;i++) {
        /* Collision coordinates are whole model units. Stop subdividing once
         * the entire remaining interval is below that precision. */
        if ((int64_t)abs(delta)*(high-low)<=65536) break;
        unsigned middle=(low+high)/2;
        candidate[axis]=p->position[axis]+(int32_t)((int64_t)delta*middle/65536);
        if (clear_at(p,scene,candidate)) low=middle;else high=middle;
    }
    p->position[axis]+=(int32_t)((int64_t)delta*low/65536);
    return 0;
}
static int try_step(Player *p,const Scene *scene,int axis,int32_t delta) {
    int32_t old[3];memcpy(old,p->position,sizeof(old));
    int32_t height=fixed_world(p,25);
    /* A low ceiling can limit the rise without preventing a smaller step. */
    move_axis(p,scene,1,height);
    if (p->position[1]-old[1]<65536 || !move_axis(p,scene,axis,delta)) {
        memcpy(p->position,old,sizeof(old));return 0;
    }
    move_axis(p,scene,1,-height);
    p->eye-=p->position[1]-old[1];
    p->steps++;
    return 1;
}
/* Only probe after walking and a normal step both failed. Test the
 * standing hull through the rise and over the lip at the jump apex.
 * The actual jump still goes through normal per-axis collision. */
static int can_hop(Player *p,const Scene *scene,int axis,int desired) {
    if (abs(desired)<world_rate(p,180,60) ||
        (desired>0 ? p->velocity[axis]<=0 : p->velocity[axis]>=0)) return 0;
    int32_t q[3];memcpy(q,p->position,sizeof(q));
    q[1]+=fixed_world(p,52);
    if (!clear_at(p,scene,q)) return 0;
    int dir=desired>0?1:-1;
    q[axis]+=fixed_world(p,dir*8);
    if (!clear_at(p,scene,q)) return 0;
    q[axis]+=fixed_world(p,dir*12);
    if (!clear_at(p,scene,q)) return 0;
    q[1]-=fixed_world(p,27);
    return !clear_at(p,scene,q);
}
static int32_t approach(int32_t value,int32_t goal,int32_t amount) {
    if (value<goal) return value+amount>goal ? goal : value+amount;
    return value-amount<goal ? goal : value-amount;
}
/* PlayerSwimming uses the view axes, 200 UU/s and fluid friction 1.2.
 * Human buoyancy 99 against mass 100 leaves 1% of normal gravity. */
static void swim(Player *p,const Scene *scene,SceneCamera *camera,int forward,int strafe,int rise){
    int32_t f[3],r[3],u[3],dir[3];
    scene_axes(camera,f,r,u);
    p->grounded=p->hop_axis=0;
    int length2=0;
    for(int j=0;j<3;j++){
        dir[j]=forward*f[j]+strafe*r[j]+(j==1 && rise?4096:0);
        length2+=dir[j]*dir[j];
    }
    int length=length2?(int)sqrt(length2):1;
    int accel=world_rate(p,2048,3600),speed=world_rate(p,200,60);
    int64_t v2=0;
    for(int j=0;j<3;j++){
        int v=p->velocity[j];
        v-=v/50;
        v+=(int)((int64_t)accel*dir[j]/length);
        if(j==1)v-=world_rate(p,950,360000);
        p->velocity[j]=v;
        v2+=(int64_t)v*v;
    }
    if(v2>(int64_t)speed*speed){
        int norm=(int)sqrt((double)v2);
        for(int j=0;j<3;j++)p->velocity[j]=(int)((int64_t)p->velocity[j]*speed/norm);
    }
    for(int j=0;j<3;j++){
        if(move_axis(p,scene,j,p->velocity[j]))continue;
        if(j!=1 && !try_step(p,scene,j,p->velocity[j]) && rise && p->swimming==1){
            /* Head clear of water, test the lip before boosting onto it. */
            int32_t q[3];memcpy(q,p->position,sizeof(q));
            q[1]+=fixed_world(p,44);q[j]+=p->velocity[j];
            if(clear_at(p,scene,q))p->velocity[1]=world_rate(p,364,60);
        }
        p->velocity[j]=0;
    }
    player_camera(p,camera);
}
void player_tick(Player *p,const Scene *scene,SceneCamera *camera,int forward,int strafe,int jump,int turn,int look) {
    if (camera->paused) return;
    if(p->health<=0){p->velocity[0]=p->velocity[1]=p->velocity[2]=0;player_camera(p,camera);return;}
    /* Geometry may move between ticks; cached queries never cross a tick. */
    p->cache_count=0;p->cache_next=0;
    scene_tick(scene,camera,0,0,0,turn,look);
    int32_t target_eye=fixed_world(p,23);
    p->eye+=(target_eye-p->eye)/5;
    if(p->swimming){swim(p,scene,camera,forward,strafe,jump);return;}
    int32_t probe[3];memcpy(probe,p->position,sizeof(probe));probe[1]-=65536;
    if (p->grounded && clear_at(p,scene,probe)) p->grounded=0;
    if (jump && p->grounded) {
        p->velocity[1]=world_rate(p,325,60);p->grounded=0;p->jumps++;
    }
    SceneCamera horizontal=*camera;horizontal.pitch=0;
    int32_t f[3],r[3],u[3];scene_axes(&horizontal,f,r,u);
    int32_t speed=world_rate(p,400,60);
    if (forward && strafe) speed=(int32_t)((int64_t)speed*181/256);
    int32_t acceleration=world_rate(p,p->grounded ? 2048 : 102,3600);
    for (int j=0;j<3;j+=2) {
        int32_t desired=(int32_t)(((int64_t)f[j]*forward+(int64_t)r[j]*strafe)*speed/4096);
        if (!forward && !strafe && p->grounded) p->velocity[j]=(int32_t)((int64_t)p->velocity[j]*52/60);
        else p->velocity[j]=approach(p->velocity[j],desired,acceleration);
        if (abs(p->velocity[j])<p->scale/100) p->velocity[j]=0;
        int32_t old[3];memcpy(old,p->position,sizeof(old));
        if (!move_axis(p,scene,j,p->velocity[j])) {
            int32_t contact=p->position[j];
            memcpy(p->position,old,sizeof(old));
            if (!p->grounded || !try_step(p,scene,j,p->velocity[j])) {
                /* Failed step restores the starting hull. Reuse the sweep. */
                p->position[j]=contact;
                if (p->grounded && can_hop(p,scene,j,desired)) {
                    p->velocity[1]=world_rate(p,325,60);
                    p->grounded=0;p->jumps++;p->hop_axis=j+1;
                    p->velocity[j]=desired/2;
                }
                /* Preserve push only until this lip clears or input stops. */
                if (p->hop_axis!=j+1 || p->velocity[1]<=0 ||
                    !desired || (desired>0)!=(p->velocity[j]>0)) p->velocity[j]=0;
            }
        }
    }
    if (!p->grounded) p->velocity[1]-=world_rate(p,950,3600);
    else p->velocity[1]=0;
    int32_t terminal=-world_rate(p,2500,60);
    if (p->velocity[1]<terminal) p->velocity[1]=terminal;
    if (!move_axis(p,scene,1,p->velocity[1])) {
        if (p->velocity[1]<0) {
            if(!p->grounded){
                p->landings++;
                p->landing_speed=(int)((-(int64_t)p->velocity[1]*60+p->scale/2)/p->scale);
            }
            p->grounded=1;
        }
        p->velocity[1]=0;
    }
    if(p->velocity[1]<=0)p->hop_axis=0;
    player_camera(p,camera);
}
