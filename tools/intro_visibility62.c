// Offline conservative visibility for the fixed flyby. Include a border
// outside the 256x192 view and sample at twice the DS linear resolution.
#include <math.h>
#include <stdint.h>
#include <string.h>
enum { W=544,H=408 };
static float depth[W*H];
static int owner[W*H];
void bake(int n,const int32_t *xyz,const int16_t *eye,const float *normal,const uint8_t *cutout,
          int frames,const int16_t *camera,uint8_t *out){
    for(int f=0;f<frames;f++,camera+=12,eye+=10,out+=n){
        memset(depth,0,sizeof(depth));
        // Resolve opaque depth first. Cutouts may test it, but never write it.
        for(int pass=0;pass<2;pass++)for(int i=0;i<n;i++){
            if(cutout[i]!=pass)continue;
            const int32_t *p=xyz+i*9;
            const float *axis=normal+i*3;
            if((p[0]-eye[0])*axis[0]+(p[1]-eye[1])*axis[1]+(p[2]-eye[2])*axis[2]>32)continue;
            float x[3],y[3],z[3];
            int outside=31,near=0;
            for(int j=0;j<3;j++,p+=3){
                int v[3];
                for(int k=0;k<3;k++)
                    v[k]=((p[0]*camera[k]+p[1]*camera[k+3]+p[2]*camera[k+6])>>12)+camera[9+k];
                int X=v[0],Y=v[1],Z=-v[2];
                outside&=(X*256 < -Z*(W/2)) | (X*256>Z*(W/2))<<1 |
                         (Y*256 < -Z*(H/2))<<2 | (Y*256>Z*(H/2))<<3 | (Z<64)<<4;
                if(Z<66){near++;continue;}
                z[j]=1.f/Z;
                x[j]=W/2+X*256*z[j]; y[j]=H/2-Y*256*z[j];
            }
            if(outside)continue;
            // Do not let a crossing polygon, masked cutout or translucent
            // material erase the wall behind it in the offline depth buffer.
            if(near){out[i]=1;continue;}
            float a=x[1]-x[0],b=x[2]-x[0],c=y[1]-y[0],d=y[2]-y[0],det=a*d-b*c;
            if(fabsf(det)<.001f)continue;
            int left=fmaxf(0,fminf(x[0],fminf(x[1],x[2])));
            int right=fminf(W-1,fmaxf(x[0],fmaxf(x[1],x[2])));
            int top=fmaxf(0,fminf(y[0],fminf(y[1],y[2])));
            int bottom=fminf(H-1,fmaxf(y[0],fmaxf(y[1],y[2])));
            for(int py=top;py<=bottom;py++)for(int px=left;px<=right;px++){
                float u=((px-x[0])*d-(py-y[0])*b)/det;
                float w=((py-y[0])*a-(px-x[0])*c)/det;
                if(u<0||w<0||u+w>1)continue;
                float inv=z[0]+u*(z[1]-z[0])+w*(z[2]-z[0]);
                int k=py*W+px;
                if(pass){
                    if(inv*1.02f>=depth[k]){out[i]=1;goto next_surface;}
                    continue;
                }
                if(inv>depth[k]){depth[k]=inv;owner[k]=i;}
            }
            next_surface:;
        }
        for(int k=0;k<W*H;k++)if(depth[k])out[owner[k]]=1;
    }
}
