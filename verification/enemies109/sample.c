/* Host-only orthographic depth and UV samples, including both windings.
 * Coordinates are centered and scaled once for all detail levels. */
#include <math.h>
#include <stdint.h>
void project(int size, float (*out)[4], const float (*pos)[3], int count,
             const int (*mesh)[10]){
    for(int i=0;i<count;i++){
        const int *t=mesh[i];
        const float *a=pos[t[0]],*b=pos[t[1]],*c=pos[t[2]];
        float bx=b[0]-a[0],by=b[1]-a[1],cx=c[0]-a[0],cy=c[1]-a[1];
        float det=bx*cy-cx*by;
        if(fabsf(det)<1e-6f)continue;
        int left=fmaxf(0,fminf(a[0],fminf(b[0],c[0])));
        int right=fminf(size-1,fmaxf(a[0],fmaxf(b[0],c[0])));
        int top=fmaxf(0,fminf(a[1],fminf(b[1],c[1])));
        int bottom=fminf(size-1,fmaxf(a[1],fmaxf(b[1],c[1])));
        for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
            float dx=x+.5f-a[0],dy=y+.5f-a[1];
            float u=(dx*cy-dy*cx)/det,v=(dy*bx-dx*by)/det,w=1-u-v;
            if(u<0 || v<0 || w<0)continue;
            float depth=w*a[2]+u*b[2]+v*c[2];
            float *p=out[y*size+x];
            if(p[0] && p[1]>=depth)continue;
            p[0]=1+t[9];p[1]=depth;
            p[2]=w*t[3]+u*t[5]+v*t[7];
            p[3]=w*t[4]+u*t[6]+v*t[8];
        }
    }
}
