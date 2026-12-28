#ifndef VISIBILITY_GRID_H
#define VISIBILITY_GRID_H
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "scene.h"

/* One 512 byte BVH mask and eight bytes of prop flags per occupied cell. Keep just the directory and
 * the current mask in RAM. The final 2048 bytes rank individual faces. Invalid/empty cells use regular BSP traversal. */
typedef struct {
    FILE *stream;
    int32_t origin[3], size[3];
    uint16_t *directory;
    unsigned offset, active, shift;
    uint8_t bits[2568];
} VisibilityGrid;
static inline void grid_close(VisibilityGrid *g){
    if(g->stream)fclose(g->stream);
    free(g->directory);
    *g=(VisibilityGrid){0};
}
static inline int grid_load(VisibilityGrid *g,const char *path,const Scene *s){
    grid_close(g);
    int32_t h[9];
    g->stream=fopen(path,"rb");
    if(!g->stream)return 0;
    if(fread(h,sizeof h,1,g->stream)!=1 || (h[0]!=0x33535650 && h[0]!=0x34535650) ||
       (unsigned)h[1]!=s->triangle_count || (unsigned)h[2]!=s->tree_count ||
       s->tree_count>4096 || s->triangle_count>16384)goto fail;
    g->shift=h[0]==0x34535650?11:10;
    unsigned n=1;
    for(int j=0;j<3;j++){
        if(h[j+6]<1 || h[j+6]>32 || h[j+3]!=s->tree[0].low[j]-(1<<(g->shift-1)))goto fail;
        g->origin[j]=h[j+3];g->size[j]=h[j+6];n*=g->size[j];
    }
    g->offset=sizeof h+n*2;
    g->directory=malloc(n*2);
    if(!g->directory || fread(g->directory,2,n,g->stream)!=n)goto fail;
    return 1;
fail:
    grid_close(g);return 0;
}
static inline const uint8_t *grid_mask(VisibilityGrid *g,const int32_t *position){
    if(!g->directory)return NULL;
    unsigned index=0;
    for(int j=0;j<3;j++){
        unsigned cell=((unsigned)position[j]-g->origin[j])>>g->shift;
        if(cell>=(unsigned)g->size[j])return NULL;
        index=index*g->size[j]+cell;
    }
    unsigned slot=g->directory[index];
    if(!slot)return NULL;
    if(slot!=g->active){
        g->active=0;
        if(fseek(g->stream,g->offset+(slot-1)*sizeof(g->bits),SEEK_SET) ||
           fread(g->bits,1,sizeof(g->bits),g->stream)!=sizeof(g->bits) || !(g->bits[0]&1))return NULL;
        g->active=slot;
    }
    return g->bits;
}
#endif
