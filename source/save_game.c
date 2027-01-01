#include "save_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <sys/stat.h>
#ifdef __NDS__
#include <nds.h>
#include <fat.h>
#endif

/* Only the contiguous, pointer-free portions of the live state are stored.
 * Map references, derived geometry, callbacks and queues are rebuilt. */
#define SPAN(first,after) (offsetof(Campaign,after)-offsetof(Campaign,first))
struct Snapshot {
    SlotInfo info;
    unsigned actors,movers;
    SceneCamera camera;
    Combat combat;
    int hop;
    unsigned char player[offsetof(Player,dynamic_open)];
    unsigned char events[SPAN(pending,movers)];
    unsigned char effects[SPAN(sounds,blockers)];
    unsigned char inventory[SPAN(water_known,medical_door)];
    unsigned flash,impact_cursor;
    ImpactLight impacts[4];
    ActorState states[];
};
typedef struct {unsigned magic,version,generation,bytes,checksum;SlotInfo info;} Record;
enum { FORMAT=77, MAX_BODY=128*1024, SETTINGS=3 };
static const char *root;
static Snapshot *session[3];
static size_t legacy_size(unsigned n,unsigned m){
    return sizeof(Snapshot)+n*sizeof(ActorState)+m*sizeof(MoverState);
}
/* Append the search state after movers, preserving all old offsets. */
#define MEMORY_BYTES sizeof(((Campaign *)0)->memory)
static size_t payload(unsigned n,unsigned m){
    return legacy_size(n,m)+MEMORY_BYTES+sizeof(Survival);
}
static unsigned checksum(unsigned hash,const void *ptr,size_t n){
    const unsigned char *p=ptr;
    while(n--)hash=(hash^*p++)*16777619u;
    return hash;
}
static unsigned sum(Record r,const void *data){
    r.checksum=0;
    return checksum(checksum(2166136261u,&r,sizeof(r)),data,r.bytes);
}
static FILE *record_open(unsigned slot,int side,const char *mode){
    char path[64];
    if(slot==SETTINGS)snprintf(path,sizeof(path),"%s/settings.%c",root,'a'+side);
    else snprintf(path,sizeof(path),"%s/game%u.%c",root,slot+1,'a'+side);
    return fopen(path,mode);
}
static int header(FILE *f,unsigned slot,Record *r){
    return f && fread(r,sizeof(*r),1,f)==1 && r->magic==0x55445300u+slot &&
        r->version==FORMAT && r->generation && r->info.map<=1 && r->info.skill<4 &&
        (slot==SETTINGS?(r->bytes==sizeof(MenuSettings) || r->bytes==offsetof(MenuSettings,flyby_stats)):r->bytes>=sizeof(Snapshot) && r->bytes<=MAX_BODY);
}
/* The title flyby has less RAM free than one save. Check the slot
 * metadata against the actual data without allocating a snapshot. */
static int intact(FILE *f,Record r){
    unsigned expected=r.checksum;
    r.checksum=0;
    unsigned hash=checksum(2166136261u,&r,sizeof(r));
    unsigned char buf[512];
    for(unsigned left=r.bytes;left;){
        unsigned n=left>sizeof(buf)?sizeof(buf):left;
        if(fread(buf,1,n,f)!=n)return 0;
        hash=checksum(hash,buf,n);left-=n;
    }
    return hash==expected;
}
/* Try both generations. A short write or a damaged newest copy must not
 * prevent a load or make the next save overwrite the last good copy. */
static int latest(unsigned slot,Record *best,void **result){
    int side=-1;
    *best=(Record){0};
    if(result)*result=NULL;
    for(int i=0;i<2;i++){
        FILE *f=record_open(slot,i,"rb");
        if(!f)continue;
        Record r;
        if(header(f,slot,&r) && r.generation>best->generation){
            void *data=result?malloc(r.bytes):NULL;
            if((!result && intact(f,r)) || (data && fread(data,1,r.bytes,f)==r.bytes && sum(r,data)==r.checksum)){
                if(result){free(*result);*result=data;}
                *best=r;side=i;
            }else free(data);
        }
        fclose(f);
    }
    return side;
}
static int store(unsigned slot,const void *data,unsigned bytes,SlotInfo info){
    Record old;
    int side=latest(slot,&old,NULL);
    Record r={0x55445300u+slot,FORMAT,old.generation+1,bytes,0,info};
    r.checksum=sum(r,data);
    FILE *f=record_open(slot,side==0,"wb");
    if(!f)return 0;
    int ok=fwrite(&r,sizeof(r),1,f)==1 && fwrite(data,1,bytes,f)==bytes;
    if(fclose(f) || !ok)return 0;
    Record verify;
    int copy=latest(slot,&verify,NULL);
    return copy>=0 && verify.generation==r.generation && verify.checksum==r.checksum;
}
int storage_available(void){return root!=NULL;}
int storage_init(MenuSettings *v){
#ifdef __NDS__
    if(!fatInit(1,false))return 0;
    root=isDSiMode()?"sd:/UnrealDS":"fat:/UnrealDS";
#else
    root=getenv("UDS_TEST_DIR");
    if(!root)return 0;
#endif
    struct stat st;
    if(mkdir(root,0777) && (stat(root,&st) || !S_ISDIR(st.st_mode))){root=NULL;return 0;}
    Record r;
    void *data;
    if(latest(SETTINGS,&r,&data)>=0){
        // R77 records end at crosshair. Keep the original file and save
        // the extended layout in the alternate generation on first change.
        MenuSettings decoded=MENU_DEFAULTS;
        memcpy(&decoded,data,r.bytes);
        MenuSettings *x=&decoded;
        if((unsigned)x->sensitivity<=8 && (unsigned)x->music<=8 && (unsigned)x->sound<=8 &&
           (unsigned)x->brightness<=8 && (unsigned)x->distance<RANGE_COUNT && (unsigned)x->skill<4 &&
           (unsigned)x->crosshair<5 && (unsigned)(x->inverted|x->bob|x->stats|x->fps_cap|x->reverb|x->flyby_stats|x->muted)<=1)
            *v=*x;
        free(data);
    }
    return 1;
}
int settings_write(const MenuSettings *v){
    return root && store(SETTINGS,v,sizeof(*v),(SlotInfo){0});
}
int save_info(unsigned slot,SlotInfo *info){
    if(slot>=3)return 0;
    if(root){
        Record r;
        if(latest(slot,&r,NULL)<0)return 0;
        *info=r.info;
    }else{
        if(!session[slot])return 0;
        *info=session[slot]->info;
    }
    return 1;
}
int save_game(unsigned slot,unsigned map,const Campaign *c,const Player *p,const Combat *b,const SceneCamera *cam){
    if(slot>=3 || map>1 || c->dead || p->health<=0 || *c->travel_url)return 0;
    size_t bytes=payload(c->map->actor_count,c->map->mover_count);
    if(bytes>MAX_BODY)return 0;
    Snapshot *s=calloc(1,bytes);
    if(!s)return 0;
    s->info=(SlotInfo){map,c->skill,c->ticks,p->health};
    s->actors=c->map->actor_count;s->movers=c->map->mover_count;
    s->camera=*cam;s->combat=*b;s->hop=p->hop_axis;
    memcpy(s->player,p,sizeof(s->player));
    memcpy(s->events,c->pending,sizeof(s->events));
    memcpy(s->effects,c->sounds,sizeof(s->effects));
    memcpy(s->inventory,&c->water_known,sizeof(s->inventory));
    s->flash=c->duct_flash;s->impact_cursor=c->impact_cursor;
    memcpy(s->impacts,c->impacts,sizeof(s->impacts));
    memcpy(s->states,c->states,s->actors*sizeof(ActorState));
    if(s->movers)memcpy(s->states+s->actors,c->movers.states,s->movers*sizeof(MoverState));
    unsigned char *tail=(unsigned char *)s+legacy_size(s->actors,s->movers);
    memcpy(tail,c->memory,MEMORY_BYTES);
    memcpy(tail+MEMORY_BYTES,&c->survival,sizeof(Survival));
    if(!root){free(session[slot]);session[slot]=s;return 1;}
    int ok=store(slot,s,bytes,s->info);
    free(s);return ok;
}
Snapshot *save_read(unsigned slot){
    if(slot>=3)return NULL;
    if(!root){
        Snapshot *s=session[slot];
        if(!s)return NULL;
        size_t bytes=payload(s->actors,s->movers);
        Snapshot *copy=malloc(bytes);
        if(copy)memcpy(copy,s,bytes);
        return copy;
    }
    Record r;
    void *data;
    if(latest(slot,&r,&data)<0)return NULL;
    Snapshot *s=data;
    if(s->actors<=2048 && s->movers<=2048 && r.bytes==legacy_size(s->actors,s->movers)){
        Snapshot *expanded=realloc(s,r.bytes+MEMORY_BYTES);
        if(!expanded){free(s);return NULL;}
        s=expanded;
        memset((unsigned char *)s+r.bytes,0,MEMORY_BYTES);
        r.bytes+=MEMORY_BYTES;
    }
    if(s->actors<=2048 && s->movers<=2048 && r.bytes==legacy_size(s->actors,s->movers)+MEMORY_BYTES){
        Snapshot *expanded=realloc(s,r.bytes+sizeof(Survival));
        if(!expanded){free(s);return NULL;}
        s=expanded;
        memset((unsigned char *)s+r.bytes,0,sizeof(Survival));
        r.bytes+=sizeof(Survival);
    }
    if(s->actors>2048 || s->movers>2048 || r.bytes!=payload(s->actors,s->movers) ||
       memcmp(&r.info,&s->info,sizeof(r.info)) || s->combat.weapon< -1 || s->combat.weapon>1){
        free(s);return NULL;
    }
    unsigned pending;
    memcpy(&pending,s->events+offsetof(Campaign,pending_count)-offsetof(Campaign,pending),sizeof(pending));
    if(pending>128 || (s->combat.owned&~3u) || s->hop<0 || s->hop>3 || !s->info.health){
        free(s);return NULL;
    }
    return s;
}
int save_matches(const Snapshot *s,unsigned actors,unsigned movers){
    return actors==s->actors && movers==s->movers;
}
unsigned save_map(const Snapshot *s){return s->info.map;}
int save_restore(const Snapshot *s,Campaign *c,Player *p,Combat *b,SceneCamera *cam){
    if(!save_matches(s,c->map->actor_count,c->map->mover_count))return 0;
    *cam=s->camera;cam->paused=0;*b=s->combat;b->sound_flags=0;
    memcpy(p,s->player,sizeof(s->player));p->hop_axis=s->hop;p->cache_count=p->cache_next=0;
    memcpy(c->pending,s->events,sizeof(s->events));
    memcpy(c->sounds,s->effects,sizeof(s->effects));
    memcpy(&c->water_known,s->inventory,sizeof(s->inventory));
    c->skill=s->info.skill;c->duct_flash=s->flash;c->impact_cursor=s->impact_cursor;
    memcpy(c->impacts,s->impacts,sizeof(s->impacts));
    c->cue_count=c->sound_count=0;c->pickup_sound=c->impact_sound=c->show_message=0;
    const unsigned char *tail=(const unsigned char *)s+legacy_size(s->actors,s->movers);
    memcpy(c->memory,tail,MEMORY_BYTES);
    memset(c->steering,0,sizeof(c->steering));
    c->path_tick=0;
    memcpy(&c->survival,tail+MEMORY_BYTES,sizeof(Survival));
    if(b->ammo[1]>AUTOMAG_MAX)b->ammo[1]=AUTOMAG_MAX;
    automag_ammo(b,b->legacy_shells);
    b->legacy_shells=0;
    if(!c->survival.vest && !c->survival.kevlar && p->armor>0){
        if(c->armor_absorption==80)c->survival.kevlar=p->armor;
        else if(c->armor_absorption==90)c->survival.vest=p->armor;
    }
    p->swimming=c->in_water?1+(int)c->survival.submerged:0;
    p->landing_speed=0;c->death_ticks=0;
    memcpy(c->states,s->states,s->actors*sizeof(ActorState));
    if(c->flock_count){
        memset(c->states+s->actors,0,c->flock_count*sizeof(ActorState));
        memset(c->flock,0,2*c->flock_count*sizeof(FlockRoute));
        /* Pre-R87 slots contain unused class records in place of scripts. */
        for(unsigned i=0;i<s->actors;i++){
            const ActorDef *a=c->map->actors+i;
            ActorState *state=c->states+i;
            /* Earlier rabbits stored a future movement deadline and vertical
             * velocity. Restart only those old movements from a safe pose. */
            if(a->type==ACTOR_RABBIT && (state->phase==NY_MOVE || state->phase==NY_FLEE) &&
               state->timer>c->ticks){
                state->phase=NY_IDLE;state->touched=0;state->timer=c->ticks;
            }
            if(a->type==ACTOR_BIRD && !state->health && state->phase!=NY_DEAD)state->health=17;
            if(a->type==ACTOR_BIRD && a->data[7] && !state->phase && !state->used)state->phase=NY_DORMANT;
            if(ny_pawn(a->type) && a->data[15]==NY_FACTORY && !state->phase && !state->health && !state->used){
                state->phase=NY_DORMANT;state->used=1;
            }
        }
    }
    if(s->movers)memcpy(c->movers.states,s->states+s->actors,s->movers*sizeof(MoverState));
    movers_rebuild(&c->movers);
    return 1;
}
