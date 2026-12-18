"""Check both budgets of the Vortex platform using the actual strip emitter."""
import subprocess
import tempfile
from pathlib import Path
src=Path('source/main.c').read_text()
emitter=src[src.index('static unsigned fan_step'):src.index('static __attribute__((target("arm"),noinline)) int flash_interior')]
emitter=emitter.replace('__attribute__((target("arm"),noinline))','')
c=r'''
#include <math.h>
#include <assert.h>
static int sinLerp(int a){return lround(sin(a*(6.28318530718/32768))*4096);}
#include "vortex_lighting.h"
#include "flash_lighting.h"
static WorldLighting lighting;
static FlashLighting flashes;
static Scene bsp_scene;
enum { GL_QUADS, GL_QUAD_STRIP };
static int mode,index_in_strip,row,strips,step,half;
static unsigned colour;
static int u,v;
static void glColor(unsigned x){colour=x;}
static void glTexCoord2t16(int a,int b){u=a;v=b;}
static void glBegin(int m){mode=m;index_in_strip=0;}
static void glEnd(void){
    if(mode==GL_QUAD_STRIP){
        assert(index_in_strip==2*(8/step+1));
        row+=step;strips++;
    }
}
static void glVertex3v16(int x,int y,int z){
    assert(mode==GL_QUAD_STRIP);
    const int16_t *p=bsp_scene.triangles[lighting.panel],*uv=bsp_scene.uv[lighting.panel];
    int a=(index_in_strip/2)*step,b=row+(index_in_strip%2)*step;
    int coords[]={x,y,z,u,v};
    for(int k=0;k<5;k++){
        int stride=k<3?3:2;
        const int16_t *q=k<3?p+k:uv+(k-3);
        double value=((8-a)*q[0]+(a-b)*q[stride]+b*q[2*stride])/8.;
        int expected=(int)floor(value+.5);
        assert(coords[k]==(k>=3 && half ? expected/2 : expected));
    }
    unsigned base=light_color(&lighting,lighting.records[b*9+a-81]);
    assert(colour==(flashes.count?flash_color(&flashes,1,x,y,z,base):base));
    index_in_strip++;
}
'''+emitter+r'''
int main(void){
    (void)light_tick;(void)flash_tick;(void)flash_model;
    MapFile m={0};
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    assert(light_load(&lighting,&m,"build/nitrofs/maps/vortex.lit"));
    bsp_scene=m.scene;
    flash_reset(&flashes,&m);
    flashes.mask[lighting.panel]=1;
    flashes.lights[0]=(Flash){.p={2130,-3884,7810},.radius=919,.scale=4096,.rgb={6,6,22}};
    for(int active=0;active<=1;active++)for(half=0;half<=1;half++)
    for(step=1;step<=2;step++)for(unsigned tick=0;tick<108;tick++){
        rotor_levels(lighting.level+ROTOR_FIRST,tick);
        flashes.count=active;fan_step=step;row=strips=0;
        draw_fan_panel(lighting.panel,half);
        assert(mode==GL_QUADS && strips==8/step && row==8);
        assert(fan_extra_polys+1==(unsigned)(strips*strips));
        assert(fan_extra_vertices+4==(unsigned)(2*strips*(strips+1)));
    }
    flash_reset(&flashes,NULL);light_close(&lighting);map_file_unload(&m);
    puts("PASS 864 platform draws with full and half UVs, both grids and optional bolt");
}
'''
with tempfile.TemporaryDirectory() as work:
    test=Path(work)/'fan.c'
    exe=Path(work)/'fan'
    test.write_text(c)
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-Isource',
                    'source/scene.c','source/map_file.c',test,'-lm','-o',exe],check=True)
    subprocess.run([exe],check=True)
