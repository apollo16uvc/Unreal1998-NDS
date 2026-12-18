#ifndef WORLD_STRIPS_H
#define WORLD_STRIPS_H
#include "scene.h"
#include <string.h>

/* A link names a later face (+1..255) and the two directed edges.
 * Reversed edge endpoints must carry identical corner tags, even when
 * the current brightness of two unrelated lights happens to match. */
static inline unsigned strip_tag(const Scene *s,const uint16_t *tags,unsigned i,unsigned k){
    unsigned c=s->colors[i];
    return c&32768 ? tags[(c&32767)+k] : c;
}
static inline int strip_equal(const Scene *s,const uint16_t *tags,unsigned i,unsigned a,
                              unsigned j,unsigned b,const short *q,const short *r){
    const short *p=a==3?q:s->triangles[i]+3*a,*v=b==3?r:s->triangles[j]+3*b;
    return !memcmp(p,v,6) && !memcmp(a==3?q+3:s->uv[i]+2*a,b==3?r+3:s->uv[j]+2*b,4)
        && strip_tag(s,tags,i,a)==strip_tag(s,tags,j,b);
}
static inline unsigned strip_link(const Scene *s,const uint16_t *tags,unsigned i,unsigned j){
    unsigned f=s->flags[i];
    if(j<=i || j-i>255 || (f&79) || ((f^s->flags[j])&~32u) || s->materials[i]!=s->materials[j])return 0;
    if(!tags && ((s->colors[i]|s->colors[j])&32768))return 0;
    short q[5],r[5];
    unsigned n=f&16?4:3;
    if(n==4){scene_fourth(s,i,q);scene_fourth(s,j,r);}
    for(unsigned a=0;a<n;a++)for(unsigned b=0;b<n;b++)
        if(strip_equal(s,tags,i,a,j,(b+1)%n,q,r) &&
           strip_equal(s,tags,i,(a+1)%n,j,b,q,r))
            return ((j-i)<<4)|(a<<2)|b;
    return 0;
}
/* DS triangle strips alternate winding. Quad strips consume vertex
 * pairs and form each polygon in order 0,1,3,2. */
static inline unsigned strip_sequence(unsigned edge,int quad,unsigned pass){
    /* Two bits per corner, least significant first, then a stop bit. */
    static const uint16_t order[2][2][4]={
        {{82,100,73,0},{6,4,5,0}},
        {{286,355,436,457},{27,28,17,22}}
    };
    return order[quad][pass][edge];
}

/* Direct byte for nearby matches. Codes 1..15 index sparse longer
 * displacements per 64 faces. A full block keeps its remaining faces
 * independent. This never changes the map or any render ordering. */
enum { STRIP_SPAN=255, STRIP_BLOCK=64 };
static inline unsigned strip_index(const Scene *s,const uint16_t *tags,unsigned panel,
                                   uint8_t *links,uint16_t *scratch){
    /* Scan backwards through only the matching material class. A rolling
     * list of the next 256 faces is sufficient for an 8-bit distance. */
    uint16_t *next=scratch+1024;
    memset(scratch,255,1024*sizeof(*scratch));
    unsigned count=0,slot=0;
    for(unsigned i=s->triangle_count;i--;){
        if(i==s->triangle_count-1 || (i+1)%STRIP_BLOCK==0)slot=0;
        unsigned f=s->flags[i];
        if((f&79) || i==panel)continue;
        unsigned key=s->materials[i]*4+((f>>6)&2)+((f>>4)&1);
        unsigned j=scratch[key];
        next[i&255]=j;scratch[key]=i;
        for(;j<s->triangle_count && j-i<=STRIP_SPAN;j=next[j&255]){
            unsigned link=strip_link(s,tags,i,j);
            if(!link)continue;
            if(j-i<=15)links[i]=link;
            else if(slot<15){links[i]=++slot;count++;}
            break;
        }
    }
    return count;
}
static inline void strip_extend(const Scene *s,const uint16_t *tags,unsigned panel,
                                const uint8_t *links,uint16_t *table){
    unsigned at=(s->triangle_count+STRIP_BLOCK-1)/STRIP_BLOCK;
    for(unsigned i=0;i<s->triangle_count;i++){
        if(!(i%STRIP_BLOCK))table[i/STRIP_BLOCK]=at;
        unsigned slot=links[i];
        if(!slot || slot>15)continue;
        for(unsigned j=i+16;j<s->triangle_count && j-i<=STRIP_SPAN;j++){
            if(j==panel)continue;
            unsigned link=strip_link(s,tags,i,j);
            if(link){table[table[i/STRIP_BLOCK]+slot-1]=link;break;}
        }
        at++;
    }
}
static inline unsigned strip_lookup(const uint8_t *links,const uint16_t *table,unsigned i){
    unsigned code=links[i];
    if(!code || code>=16)return code;
    return table?table[table[i/STRIP_BLOCK]+code-1]:0;
}
/* Resolve in either traversal direction. The sorted byte now records
 * only the two edges and a validity bit (edge zero is legal). */
static inline unsigned strip_sorted(unsigned i,unsigned j,unsigned forward,unsigned reverse){
    if(i<j && j-i==(forward>>4))return 16|(forward&15);
    if(j<i && i-j==(reverse>>4))return 16|((reverse&3)<<2)|((reverse>>2)&3);
    return 0;
}
/* Each appended quad exits opposite its entry. Triangle strips alternate
 * which of the other two edges remains at the end of the stream. */
static inline unsigned strip_exit(unsigned entry,int quad,unsigned faces){
    if(quad)return (entry+2)&3;
    unsigned edge=entry+2-(faces&1);
    return edge>=3?edge-3:edge;
}
#endif
