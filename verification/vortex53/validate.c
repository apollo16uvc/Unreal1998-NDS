#include <assert.h>
#define sinLerp(x) 0
#include "vortex_lighting.h"
#include "world_strips.h"
typedef struct {short v[5];unsigned tag;} Corner;
static Corner get(const Scene *s,const uint16_t *tags,unsigned i,unsigned k){
    Corner c;
    if(k==3)scene_fourth(s,i,c.v);
    else {memcpy(c.v,s->triangles[i]+k*3,6);memcpy(c.v+3,s->uv[i]+k*2,4);}
    unsigned base=s->colors[i];
    c.tag=base&32768?tags[(base&32767)+k]:base;
    return c;
}
static void check(const Scene *s,const uint16_t *tags,unsigned i,unsigned j,unsigned link){
    unsigned quad=!!(s->flags[i]&16),n=3+quad;
    assert((i>j?i-j:j-i)==(link>>4) && s->materials[i]==s->materials[j]);
    assert(!(s->flags[i]&79) && !((s->flags[i]^s->flags[j])&~32u));
    Corner stream[6];
    unsigned at=0;
    for(unsigned pass=0;pass<2;pass++){
        unsigned edge=pass?link&3:(link>>2)&3;
        for(unsigned k=0;k<n-pass*2;k++){
            unsigned a=(strip_sequence(edge,quad,pass)>>(k*2))&3;
            assert(a<n && strip_sequence(edge,quad,pass)>>(2*(n-pass*2))==1);
            stream[at++]=get(s,tags,pass?j:i,a);
        }
    }
    const unsigned tri[2][4]={{0,1,2},{2,1,3}},quads[2][4]={{0,1,3,2},{2,3,5,4}};
    for(unsigned pass=0;pass<2;pass++){
        int ok=0;
        for(unsigned rot=0;rot<n;rot++){
            int same=1;
            for(unsigned k=0;k<n;k++){
                Corner a=stream[(quad?quads:tri)[pass][k]],b=get(s,tags,pass?j:i,(rot+k)%n);
                same&=a.tag==b.tag && !memcmp(a.v,b.v,sizeof a.v);
            }
            ok|=same;
        }
        assert(ok);
    }
}
/* Reconstruct DS primitives from the actual strip stream and check every
 * cyclic orientation against the source, without using strip_exit to decode. */
static void replay(Scene *s,const uint16_t *tags,const uint16_t *links){
    unsigned view,count;
    uint16_t ids[2048];
    Corner stream[6144];
    puts("view,pairs,long_tri_strips,long_quad_strips,longest,vertices_saved");
    while(scanf("%u%u",&view,&count)==2){
        assert(count<=2048);
        for(unsigned j=0;j<count;j++){
            assert(scanf("%hu",&ids[j])==1 && ids[j]<s->triangle_count);
        }
        unsigned pairs=0,longer[2]={0},saved=0,max=0;
        for(unsigned start=0;start+1<count;){
            unsigned i=ids[start],j=ids[start+1],quad=!!(s->flags[i]&16),n=3+quad;
            unsigned link=strip_sorted(i,j,links[i],links[j]);
            if(!link){start++;continue;}
            unsigned at=0,faces=0;
            for(;;){
                unsigned id=ids[start+faces],edge=faces?link&3:(link>>2)&3;
                unsigned seq=strip_sequence(edge,quad,faces!=0);
                while(seq!=1){
                    assert(seq && (seq&3)<n && at<6144);
                    stream[at++]=get(s,tags,id,seq&3);
                    seq>>=2;
                }
                unsigned pos[4]={at-n,at-n+1,at-1,at-2};
                if(!quad && (faces&1)){pos[0]++;pos[1]--;}
                int valid=0;
                for(unsigned r=0;r<n;r++){
                    int same=1;
                    for(unsigned k=0;k<n;k++){
                        Corner a=stream[pos[k]],b=get(s,tags,id,(r+k)%n);
                        same&=a.tag==b.tag && !memcmp(a.v,b.v,sizeof a.v);
                    }
                    valid|=same;
                }
                assert(valid);
                faces++;
                if(start+faces==count)break;
                if(faces==1)continue;
                j=ids[start+faces];
                link=strip_sorted(id,j,links[id],links[j]);
                if(!link || ((link>>2)&3)!=strip_exit(edge,quad,faces))break;
            }
            assert(at==n*faces-2*(faces-1));
            if(faces>max)max=faces;
            if(faces==2)pairs++;else longer[quad]++;
            saved+=2*(faces-1);
            start+=faces;
        }
        printf("%u,%u,%u,%u,%u,%u\n",view,pairs,longer[0],longer[1],max,saved);
    }
}
static void audit(const char *file,int lit){
    MapFile m;WorldLighting l={0};
    assert(map_file_load(&m,file));
    if(lit)assert(light_load(&l,&m,"build/nitrofs/maps/vortex.lit"));
    Scene *s=&m.scene;
    unsigned totals[2]={0},panel=l.count?l.panel:s->triangle_count;
    uint16_t scratch[1280];
    uint8_t *codes=calloc(s->triangle_count,1);
    uint16_t *links=calloc(s->triangle_count,sizeof(*links));
    assert(codes && links);
    unsigned count=strip_index(s,l.corners,panel,codes,scratch);
    unsigned slots=count+(s->triangle_count+63)/64;
    uint16_t *wide=calloc(slots,sizeof(*wide));assert(wide);
    strip_extend(s,l.corners,panel,codes,wide);
    unsigned extended=0;
    for(unsigned i=0;i<s->triangle_count;i++){
        unsigned link=links[i]=strip_lookup(codes,wide,i);
        assert(strip_lookup(codes,NULL,i)==(link>=256?0:link));
        if(link>=256)extended++;
        assert(i!=panel || !link);
        if(!link)continue;
        unsigned j=i+(link>>4);
        assert(i!=panel && j!=panel && j<s->triangle_count);
        check(s,l.corners,i,j,link);
        unsigned reverse=strip_sorted(j,i,0,link);
        assert(reverse && strip_sorted(i,j,link,0)==(16|(link&15)));
        check(s,l.corners,j,i,((j-i)<<4)|(reverse&15));
        totals[!!(s->flags[i]&16)]++;
    }
    fprintf(stderr,"%s: %u triangle and %u quad links checked both ways\n",file,totals[0],totals[1]);
    assert(count==extended);
    fprintf(stderr,"%u extended links, %u bytes added\n",count,slots*2);
    free(codes);free(wide);
    if(lit)replay(s,l.corners,links);
    free(links);
    light_close(&l);map_file_unload(&m);
}
int main(void){
    audit("build/nitrofs/maps/vortex.uds",1);
    audit("build/nitrofs/maps/nyleve.uds",0);
}
