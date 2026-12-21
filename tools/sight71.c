// Test a segment against opaque world triangles. Stop short of the actor
// so a model attached to a wall survives floating-point contact.
typedef struct {float x,y,z;} V;
static V sub(V a,V b){return (V){a.x-b.x,a.y-b.y,a.z-b.z};}
static V cross(V a,V b){return (V){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
int visible(const V *world,int n,const V *eye,const V *samples,int count){
    for(int k=0;k<count;k++){
        V dir=sub(samples[k],*eye);
        int hit=0;
        for(int i=0;i<n;i++){
            const V *t=world+3*i;
            V h=cross(dir,t[2]);
            float det=dot(t[1],h);
            if(det>-1e-5f && det<1e-5f)continue;
            V d=sub(*eye,t[0]);
            float u=dot(d,h)/det;
            if(u<0 || u>1)continue;
            V q=cross(d,t[1]);
            float v=dot(dir,q)/det;
            if(v<0 || u+v>1)continue;
            float dist=dot(t[2],q)/det;
            if(dist>0.0001f && dist<0.9998f){hit=1;break;}
        }
        if(!hit)return 1;
    }
    return 0;
}
