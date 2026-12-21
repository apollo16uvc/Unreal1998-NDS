/* Generate exactly the same sparse strip lookup used on ARM9. */
#define LIGHT_LOAD_ONLY
#include "vortex_lighting.h"
#include "world_strips.h"
int main(int argc,char **argv){
    MapFile m;
    WorldLighting lighting={0};
    if(argc!=4 || !map_file_load(&m,argv[1]))return 1;
    const Scene *s=&m.scene;
    if(strcmp(argv[2],"-") && !light_load(&lighting,&m,argv[2]))return 1;
    unsigned panel=lighting.count?lighting.panel:s->triangle_count;
    uint8_t *links=calloc(s->triangle_count,1);
    uint16_t scratch[1280];
    if(!links)return 1;
    unsigned n=strip_index(s,lighting.corners,panel,links,scratch);
    unsigned words=n?n+(s->triangle_count+STRIP_BLOCK-1)/STRIP_BLOCK:0;
    uint16_t *wide=words?calloc(words,sizeof(*wide)):NULL;
    if(words && !wide)return 1;
    if(words)strip_extend(s,lighting.corners,panel,links,wide);
    FILE *f=fopen(argv[3],"wb");
    if(!f || fwrite(links,1,s->triangle_count,f)!=s->triangle_count)return 1;
    for(unsigned i=0;i<words;i++){fputc(wide[i]&255,f);fputc(wide[i]>>8,f);}
    free(links);free(wide);light_close(&lighting);map_file_unload(&m);
    return fclose(f)!=0;
}
