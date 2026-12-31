/* Reuse the R93 near clipping and projection at 128x80. Read the actual
 * lists retained by the two ROMs, before GPU texture ordering. */
#define main run_reference_93
#include "../nyleve93/coverage.c"
#undef main

static unsigned load(FILE *f,char *name,SceneCamera *cam,int *ids,Scene *s){
    unsigned n;
    if(fscanf(f,"%31s",name)!=1)return 0;
    assert(fscanf(f,"%d%d%d%d%d%u",cam->position,cam->position+1,cam->position+2,
                  &cam->yaw,&cam->pitch,&n)==6);
    assert(n && n<=2048);
    for(unsigned i=0;i<n;i++){
        assert(fscanf(f,"%d",&ids[i])==1);
        assert(ids[i]>=0 && (unsigned)ids[i]<s->triangle_count);
    }
    return n;
}
int main(int argc,char **argv){
    assert(argc==3);
    FILE *old=fopen(argv[1],"r"),*updated=fopen(argv[2],"r");
    assert(old && updated);
    MapFile map;
    assert(map_file_load(&map,"build/nitrofs/maps/nyleve.uds"));
    Scene *s=&map.scene;
    scene_set_view_height(160);
    unsigned views=0,total=0,total_missing=0;
    while(1){
        char a[32],b[32];
        SceneCamera v={0},w={0};
        int before[2048],after[2048];
        unsigned n=load(old,a,&v,before,s),m=load(updated,b,&w,after,s);
        if(!n){assert(!m);break;}
        assert(m && !strcmp(a,b) && !memcmp(&v,&w,sizeof(v)));
        int32_t axes[3][3];
        scene_axes(&v,*axes,axes[1],axes[2]);
        memset(zbuf,0,sizeof(zbuf));
        for(unsigned j=0;j<n;j++)project(s,&v,before[j],axes);
        float reference[H][W];
        memcpy(reference,zbuf,sizeof(zbuf));
        memset(zbuf,0,sizeof(zbuf));
        for(unsigned j=0;j<m;j++)project(s,&v,after[j],axes);
        unsigned loss=0;
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            total+=reference[y][x]>0;
            loss+=reference[y][x]>zbuf[y][x];
        }
        printf("%s %u -> %u world primitives, %u missing foreground samples\n",a,n,m,loss);
        total_missing+=loss;
        views++;
    }
    assert(views);
    printf("%u views, %u foreground samples, %u lost\n",views,total,total_missing);
    fclose(old);fclose(updated);map_file_unload(&map);
    return total_missing!=0;
}
