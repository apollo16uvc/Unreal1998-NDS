#ifndef CHARACTER_BACKFACE_H
#define CHARACTER_BACKFACE_H
#include <stdint.h>
#include <stdlib.h>

/* The pinned export uses small local coordinates. Cross products fit in
 * 32 bits. Use long products for the eye distance in map coordinates. */
static inline int strip_backface(const short (*p)[3],const unsigned short *v,
                                 const unsigned char *mask,unsigned start,unsigned j,
                                 const int eye[3],int margin){
    unsigned bit=start+j;
    if(!(mask[bit>>3]&(1u<<(bit&7))))return 0;
    v+=2*j;
    const short *a=p[v[0]],*b=p[v[2]],*c=p[v[4]];
    int u=b[0]-a[0],w=b[1]-a[1],t=b[2]-a[2];
    int x=c[0]-a[0],y=c[1]-a[1],z=c[2]-a[2];
    int nx=w*z-t*y,ny=t*x-u*z,nz=u*y-w*x;
    int64_t d=(int64_t)nx*(eye[0]-a[0])+(int64_t)ny*(eye[1]-a[1])+(int64_t)nz*(eye[2]-a[2]);
    if(j&1)d=-d;
    return d < -(int64_t)margin*(abs(nx)+abs(ny)+abs(nz));
}

typedef struct {
    unsigned short mesh,frame,faces,vertices;
    int eye[3];
    unsigned char trim[2*CHARACTER_MAX_RUNS];
} CharacterPlan;

/* One pair per command. Leave split candidates in place to avoid emitting
 * strip restarts. An even prefix keeps DS strip parity, including the UVs. */
static void plan_strips(CharacterPlan *plan,const CharacterStream *stream,
                        const unsigned char *mask,const short (*points)[3],int distance){
    const unsigned short *cmd=stream->data,*end=cmd+stream->words;
    unsigned face=0;
    unsigned char *out=plan->trim;
    plan->faces=plan->vertices=0;
    int margin=12+(distance>>4);
    while(cmd<end){
        int count=(int16_t)cmd[1];
        cmd+=2;
        unsigned head=0,tail=0;
        if(count>0){
            unsigned n=count-2;
            while(head<n && strip_backface(points,cmd,mask,face,head,plan->eye,margin))head++;
            if(head==n){
                plan->faces+=n;
                head=count;
            }else{
                while(tail+head+1<n && strip_backface(points,cmd,mask,face,n-1-tail,plan->eye,margin))tail++;
                head&=~1u;
                plan->faces+=head+tail;
            }
            plan->vertices+=head+tail;
            face+=n;
        }else face+=(-count)/3;
        *out++=head;
        *out++=tail;
        cmd+=2*abs(count);
    }
}
#endif
