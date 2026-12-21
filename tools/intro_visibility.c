// Offline depth pass. Accumulate visible triangle IDs across a camera interval.
#include <math.h>
#define W 384
#define H 288
static float depth[H][W];
static int id[H][W];
void visible(int n,const float *v,unsigned char *mask){
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)depth[y][x]=0;
    for(int i=0;i<n;i++,v+=9){
        float x[3],y[3],z[3];
        int near=0;
        int outside=15;
        for(int j=0;j<3;j++){
            near+=v[3*j+2]<4;
            float X=v[3*j],Y=v[3*j+1],Z=v[3*j+2];
            outside&=(X<-Z*1.04f)|((X>Z*1.04f)<<1)|((Y<-Z*.78f)<<2)|((Y>Z*.78f)<<3);
            z[j]=1.f/v[3*j+2];
            x[j]=W/2+v[3*j]*z[j]*W/2;
            y[j]=H/2-v[3*j+1]*z[j]*W/2;
        }
        if(outside)continue;
        if(near){if(near<3)mask[i]=1;continue;}
        float a=x[1]-x[0],b=x[2]-x[0],c=y[1]-y[0],d=y[2]-y[0],det=a*d-b*c;
        if(fabsf(det)<.001f)continue;
        int left=fmaxf(0,fminf(x[0],fminf(x[1],x[2])));
        int top=fmaxf(0,fminf(y[0],fminf(y[1],y[2])));
        int right=fminf(W-1,fmaxf(x[0],fmaxf(x[1],x[2])));
        int bottom=fminf(H-1,fmaxf(y[0],fmaxf(y[1],y[2])));
        for(int py=top;py<=bottom;py++)for(int px=left;px<=right;px++){
            float u=((px-x[0])*d-(py-y[0])*b)/det;
            float w=((py-y[0])*a-(px-x[0])*c)/det;
            if(u<0||w<0||u+w>1)continue;
            float inv=z[0]+u*(z[1]-z[0])+w*(z[2]-z[0]);
            if(inv>depth[py][px]){depth[py][px]=inv;id[py][px]=i;}
        }
    }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)if(depth[y][x])mask[id[y][x]]=1;
}
