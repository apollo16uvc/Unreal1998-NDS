#include "mirror.h"
#include <stdlib.h>
#include <string.h>
#ifdef __NDS__
#include <nds.h>
#endif
/* Q4 camera-space positions/UVs. The reflected basis reverses handedness,
 * matching FCoords::MirrorByPlane, rather than flipping a screen capture. */
typedef struct {int32_t x,y,z,u,v,h;} V;
typedef struct {int32_t x,y,iz,uz,vz;} P;
/* Interleave depth/color/base in 8x8 tiles. The ARM9 has only 4 KiB of data
 * cache; independent full-image planes thrash it during triangle traversal. */
static unsigned tile_index(unsigned x,unsigned y){return ((y/8)*(MIRROR_WIDTH/8)+x/8)*64+(y&7)*8+(x&7);}
#define COVERED UINT32_C(0x80000000)
static int32_t divide(int64_t a,int32_t b) {
#ifdef __NDS__
    return (int32_t)div64(a,b);
#else
    return (int32_t)(a/b);
#endif
}
static int32_t dot(const int32_t a[3],const int32_t b[3]) {
    return (a[0]*b[0]+a[1]*b[1]+a[2]*b[2])/256;
}
static V transform(const Mirror *m,const MirrorVertex *v,int reflected) {
    int32_t d[3];const SceneCamera *c=reflected ? &m->reflected : &m->camera;
    for(int j=0;j<3;j++)d[j]=v->p[j]-c->position[j];
    int32_t f[3],r[3],u[3];
    memcpy(f,m->f,sizeof(f));memcpy(r,m->r,sizeof(r));memcpy(u,m->u,sizeof(u));
    if(reflected){f[1]=-f[1];r[1]=-r[1];u[1]=-u[1];}
    return (V){dot(r,d),dot(u,d),dot(f,d),v->uv[0],v->uv[1],(v->p[1]-m->height)*16};
}
static int32_t distance(V v,int plane,const Mirror *m,int reflected) {
    switch(plane){
    case 0:return v.z-m->near_clip*16;
    case 1:return m->far_clip*16-v.z;
    case 2:return v.x-(int)((int64_t)v.z*(reflected?m->left:-3824)/4096);
    case 3:return (int)((int64_t)v.z*(reflected?m->right:3824)/4096)-v.x;
    case 4:return v.y-(int)((int64_t)v.z*(reflected?m->bottom:-2868)/4096);
    case 5:return (int)((int64_t)v.z*(reflected?m->top:2868)/4096)-v.y;
    default:return v.h;
    }
}
static unsigned clip(V vertices[MIRROR_CLIP_VERTICES],unsigned n,const Mirror *m,int reflected) {
    for(int plane=0;plane<(reflected?7:6) && n;plane++) {
        V next[MIRROR_CLIP_VERTICES];unsigned count=0;
        V a=vertices[n-1];int da=distance(a,plane,m,reflected);
        for(unsigned i=0;i<n;i++) {
            V b=vertices[i];int db=distance(b,plane,m,reflected);
            if((da<0)!=(db<0)) {
                if(count==MIRROR_CLIP_VERTICES)return 0;
                int t=divide((int64_t)da*65536,da-db);V v;
#define INTERPOLATE(k) v.k=a.k+(int32_t)(((int64_t)(b.k-a.k)*t)>>16)
                INTERPOLATE(x);INTERPOLATE(y);INTERPOLATE(z);INTERPOLATE(u);INTERPOLATE(v);INTERPOLATE(h);
#undef INTERPOLATE
                next[count++]=v;
            }
            if(db>=0){if(count==MIRROR_CLIP_VERTICES)return 0;next[count++]=b;}
            a=b;da=db;
        }
        n=count;memcpy(vertices,next,n*sizeof(V));
    }
    return n;
}
static P project(V v) {
    int iz=divide(INT64_C(1)<<30,v.z);
    return (P){MIRROR_WIDTH*8+(int32_t)(((int64_t)v.x*iz*(MIRROR_WIDTH*8*4096*256/3824))>>38),
        MIRROR_HEIGHT*8-(int32_t)(((int64_t)v.y*iz*(MIRROR_HEIGHT*8*4096*256/2868))>>38),
        iz,(int32_t)(((int64_t)v.u*iz)>>8),(int32_t)(((int64_t)v.v*iz)>>8)};
}
static int edge(P a,P b,int x,int y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
static uint16_t shade(uint16_t color,uint16_t tint) {
    if(tint==32767)return color;
    unsigned out=0;for(int j=0;j<15;j+=5){unsigned v=((color>>j)&31)*((tint>>j)&31);out|=((v+1+(v>>5))>>5)<<j;}
    return (uint16_t)out;
}
static uint16_t blend(uint16_t a,uint16_t b,unsigned alpha) {
    if(alpha==31)return a;
    unsigned out=0;for(int j=0;j<15;j+=5){unsigned v=((a>>j)&31)*alpha+((b>>j)&31)*(31-alpha);out|=((v+1+(v>>5))>>5)<<j;}
    return (uint16_t)out;
}
static void raster(Mirror *m,P a,P b,P c,const MirrorMaterial *t,uint16_t tint,int mask) {
    int area=edge(a,b,c.x,c.y);if(!area)return;
    if(area<0){P temp=b;b=c;c=temp;area=-area;}
    int lo_x=a.x,hi_x=a.x,lo_y=a.y,hi_y=a.y;
    P points[2]={b,c};for(int i=0;i<2;i++){if(points[i].x<lo_x)lo_x=points[i].x;if(points[i].x>hi_x)hi_x=points[i].x;if(points[i].y<lo_y)lo_y=points[i].y;if(points[i].y>hi_y)hi_y=points[i].y;}
    lo_x=(lo_x+7)/16;hi_x=(hi_x+7)/16;lo_y=(lo_y+7)/16;hi_y=(hi_y+7)/16;
    if(lo_x<0)lo_x=0;
    if(lo_y<0)lo_y=0;
    if(hi_x>MIRROR_WIDTH)hi_x=MIRROR_WIDTH;
    if(hi_y>MIRROR_HEIGHT)hi_y=MIRROR_HEIGHT;
    if(lo_x>=hi_x || lo_y>=hi_y)return;
    int w0=edge(b,c,lo_x*16+8,lo_y*16+8),w1=edge(c,a,lo_x*16+8,lo_y*16+8),w2=edge(a,b,lo_x*16+8,lo_y*16+8);
    int dx[3]={(b.y-c.y)*16,(c.y-a.y)*16,(a.y-b.y)*16},dy[3]={(c.x-b.x)*16,(a.x-c.x)*16,(b.x-a.x)*16};
#define ATTR(k,w0,w1,w2) divide((int64_t)a.k*(w0)+(int64_t)b.k*(w1)+(int64_t)c.k*(w2),area)
    int iz=ATTR(iz,w0,w1,w2),uz=ATTR(uz,w0,w1,w2),vz=ATTR(vz,w0,w1,w2);
    int izx=ATTR(iz,dx[0],dx[1],dx[2]),uzx=ATTR(uz,dx[0],dx[1],dx[2]),vzx=ATTR(vz,dx[0],dx[1],dx[2]);
    int izy=ATTR(iz,dy[0],dy[1],dy[2]),uzy=ATTR(uz,dy[0],dy[1],dy[2]),vzy=ATTR(vz,dy[0],dy[1],dy[2]);
#undef ATTR
    m->raster_triangles++;
    for(int y=lo_y;y<hi_y;y++,w0+=dy[0],w1+=dy[1],w2+=dy[2],iz+=izy,uz+=uzy,vz+=vzy) {
        int first=lo_x,last=hi_x;
        if(!mask){if(first<m->row_min[y])first=m->row_min[y];if(last>m->row_max[y])last=m->row_max[y];}
        if(first>=last)continue;
        int skip=first-lo_x,q0=w0+skip*dx[0],q1=w1+skip*dx[1],q2=w2+skip*dx[2],z=iz+skip*izx,u=uz+skip*uzx,v=vz+skip*vzx;
        m->tested_pixels+=(unsigned)(last-first);
        for(int x=first;x<last;x++,q0+=dx[0],q1+=dx[1],q2+=dx[2],z+=izx,u+=uzx,v+=vzx) {
            unsigned at=(unsigned)(y*MIRROR_WIDTH+x);
            if(q0<0 || q1<0 || q2<0 || z<=0)continue;
            MirrorPixel *pixel=&m->tiles[tile_index((unsigned)x,(unsigned)y)];
            if(!mask && (!pixel->depth || COVERED+(unsigned)z<pixel->depth))continue;
            int reciprocal=divide(INT64_C(1)<<38,z);
            int tx=(int32_t)(((int64_t)u*reciprocal)>>34),ty=(int32_t)(((int64_t)v*reciprocal)>>34);
            unsigned index=t->pixels[((unsigned)ty&(t->size-1))*t->size+((unsigned)tx&(t->size-1))];
            unsigned alpha=t->alpha;
            if(t->flags&8){alpha=alpha*(index>>3)/31;index&=7;}
            else if((t->flags&4) && !index)continue;
            uint16_t color=shade(t->palette[index],tint);
            if(mask){m->mask[at]=1;pixel->base=color;pixel->depth=COVERED;continue;}
            if(!alpha)continue;
            pixel->color=blend(color,pixel->color,alpha);
            if(alpha==31){pixel->depth=COVERED+(unsigned)z;m->tile_dirty[(y/8)*(MIRROR_WIDTH/8)+x/8]=1;}
            m->shaded_pixels++;
        }
    }
}
static unsigned polygon(Mirror *m,const MirrorVertex *p,unsigned n,const MirrorMaterial *t,uint16_t tint,int mask) {
    if(n<3 || n>4)return 0;
    V v[MIRROR_CLIP_VERTICES];for(unsigned i=0;i<n;i++)v[i]=transform(m,&p[i],!mask);
    n=clip(v,n,m,!mask);if(n<3)return 0;
    P a=project(v[0]);for(unsigned i=1;i+1<n;i++)raster(m,a,project(v[i]),project(v[i+1]),t,tint,mask);
    return n;
}
static unsigned surface_vertices(const Scene *s,unsigned i,MirrorVertex out[4]) {
    for(int k=0;k<3;k++){for(int j=0;j<3;j++)out[k].p[j]=s->triangles[i][k*3+j];for(int j=0;j<2;j++)out[k].uv[j]=s->uv ? s->uv[i][k*2+j] : 0;}
    if(!(s->flags[i]&16))return 3;
    int16_t fourth[5];scene_fourth(s,i,fourth);for(int j=0;j<3;j++)out[3].p[j]=fourth[j];for(int j=0;j<2;j++)out[3].uv[j]=fourth[j+3];return 4;
}
static int horizontal(const Scene *s,unsigned i) {
    const short *p=s->triangles[i];return (s->flags[i]&SCENE_MIRROR) && p[1]==p[4] && p[1]==p[7] && (!s->faces || scene_face(s,i)->normal[1]>16000);
}
static int allowed(const Mirror *m,const Scene *s,unsigned i) {
    for(unsigned p=0;p<m->plane_count;p++)if(m->plane_height[p]==s->triangles[i][1])return !m->plane_zones[p] || (m->plane_zones[p]&m->visible_zones)!=0;
    return 1;
}
int mirror_surface(const Mirror *m,const Scene *s,unsigned i) {return m && m->active && horizontal(s,i) && s->triangles[i][1]==m->height && allowed(m,s,i);}
int mirror_begin(Mirror *m,const Scene *s,const SceneCamera *c,const uint16_t *visible,unsigned count,const uint8_t *texels,const uint16_t *palettes,unsigned size) {
    m->active=0;m->source_polygons=m->raster_triangles=m->shaded_pixels=m->surfaces=m->tested_pixels=0;
    if(!m->plane_count)for(unsigned i=0;i<s->triangle_count;i++)if(horizontal(s,i)) {
        unsigned p=0;while(p<m->plane_count && m->plane_height[p]!=s->triangles[i][1])p++;
        if(p==8)continue;
        if(p==m->plane_count){m->plane_height[p]=s->triangles[i][1];m->plane_count++;}
        if(s->triangle_zones)for(int z=0;z<2;z++)if(s->triangle_zones[i][z])m->plane_zones[p]|=UINT64_C(1)<<s->triangle_zones[i][z];
    }
    m->visible_zones=scene_visible_zones(s,c);
    int found=0,best=INT32_MAX;
    for(unsigned j=0;j<count;j++){unsigned i=visible[j];int h=s->triangles[i][1],d=c->position[1]-h;if(horizontal(s,i) && allowed(m,s,i) && d>0 && d<best){best=d;m->height=h;found=1;}}
    if(!found)return 0;
    m->camera=*c;m->reflected=*c;m->reflected.position[1]=2*m->height-c->position[1];m->reflected.pitch=-c->pitch;
    m->near_clip=s->near_clip;m->far_clip=s->far_clip;scene_axes(c,m->f,m->r,m->u);
    m->left=-3824;m->right=3824;m->bottom=-2868;m->top=2868;m->zones=0;m->occlusion_enabled=1;
    memset(m->mask,0,sizeof(m->mask));memset(m->tiles,0,sizeof(m->tiles));
    memset(m->tile_dirty,1,sizeof(m->tile_dirty));
    for(unsigned i=0;i<MIRROR_PIXELS;i++){m->pixels[i]=0x8000|2|(3<<5)|(6<<10);m->tiles[i].color=2|(3<<5)|(6<<10);}
    m->active=1;
    for(unsigned j=0;j<count;j++) {
        unsigned i=visible[j];if(!mirror_surface(m,s,i))continue;
        if(s->triangle_zones)for(int z=0;z<2;z++)if(s->triangle_zones[i][z])m->zones|=UINT64_C(1)<<s->triangle_zones[i][z];
        MirrorVertex v[4];unsigned n=surface_vertices(s,i,v),material=s->materials[i];
        MirrorMaterial t={texels+material*size*size,palettes+material*256,size,0,31};
        polygon(m,v,n,&t,s->colors[i],1);m->surfaces++;
    }
    unsigned pixels=0;int x0=MIRROR_WIDTH,x1=0,y0=MIRROR_HEIGHT,y1=0;
    for(int y=0;y<MIRROR_HEIGHT;y++) {
        m->row_min[y]=MIRROR_WIDTH;m->row_max[y]=0;
        for(int x=0;x<MIRROR_WIDTH;x++)if(m->mask[y*MIRROR_WIDTH+x]){pixels++;if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y;if(x<m->row_min[y])m->row_min[y]=(int16_t)x;m->row_max[y]=(int16_t)(x+1);}
    }
    x0=x0>2?x0-2:0;y0=y0>2?y0-2:0;x1=x1+3<MIRROR_WIDTH?x1+3:MIRROR_WIDTH;y1=y1+3<MIRROR_HEIGHT?y1+3:MIRROR_HEIGHT;
    m->left=(x0*2-MIRROR_WIDTH)*3824/MIRROR_WIDTH;m->right=(x1*2-MIRROR_WIDTH)*3824/MIRROR_WIDTH;
    m->bottom=(MIRROR_HEIGHT-y1*2)*2868/MIRROR_HEIGHT;m->top=(MIRROR_HEIGHT-y0*2)*2868/MIRROR_HEIGHT;
    m->zones=scene_reflection_zones(s,&m->reflected,m->zones);
    if(!pixels)m->active=0;
    return m->active;
}
int mirror_project(const Mirror *m,const Scene *s,unsigned i,MirrorScreenVertex out[MIRROR_CLIP_VERTICES]) {
    MirrorVertex points[4];V v[MIRROR_CLIP_VERTICES];unsigned n=surface_vertices(s,i,points);
    for(unsigned k=0;k<n;k++)v[k]=transform(m,&points[k],0);
    n=clip(v,n,m,0);
    for(unsigned k=0;k<n;k++) {
        int x=divide((int64_t)v[k].x*4096*4096,v[k].z*3824),y=divide((int64_t)v[k].y*4096*4096,v[k].z*2868);
        int z=divide((int64_t)(m->far_clip+m->near_clip)*4096,m->far_clip-m->near_clip)-divide((int64_t)2*m->far_clip*m->near_clip*4096*16,(m->far_clip-m->near_clip)*v[k].z);
        if(z>4095)z=4095;
        if(z< -4096)z=-4096;
        out[k]=(MirrorScreenVertex){(int16_t)x,(int16_t)y,(int16_t)z,(int16_t)((x+4096)*MIRROR_WIDTH/512),(int16_t)((4096-y)*MIRROR_HEIGHT/512)};
    }
    return (int)n;
}
int mirror_bounds(const Mirror *m,const SceneBounds *b) {
    if(b->high[1]<m->height)return 0;
    int32_t d[3],e[3],f[3],r[3],u[3];
    for(int j=0;j<3;j++){d[j]=(b->low[j]+b->high[j])/2-m->reflected.position[j];e[j]=(b->high[j]-b->low[j]+1)/2;f[j]=m->f[j];r[j]=m->r[j];u[j]=m->u[j];}
    f[1]=-f[1];r[1]=-r[1];u[1]=-u[1];
    int z=dot(f,d),x=dot(r,d),y=dot(u,d),ez=0,ex=0,ey=0;
    for(int j=0;j<3;j++){ez+=abs(f[j])*e[j]/256;ex+=abs(r[j])*e[j]/256;ey+=abs(u[j])*e[j]/256;}
    return z+ez>=m->near_clip*16 && z-ez<=m->far_clip*16 &&
        (int64_t)(x+ex)*4096>=(int64_t)z*m->left-(int64_t)ez*abs(m->left) &&
        (int64_t)(x-ex)*4096<=(int64_t)z*m->right+(int64_t)ez*abs(m->right) &&
        (int64_t)(y+ey)*4096>=(int64_t)z*m->bottom-(int64_t)ez*abs(m->bottom) &&
        (int64_t)(y-ey)*4096<=(int64_t)z*m->top+(int64_t)ez*abs(m->top);
}
void mirror_polygon(Mirror *m,const MirrorVertex *v,unsigned n,const MirrorMaterial *t,uint16_t tint) {m->source_polygons++;polygon(m,v,n,t,tint,0);}
int mirror_occluded(Mirror *m,const SceneBounds *b) {
    if(!m->occlusion_enabled)return 0;
    int32_t d[3],e[3],f[3],r[3],u[3];
    for(int j=0;j<3;j++){d[j]=(b->low[j]+b->high[j])/2-m->reflected.position[j];e[j]=(b->high[j]-b->low[j]+1)/2;f[j]=m->f[j];r[j]=m->r[j];u[j]=m->u[j];}
    f[1]=-f[1];r[1]=-r[1];u[1]=-u[1];
    int z=dot(f,d),x=dot(r,d),y=dot(u,d),ez=0,ex=0,ey=0;
    for(int j=0;j<3;j++){ez+=abs(f[j])*e[j]/256;ex+=abs(r[j])*e[j]/256;ey+=abs(u[j])*e[j]/256;}
    int near=z-ez-32,far=z+ez+32;if(near<=m->near_clip*16)return 0;
    int x0=MIRROR_WIDTH/2+divide((int64_t)(x-ex)*MIRROR_WIDTH*2048,(x-ex<0?near:far)*3824)-2;
    int x1=MIRROR_WIDTH/2+divide((int64_t)(x+ex)*MIRROR_WIDTH*2048,(x+ex>0?near:far)*3824)+2;
    int y0=MIRROR_HEIGHT/2-divide((int64_t)(y+ey)*MIRROR_HEIGHT*2048,(y+ey>0?near:far)*2868)-2;
    int y1=MIRROR_HEIGHT/2-divide((int64_t)(y-ey)*MIRROR_HEIGHT*2048,(y-ey<0?near:far)*2868)+2;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>=MIRROR_WIDTH)x1=MIRROR_WIDTH-1;
    if(y1>=MIRROR_HEIGHT)y1=MIRROR_HEIGHT-1;
    if(x0>x1 || y0>y1)return 1;
    unsigned closest=COVERED+(unsigned)divide(INT64_C(1)<<30,near)+256;
    for(int ty=y0/8;ty<=y1/8;ty++)for(int tx=x0/8;tx<=x1/8;tx++) {
        unsigned tile=(unsigned)(ty*(MIRROR_WIDTH/8)+tx);
        if(m->tile_dirty[tile]) {
            uint32_t min=UINT32_MAX;
            for(int yy=ty*8;yy<ty*8+8;yy++)for(int xx=tx*8;xx<tx*8+8;xx++) {
                unsigned at=tile_index((unsigned)xx,(unsigned)yy);if(m->tiles[at].depth && m->tiles[at].depth<min)min=m->tiles[at].depth;
            }
            m->tile_depth[tile]=min;m->tile_dirty[tile]=0;
        }
        if(m->tile_depth[tile]<=closest)return 0;
    }
    return 1;
}
static uint64_t proximity(const SceneTree *b,const int32_t p[3]) {
    uint64_t value=0;for(int j=0;j<3;j++){int d=p[j]<b->low[j] ? b->low[j]-p[j] : p[j]>b->high[j] ? p[j]-b->high[j] : 0;value+=(uint64_t)d*d;}return value;
}
void mirror_world_layer(Mirror *m,const Scene *s,const uint8_t *texels,const uint16_t *palettes,unsigned size,const uint8_t *const *frames,int alpha) {
    /* A reflected eye can lie inside solid BSP. Do not locate its zone there:
     * Unreal inherits the mirror's zone, not the physical virtual-eye zone.
     * Bounds traversal + a depth buffer conservatively resolves visibility. */
    {
        unsigned stack[64]={0},top=s->tree_count?1:0;
        while(top) {
            unsigned at=stack[--top];const SceneTree *b=&s->tree[at];
            if(s->tree_zones && !(s->tree_zones[at]&m->zones))continue;
            SceneBounds bounds;memcpy(bounds.low,b->low,6);memcpy(bounds.high,b->high,6);if(!mirror_bounds(m,&bounds) || mirror_occluded(m,&bounds))continue;
            if(!b->count){if(top+2>64)break;unsigned near=b->first,far=b->right;if(proximity(&s->tree[near],m->reflected.position)>proximity(&s->tree[far],m->reflected.position)){unsigned temp=near;near=far;far=temp;}stack[top++]=far;stack[top++]=near;continue;}
            for(unsigned i=b->first;i<b->first+b->count;i++) {
                if(s->triangle_zones && !(m->zones&((UINT64_C(1)<<s->triangle_zones[i][0])|(UINT64_C(1)<<s->triangle_zones[i][1]))))continue;
                if(s->flags[i]&(2|SCENE_MIRROR) || !!(s->flags[i]&8)!=alpha || !mirror_bounds(m,&s->bounds[i]))continue;
                if(s->faces && !(s->flags[i]&1)) {
                    int64_t d=-(int64_t)scene_face(s,i)->distance*16384;for(int j=0;j<3;j++)d+=(int64_t)scene_face(s,i)->normal[j]*m->reflected.position[j];if(d< -16384)continue;
                }
                MirrorVertex v[4];unsigned n=surface_vertices(s,i,v),material=s->materials[i];
                MirrorMaterial t={texels+material*size*size,palettes+material*256,size,s->flags[i],31};
                if(frames)t.pixels=frames[material];
                mirror_polygon(m,v,n,&t,s->colors[i]);
            }
        }
    }
}
void mirror_world(Mirror *m,const Scene *s,const uint8_t *texels,const uint16_t *palettes,unsigned size,const uint8_t *const *frames) {
    mirror_world_layer(m,s,texels,palettes,size,frames,0);mirror_world_layer(m,s,texels,palettes,size,frames,1);
}
void mirror_finish(Mirror *m) {
    /* Original PF_Translucent surface over the reflected child frame. Black
     * contributes nothing; unlike normal alpha it does not erase the mirror. */
    for(unsigned i=0;i<MIRROR_PIXELS;i++)if(m->mask[i]) {
        const MirrorPixel *p=&m->tiles[tile_index(i%MIRROR_WIDTH,i/MIRROR_WIDTH)];
        unsigned color=0;for(int j=0;j<15;j+=5){unsigned src=(p->base>>j)&31,dst=(p->color>>j)&31,v=dst*(31-src);color|=(src+((v+1+(v>>5))>>5))<<j;}
        m->pixels[i]=(uint16_t)(0x8000|color);
    }
}
