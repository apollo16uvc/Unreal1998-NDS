"""Capture the renderer's actual DS command arguments in a host-side stub."""
import os
import subprocess
import tempfile
from pathlib import Path
src=Path('source/main.c').read_text()
start=src.index('static inline uint32_t packed_uv')
end=src.index('#endif',start)
source=('''#include <assert.h>
#include <math.h>
static int sinLerp(int angle){return lround(sin(angle*(6.28318530718/32768))*4096);}
#include "vortex_lighting.h"
#define RENDER_HOT
#define DTCM_DATA
static Scene bsp_scene;
static WorldLighting lighting;
static uint32_t GFX_TEX_COORD;
static unsigned saved,color,v,half;
static const int16_t *pos,*uv;
static uint16_t *tags;
static inline void glColor(unsigned c){color=c;}
static inline void glTexCoord2t16(int u,int v){GFX_TEX_COORD=(uint16_t)u|((unsigned)(uint16_t)v<<16);}
static inline void glVertex3v16(int x,int y,int z){
    assert(x==pos[0] && y==pos[1] && z==pos[2]);
    assert(color==light_color(&lighting,tags[v]));
    assert((int16_t)GFX_TEX_COORD==uv[0]/(half?2:1));
    assert((int16_t)(GFX_TEX_COORD>>16)==uv[1]/(half?2:1));
    v++;pos+=3;uv+=2;saved++;
}
'''+src[start:end]+'''
int main(){
    (void)light_tick;
    MapFile m={0};
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    assert(light_load(&lighting,&m,"build/nitrofs/maps/vortex.lit"));
    bsp_scene=m.scene;
    index_quads();
    for(unsigned t=0;t<130;t++){
        memset(corner_cache,0,sizeof(corner_cache));
        for(unsigned j=0;j<LIGHT_LEVELS;j++)lighting.level[j]=(t*27+j*7)%65;
        for(unsigned i=0;i<bsp_scene.triangle_count;i++){
            unsigned tag=bsp_scene.colors[i];
            if(!(tag&32768))continue;
            int16_t pts[12],tex[8],fourth[5];
            memcpy(pts,bsp_scene.triangles[i],18);
            memcpy(tex,bsp_scene.uv[i],12);
            unsigned quad=!!(bsp_scene.flags[i]&16);
            if(quad){
                scene_fourth(&bsp_scene,i,fourth);
                memcpy(pts+9,fourth,6);memcpy(tex+6,fourth+3,4);
            }
            pos=pts;uv=tex;tags=lighting.corners+(tag&32767);v=0;half=t%2;
            unsigned last=draw_gradient(i,tag,half,quad,color);
            assert(last==color && v==3+quad);
        }
    }
    printf("Verified %u vertex colors, positions and UVs against uncached reference.\\n",saved);
    light_close(&lighting);map_file_unload(&m);
}
''')

with tempfile.TemporaryDirectory() as work:
    test=Path(work)/'gradient_test.c'
    exe=Path(work)/'gradient_test'
    test.write_text(source)
    subprocess.run([os.environ.get('HOST_CC','cc'),'-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Isource','source/scene.c','source/map_file.c',test,'-lm','-o',exe],check=True)
    subprocess.run([exe],check=True)
