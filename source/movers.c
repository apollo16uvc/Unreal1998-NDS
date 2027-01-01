#include "movers.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>

static int separated(const int64_t axis[3],int64_t v[3][3],const int32_t e[3]) {
    int64_t r=0,low=0,high=0;
    for (int j=0;j<3;j++) r+=llabs(axis[j])*e[j];
    if (!r) return 0;
    for (int k=0;k<3;k++) {
        int64_t d=0;for(int j=0;j<3;j++) d+=axis[j]*v[k][j];
        if (!k || d<low)low=d;
        if (!k || d>high)high=d;
    }
    return low>=r || high<=-r;
}
int mover_triangle_box(const int16_t t[9],const int32_t p[3],const int32_t e[3]) {
    /* The three box axes are interval comparisons. Test vertical first
     * so a standing player rejects most lift triangles before the 64-bit SAT. */
    for(int k=1;k<=3;k++){
        int j=k==3?0:k;
        if(e[j]<=0)continue;
        int64_t lo=(int64_t)p[j]-e[j],hi=(int64_t)p[j]+e[j];
        if((t[j]<=lo && t[j+3]<=lo && t[j+6]<=lo) ||
           (t[j]>=hi && t[j+3]>=hi && t[j+6]>=hi))return 0;
    }
    int64_t v[3][3],edges[3][3];
    for(int k=0;k<3;k++) for(int j=0;j<3;j++)v[k][j]=(int64_t)t[k*3+j]-p[j];
    for(int k=0;k<3;k++)for(int j=0;j<3;j++)edges[k][j]=v[(k+1)%3][j]-v[k][j];
    int64_t normal[3]={edges[0][1]*edges[1][2]-edges[0][2]*edges[1][1],edges[0][2]*edges[1][0]-edges[0][0]*edges[1][2],edges[0][0]*edges[1][1]-edges[0][1]*edges[1][0]};
    if(separated(normal,v,e))return 0;
    for(int k=0;k<3;k++)for(int j=0;j<3;j++) {
        int64_t axis[3]={0};axis[(j+1)%3]=edges[k][(j+2)%3];axis[(j+2)%3]=-edges[k][(j+1)%3];
        if(separated(axis,v,e))return 0;
    }
    return 1;
}
static int overlaps(const SceneBounds *b,const int32_t p[3],const int32_t e[3]) {
    for(int j=0;j<3;j++) if(p[j]+e[j]<=b->low[j] || p[j]-e[j]>=b->high[j])return 0;
    return 1;
}
static int collides(const Movers *m,unsigned index,const int32_t p[3],const int32_t e[3]) {
    const MoverDef *d=&m->map->movers[index];
    if(!overlaps(&m->states[index].bounds,p,e))return 0;
    for(unsigned k=d->first;k<(unsigned)d->first+d->count;k++) if(mover_triangle_box(m->triangles[k],p,e))return 1;
    return 0;
}
/* Most player queries are clustered at the same door or landing.
 * Cache only a conservative candidate set. Exact SAT and bump ordering
 * still run for every overlapping brush. */
static struct {
    const Movers *owner;
    int32_t low[3],high[3];
    unsigned count;
    uint8_t ids[128];
} nearby;
static unsigned geometry_revision;
unsigned movers_revision(void){return geometry_revision;}
static void changed(void){
    nearby.owner=NULL;
    geometry_revision++;
}
static int query_open(Movers *m,const int32_t p[3],const int32_t e[3],int bump) {
    int rebuild=nearby.owner!=m;
    for(int j=0;j<3;j++)
        if(p[j]-e[j]<nearby.low[j] || p[j]+e[j]>nearby.high[j])rebuild=1;
    unsigned total=m->map->mover_count;
    if(rebuild && total<=128){
        int32_t expanded[3];
        for(int j=0;j<3;j++){
            expanded[j]=e[j]+256;
            nearby.low[j]=p[j]-expanded[j];nearby.high[j]=p[j]+expanded[j];
        }
        nearby.count=0;nearby.owner=m;
        for(unsigned i=0;i<total;i++)
            if(overlaps(&m->states[i].bounds,p,expanded))nearby.ids[nearby.count++]=i;
    }
    for(unsigned n=0;n<(total<=128?nearby.count:total);n++){
        unsigned i=total<=128?nearby.ids[n]:n;
        if(collides(m,i,p,e)){if(bump)m->states[i].bumped=1;return 0;}
    }
    return 1;
}
static int trace_filtered(const Movers *m,const int32_t start[3],const int32_t end[3],SceneHit *hit,unsigned *actor,int optical) {
    unsigned best=65537;int found=0;
    for(unsigned i=0;i<m->map->mover_count;i++) {
        const MoverDef *d=&m->map->movers[i];
        const SceneBounds *box=&m->states[i].bounds;
        int outside=0;
        for(int j=0;j<3;j++) if((start[j]<box->low[j] && end[j]<box->low[j]) || (start[j]>box->high[j] && end[j]>box->high[j])){outside=1;break;}
        if(outside)continue;
        /* Ignore invisible collision caps and translucent faces only for
         * lens visibility. Still test solid frames and movers beyond. */
        for(unsigned k=d->first;k<(unsigned)d->first+d->count;k++) {
            if(optical && (m->map->mover_triangles[k].flags&(2|8)))continue;
            const int16_t *v=m->triangles[k];int64_t a[3],b[3],n[3],d0=0,d1=0;
            for(int j=0;j<3;j++){a[j]=v[3+j]-v[j];b[j]=v[6+j]-v[j];}
            for(int j=0;j<3;j++){int x=(j+1)%3,y=(j+2)%3;n[j]=a[x]*b[y]-a[y]*b[x];d0+=n[j]*(start[j]-v[j]);d1+=n[j]*(end[j]-v[j]);}
            if(d0==d1 || (d0>0 && d1>0) || (d0<0 && d1<0))continue;
            int64_t fraction=d0*65536/(d0-d1);
            if(fraction<0 || fraction>65536 || fraction>=best)continue;
            int32_t point[3];
            for(int j=0;j<3;j++)point[j]=start[j]+(int32_t)((int64_t)(end[j]-start[j])*fraction/65536);
            int positive=0,negative=0;
            for(int edge=0;edge<3;edge++) {
                int64_t e[3],p[3],side=0;
                for(int j=0;j<3;j++){e[j]=v[((edge+1)%3)*3+j]-v[edge*3+j];p[j]=point[j]-v[edge*3+j];}
                for(int j=0;j<3;j++){int x=(j+1)%3,y=(j+2)%3;side+=(e[x]*p[y]-e[y]*p[x])*n[j];}
                positive|=side>0;negative|=side<0;
            }
            if(positive && negative)continue;
            if(!hit){if(n[0] || n[1] || n[2])return 1;continue;} /* visibility needs any blocker, not the closest normal */
            float length=sqrtf((float)n[0]*n[0]+(float)n[1]*n[1]+(float)n[2]*n[2]);
            if(length<1)continue;
            best=(unsigned)fraction;found=1;*actor=d->actor;hit->fraction=best;
            for(int j=0;j<3;j++){hit->position[j]=point[j];hit->normal[j]=(int32_t)(n[j]*(d0<0 ? -16384.0f : 16384.0f)/length);}
        }
    }
    return found;
}
int movers_block_sight(const Movers *m,const int32_t start[3],const int32_t end[3]){
    return trace_filtered(m,start,end,NULL,NULL,1);
}
int movers_trace_opaque(const Movers *m,const int32_t start[3],const int32_t end[3],SceneHit *hit,unsigned *actor) {
    return trace_filtered(m,start,end,hit,actor,1);
}
int movers_trace(const Movers *m,const int32_t start[3],const int32_t end[3],SceneHit *hit,unsigned *actor) {
    return trace_filtered(m,start,end,hit,actor,0);
}
static void transform(Movers *m,unsigned index) {
    changed();
    const MoverDef *d=&m->map->movers[index];MoverState *s=&m->states[index];
    /* ABrush::BuildCoords: multiply coordinate axes by yaw, pitch, roll.
     * This is the engine's brush transform, including its sign convention. */
    int trig[3][2],matrix[3][3];
    for(int angle=0;angle<3;angle++) {
        int32_t f[3],r[3],u[3];SceneCamera c={.yaw=s->rotation[angle]};
        /* At zero pitch forward is (sin,0,-cos). Screen-right depends
         * on camera handedness and must never drive brush rotation. */
        scene_axes(&c,f,r,u);trig[angle][0]=f[0];trig[angle][1]=-f[2];
    }
    int sp=trig[0][0],cp=trig[0][1],sy=trig[1][0],cy=trig[1][1],sr=trig[2][0],cr=trig[2][1];
    for(int row=0;row<3;row++) {
        int x=row==0 ? 4096 : 0,y=row==1 ? 4096 : 0,z=row==2 ? 4096 : 0;
        int a=(x*cy+y*sy)/4096,b=(-x*sy+y*cy)/4096;
        x=(a*cp+z*sp)/4096;y=b;z=(-a*sp+z*cp)/4096;
        matrix[row][0]=x;matrix[row][1]=(y*cr-z*sr)/4096;matrix[row][2]=(y*sr+z*cr)/4096;
    }
    for(int j=0;j<3;j++){s->bounds.low[j]=INT16_MAX;s->bounds.high[j]=INT16_MIN;}
    for(unsigned k=d->first;k<(unsigned)d->first+d->count;k++) {
        const int16_t *local=m->map->mover_triangles[k].points;
        for(int a=0;a<9;a+=3)for(int j=0;j<3;j++) {
            int row=j==1 ? 2 : j==2 ? 1 : 0;
            int sign=j==2 ? -1 : 1;
            int p=s->position[j]+sign*(int)(((int64_t)matrix[row][0]*local[a]+(int64_t)matrix[row][1]*local[a+1]+(int64_t)matrix[row][2]*local[a+2])/4096);
            if(p<INT16_MIN)p=INT16_MIN;
            if(p>INT16_MAX)p=INT16_MAX;
            m->triangles[k][a+j]=(int16_t)p;
            if(p<s->bounds.low[j])s->bounds.low[j]=(int16_t)p;
            if(p>s->bounds.high[j])s->bounds.high[j]=(int16_t)p;
        }
    }
}
void movers_rebuild(Movers *m){for(unsigned i=0;i<m->map->mover_count;i++)transform(m,i);}
int movers_init(Movers *m,const MapFile *map) {
    changed();
    *m=(Movers){.map=map};
    if(!map->mover_count)return 1;
    m->states=calloc(map->mover_count,sizeof(*m->states));m->triangles=calloc(map->mover_triangle_count,sizeof(*m->triangles));
    if(!m->states || !m->triangles){movers_release(m);return 0;}
    for(unsigned i=0;i<map->mover_count;i++) {
        const MoverDef *d=&map->movers[i];MoverState *s=&m->states[i];s->key=(d->flags>>8)&7;
        for(int j=0;j<3;j++){s->position[j]=d->keys[s->key].position[j];s->rotation[j]=d->keys[s->key].rotation[j];}
        transform(m,i);
    }
    return 1;
}
void movers_release(Movers *m){changed();free(m->states);free(m->triangles);memset(m,0,sizeof(*m));}
int movers_clear(Movers *m,const int32_t p[3],const int32_t e[3]) {
    return query_open(m,p,e,0);
}
int movers_open(void *context,const int32_t p[3],const int32_t e[3]) {
    return query_open(context,p,e,1);
}
static void start(MoverState *s,unsigned target,int opening) {
    for(int j=0;j<3;j++){s->start_position[j]=s->position[j];s->start_rotation[j]=s->rotation[j];}
    if(opening && (!s->direction || (!s->active && !s->key)))s->events|=4;
    if(!opening && s->direction)s->events|=2;
    s->target=target;s->direction=(unsigned)opening;s->active=1;s->elapsed=0;s->wait=0;
}
static void trigger_move(MoverState *s,const MoverDef *d,unsigned target,int opening) {
    if(s->active && target==s->key && d->move_ticks) {
        /* Mover.InterpolateTo reverses PhysAlpha and anchors OldPos/OldRot
         * at the previous destination, preserving movement speed. */
        unsigned previous_target=s->target,previous_elapsed=s->elapsed;
        start(s,target,opening);s->key=previous_target;
        s->elapsed=previous_elapsed<d->move_ticks ? d->move_ticks-previous_elapsed : 0;
        for(int j=0;j<3;j++){s->start_position[j]=d->keys[previous_target].position[j];s->start_rotation[j]=d->keys[previous_target].rotation[j];}
    } else start(s,target,opening);
}
void movers_trigger(Movers *m,unsigned actor,int untrigger) {
    for(unsigned i=0;i<m->map->mover_count;i++) {
        const MoverDef *d=&m->map->movers[i];MoverState *s=&m->states[i];
        if(d->actor!=actor || s->locked)continue;
        if(d->mode==MOVER_CONTROL || (d->mode==MOVER_TOGGLE && !untrigger)) {
            int opening=s->active ? !s->direction : !s->key;
            if(d->mode==MOVER_CONTROL){
                if(untrigger){if(!s->contacts || --s->contacts)continue;}
                else if(s->contacts++)continue;
                opening=!untrigger;
                if(s->active && s->direction==(unsigned)opening)continue;
            }
            /* Reverse the current segment, including the middle keys of a lift. */
            if(s->active)trigger_move(s,d,s->key,opening);
            else if(opening && s->key+1<d->key_count)start(s,s->key+1,1);
            else if(!opening && s->key)start(s,s->key-1,0);
        } else if(d->mode==MOVER_TIMED && !untrigger && !s->active && !s->key && !s->wait)start(s,1,1);
    }
}
static int rounded(int32_t v){return (v+(v<0 ? -32768 : 32768))/65536;}
void movers_tick(Movers *m,Player *p) {
    int32_t point[3],extent[3];
    for(int j=0;j<3;j++){point[j]=rounded(p->position[j]);extent[j]=rounded((int32_t)((int64_t)p->scale*(j==1 ? 39 : 17)));if(extent[j]<1)extent[j]=1;}
    for(unsigned i=0;i<m->map->mover_count;i++) {
        const MoverDef *d=&m->map->movers[i];MoverState *s=&m->states[i];
        int32_t probe[3]={point[0],point[1]-2,point[2]};
        /* Only a stand trigger or a moving platform needs a contact test. */
        int check=s->active || s->wait==1 || (!s->locked && !s->key &&
            (d->mode==MOVER_STAND || (d->mode==MOVER_BUMP && s->bumped)));
        int standing=check && p->grounded && overlaps(&s->bounds,probe,extent) &&
            !collides(m,i,point,extent) && collides(m,i,probe,extent);
        if(s->bumped && !s->locked && (d->mode!=MOVER_BUMP || (!s->active && !s->key)))s->events|=16;
        if(!s->locked && !s->active && !s->key && ((d->mode==MOVER_BUMP && s->bumped) || (d->mode==MOVER_STAND && standing)))start(s,1,1);
        s->bumped=0;
        if(s->wait && --s->wait==0)start(s,s->key ? s->key-1 : 0,0);
        if(!s->active)continue;
        MoverState old=*s;
        unsigned duration=d->move_ticks;
        unsigned t=!duration || ++s->elapsed>=duration ? 65536 : s->elapsed*65536/duration;
        unsigned alpha=t;
        if(d->flags&1)alpha=(unsigned)((int64_t)t*t/65536*(196608-2*t)/65536);
        for(int j=0;j<3;j++) {
            s->position[j]=s->start_position[j]+(int)((int64_t)(d->keys[s->target].position[j]-s->start_position[j])*alpha/65536);
            int delta=d->keys[s->target].rotation[j]-s->start_rotation[j];
            s->rotation[j]=s->start_rotation[j]+(int)((int64_t)delta*alpha/65536);
        }
        /* Translating an already rotated brush is exact until saturation.
         * Recompute from the source mesh for rotations or clamped bounds. */
        int shift[3],translate=1;
        for(int j=0;j<3;j++){
            shift[j]=s->position[j]-old.position[j];
            if(s->rotation[j]!=old.rotation[j] || s->bounds.low[j]==INT16_MIN ||
               s->bounds.high[j]==INT16_MAX || s->bounds.low[j]+shift[j]<INT16_MIN ||
               s->bounds.high[j]+shift[j]>INT16_MAX)translate=0;
        }
        if(translate){
            if(shift[0] || shift[1] || shift[2])changed();
            for(int j=0;j<3;j++){s->bounds.low[j]+=shift[j];s->bounds.high[j]+=shift[j];}
            for(unsigned k=d->first;k<d->first+d->count;k++){
                int16_t *v=m->triangles[k];
                for(int j=0;j<9;j+=3){v[j]+=shift[0];v[j+1]+=shift[1];v[j+2]+=shift[2];}
            }
        }else transform(m,i);
        int carried=0;
        if(standing) {
            int32_t moved[3];for(int j=0;j<3;j++)moved[j]=point[j]+s->position[j]-old.position[j];
            carried=scene_box_open(&m->map->scene,moved,extent);
            if(carried)for(int j=0;j<3;j++){p->position[j]+=(s->position[j]-old.position[j])*65536;point[j]=moved[j];}
        }
        unsigned encroach=(d->flags>>1)&3;
        if(collides(m,i,point,extent) && encroach!=3) {
            if(encroach==2)p->health=0;
            else {
                if(carried)for(int j=0;j<3;j++){
                    p->position[j]-=(s->position[j]-old.position[j])*65536;
                    point[j]=rounded(p->position[j]);
                }
                *s=old;transform(m,i);
                if(encroach==1)trigger_move(s,d,old.key,!old.direction);
                continue;
            }
        }
        if(t==65536) {
            s->key=s->target;s->active=0;
            if(s->direction && s->key+1<d->key_count)start(s,s->key+1,1);
            else if(!s->direction && s->key)start(s,s->key-1,0);
            else if(!s->direction)s->events|=8;
            else if(s->direction) {
                s->events|=1;
                if((d->flags&8) && d->mode!=MOVER_TOGGLE)s->locked=1;
                else if(d->mode==MOVER_TIMED || d->mode==MOVER_BUMP || d->mode==MOVER_STAND)s->wait=d->stay_ticks ? d->stay_ticks : 1;
            }
        }
    }
}
