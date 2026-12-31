#ifndef HORIZON_H
#define HORIZON_H
/* A clamped A5I3 strip. Sample on the vertical component of the view
 * ray so the haze stays level when the camera rolls and tilts. */
enum { HORIZON_BYTES=8*64 };
static inline void horizon_pixels(unsigned char *out){
    for(int y=0;y<64;y++){
        int a=(31*y*y*(189-2*y)+125023)/250047;
        for(int x=0;x<8;x++)*out++=(a<<3)|7;
    }
}
#ifdef ARM9
static inline void horizon_vertex(int x,int y,int z,int height){
    // Nearly opaque at the skyline, clear above about 25 degrees.
    glTexCoord2t16(64,820-height*7/16);
    glVertex3v16(x,y,z);
}
/* Both callers supply identity matrices and a white palette. The plane
 * sits just in front of the sky. POLY_FOG keeps the destination fog
 * flag on any distant terrain that shares these last depth codes. */
static inline void horizon_draw(int right,int up,int forward,int depth,int color,int alpha){
    glColor(color);
    glPolyFmt(POLY_FOG|POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(alpha)|POLY_ID(52));
    glBegin(GL_QUADS);
    horizon_vertex(-4096,4096,depth,forward-right+up);
    horizon_vertex(4096,4096,depth,forward+right+up);
    horizon_vertex(4096,-4096,depth,forward+right-up);
    horizon_vertex(-4096,-4096,depth,forward-right-up);
    glEnd();
}
#endif
#endif
