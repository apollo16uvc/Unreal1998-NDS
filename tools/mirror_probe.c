/* Host diagnostic of the same reflected child renderer used by the ROM. */
#include "map_file.h"
#include "mirror.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv) {
    if(argc!=7)return 2;
    MapFile map;assert(map_file_load(&map,"build/campaign/vortex/Vortex2.uds"));
    SceneCamera c={.position={atoi(argv[1]),atoi(argv[2]),atoi(argv[3])},.yaw=atoi(argv[4]),.pitch=atoi(argv[5])};
    uint16_t visible[SCENE_DRAW_LIMIT];SceneStats stats=scene_visible(&map.scene,&c,visible);
    Mirror *m=calloc(1,sizeof(*m)),*baseline=calloc(1,sizeof(*baseline));assert(m && baseline);
    assert(mirror_begin(m,&map.scene,&c,visible,stats.drawn,map.texels,map.palettes,map.texture_size));
    *baseline=*m;baseline->occlusion_enabled=0;baseline->zones=UINT64_MAX;
    mirror_world(m,&map.scene,map.texels,map.palettes,map.texture_size,NULL);
    mirror_world(baseline,&map.scene,map.texels,map.palettes,map.texture_size,NULL);
    mirror_finish(m);mirror_finish(baseline);
    unsigned changed=0;for(unsigned i=0;i<MIRROR_PIXELS;i++)changed+=m->pixels[i]!=baseline->pixels[i];
    printf("occlusion candidates %u -> %u; changed pixels %u; raster %u shaded %u tested %u\n",baseline->source_polygons,m->source_polygons,changed,m->raster_triangles,m->shaded_pixels,m->tested_pixels);
    assert(!changed);mirror_finish(m);
    FILE *f=fopen(argv[6],"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",MIRROR_WIDTH,MIRROR_HEIGHT);
    for(unsigned i=0;i<MIRROR_PIXELS;i++)for(unsigned j=0;j<15;j+=5){unsigned char v=(m->pixels[i]>>j)&31;v=(unsigned char)(v*255/31);assert(fwrite(&v,1,1,f)==1);}
    fclose(f);
    free(m);free(baseline);map_file_unload(&map);return 0;
}
