#ifndef FLYBY_SKY_H
#define FLYBY_SKY_H
// The high-detail zone is separate from the castle BSP. It follows the
// camera's orientation (including roll), never its position.
typedef struct {s16 x,y,z,u,v;} SkyPoint;
typedef struct {s16 x,y,z;} MoonPoint;
typedef struct {MoonPoint centre;s16 radius,yaw;MoonPoint point[114];} Moon;
typedef struct {u8 index[3],uv[6];} MoonFace;
typedef struct {
    SkyPoint surface[82*3];
    Moon moon[3];
    MoonFace face[224];
    u16 pan[2];
} SkyZone;
_Static_assert(sizeof(SkyZone)==6562,"SkyZone packing");
enum {
    SKY_TEX=INTRO_TEX+LOGO_BYTES/8,
    SKY_PAL=INTRO_PAL+INTRO_PALETTE_BYTES/16
};

#include "storm64.h"
#include "atmosphere74.h"
static const u16 sky_lighting[246]={
#include "../prebuilt/sky75.h"
};
static inline void sky_surface(const SkyZone *sky,unsigned first,int n,int du,int dv){
    const SkyPoint *p=sky->surface+first;
    glBegin(GL_TRIANGLES);
    for(;n>0;n--,p++){
        glColor(sky_lighting[first++]);
        glTexCoord2t16(p->u+du,p->v+dv);
        glVertex3v16(p->x,p->y,p->z);
    }
    glEnd();
}

static void moon_draw(const SkyZone *sky,unsigned j,const m4x3 *view,u32 elapsed){
    const Moon *m=&sky->moon[j];
    int x=m->centre.x,y=m->centre.y,z=m->centre.z;
    const int *a=view->m;
    int depth=-((a[2]*x+a[5]*y+a[8]*z)>>12);
    int sx=(a[0]*x+a[3]*y+a[6]*z)>>12;
    int sy=(a[1]*x+a[4]*y+a[7]*z)>>12;
    int margin=2*m->radius;
    if(depth < -margin || abs(sx)>depth+margin || 4*abs(sy)>3*depth+4*margin)return;
    // Rotate around Unreal Z, converted to DS Y. The origin adjustment and
    // fixed import and actor roll are already in the packed vertex data.
    int angle=(int)(((int64_t)elapsed*m->yaw*1000)/119652);
    int sn=sinLerp(angle),cs=cosLerp(angle);
    MoonPoint pos[114];
    int dot[114];
    u16 color[114];
    for(int i=0;i<114;i++){
        MoonPoint p=m->point[i];
        int dx=(p.x*cs-p.z*sn)>>12,dz=(p.x*sn+p.z*cs)>>12;
        pos[i]=(MoonPoint){x+dx,y+p.y,z+dz};
        dot[i]=-(dx*x+p.y*y+dz*z);
        // Lit upper limb and a soft terminator, fixed in sky space.
        int l=(p.y*11-dx*8+dot[i]/1024)/m->radius+10;
        l=l<5?5:l>31?31:l;
        color[i]=RGB15(l,l,l);
    }
    GFX_TEX_FORMAT=(SKY_TEX+4096+512*j)|(3u<<20)|(3u<<23)|(4u<<26);
    GFX_PAL_FORMAT=SKY_PAL+5+32*j;
    glBegin(GL_TRIANGLES);
    for(int i=0;i<224;i++){
        const MoonFace *f=sky->face+i;
        if(dot[f->index[0]]+dot[f->index[1]]+dot[f->index[2]]<0)continue;
        for(int k=0;k<3;k++){
            unsigned ix=f->index[k];
            MoonPoint p=pos[ix];
            glColor(color[ix]);
            glTexCoord2t16(f->uv[2*k]*4,f->uv[2*k+1]*4);
            glVertex3v16(p.x,p.y,p.z);
        }
    }
    glEnd();
}

static void sky_draw(const SkyZone *sky,m4x3 view,u32 elapsed){
    // Use the narrow interval beyond the farthest castle depth. Multiplying
    // the whole projection by four retains precision near the sky camera.
    m4x4 projection={{16384,0,0,0, 0,21844,0,0, 0,0,-16380,-16384, 0,0,0,0}};
    view.m[9]=view.m[10]=view.m[11]=0;
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrix4x3(&view);
    glMatrixMode(GL_PROJECTION);
    glLoadMatrix4x4(&projection);
    glPolyFmt(POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(57));
    glColor(RGB15(31,31,31));
    for(unsigned j=0;j<2;j++){
        GFX_TEX_FORMAT=(SKY_TEX+1024*j)|(3u<<16)|(4u<<20)|(4u<<23)|(3u<<26);
        GFX_PAL_FORMAT=SKY_PAL+2*j;
        sky_surface(sky,210*j,j?18:210,0,0);
    }
    projection.m[10]=-16376;
    projection.m[14]=-1;
    glLoadMatrix4x4(&projection);
    glPolyFmt(POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(58));
    for(unsigned j=0;j<3;j++)moon_draw(sky,j,&view,elapsed);

    flight_flares(&view);
    if(storm_glow.power){
        storm_draw();
    }
    glMatrixMode(GL_MODELVIEW); glLoadMatrix4x3(&view);
    glMatrixMode(GL_PROJECTION);
    // Unreal pans at 35 * TexPanSpeed source texels/s. cloud1a is reduced
    // from 256 to 128 texels. Keep the fractional motion in Q12.4.
    projection.m[10]=-16368;
    projection.m[14]=0;
    glLoadMatrix4x4(&projection);
    int pan[2];
    for(int k=0;k<2;k++)
        pan[k]=(int)(((uint64_t)elapsed*sky->pan[k]*1000)/(59826*32))&2047;
    glPolyFmt(POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(59));
    GFX_TEX_FORMAT=(SKY_TEX+2048)|(3u<<16)|(4u<<20)|(4u<<23)|(6u<<26);
    GFX_PAL_FORMAT=SKY_PAL+4;
    glColor(RGB15(31,31,31));
    sky_surface(sky,228,18,pan[0],pan[1]);
    glMatrixMode(GL_MODELVIEW);
}
#endif
