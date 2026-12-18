#include "map_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
_Static_assert(sizeof(SceneTree)==18,"Map tree wire layout");
_Static_assert(sizeof(ScenePlane)==14,"Map plane wire layout");
_Static_assert(sizeof(ActorDef)==84,"Actor wire layout");
_Static_assert(sizeof(MoverDef)==176,"Mover wire layout");
_Static_assert(sizeof(MoverTriangle)==34,"Mover triangle wire layout");
_Static_assert(sizeof(ScenePortal)==20,"Portal wire layout");
_Static_assert(sizeof(SceneHull)==20,"Hull wire layout");
_Static_assert(sizeof(SceneHullPlane)==12,"Hull plane wire layout");
_Static_assert(sizeof(SceneQuad)==12,"Quad wire layout");
_Static_assert(sizeof(ScenePan)==4,"Sparse pan wire layout");

static unsigned read32(const unsigned char *p) {
    return (unsigned)p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
static int map_file_parse_internal(MapFile *m,void *data,size_t bytes,size_t file_bytes,void *upload,size_t cut_start,size_t cut_end) {
    memset(m,0,sizeof(*m));
    if (!data || bytes<128 || file_bytes>3*1024*1024) return 0;
    const unsigned char *p=data;
    unsigned words[32];
    for (int i=0;i<32;i++) words[i]=read32(p+i*4);
    if (words[0]!=0x4d534455 || (words[1]!=1 && words[1]!=2 && words[1]!=3) || words[2]!=file_bytes || words[3]>32 || 128+words[3]*16>bytes) return 0;
    if (!words[4] || words[4]>65535 || !words[5] || words[5]>65535 || words[6]>32767 || words[7]>120 || words[9]>256*65536 || !words[9]) return 0;
    unsigned texture_size=words[30] ? words[30] : 32;
    if(texture_size!=16 && texture_size!=32)return 0;
    const void *chunks[27]={0};unsigned pan_stride=0;
    unsigned sizes[27]={0},starts[27]={0},ends[27]={0};
    const unsigned stride[27]={0,18,2,18,14,12,1,1,8,12,texture_size*texture_size,512,84,1,176,34,2,2,8,20,20,12,2,12,2,2,2};
    for (unsigned i=0;i<words[3];i++) {
        const unsigned char *entry=p+128+i*16;
        unsigned id=read32(entry),offset=read32(entry+4),count=read32(entry+8),size=read32(entry+12);
        if (!id || id>=27 || (words[1]<3 && id>=25) || chunks[id] || offset%4 || (id==18 && offset%8) || offset<128+words[3]*16 || offset>file_bytes || (id==24 ? (size!=2 && size!=4) : size!=stride[id]) || count>(file_bytes-offset)/size) return 0;
        if(id==24)pan_stride=size;
        unsigned expected=id==25 ? words[4] : id==26 ? words[28] : id==24 ? (size==2?words[4]:words[31]) : id==23 ? words[29] : id==20 ? words[27] : id==21 ? words[28] : id==22 ? words[6] : id==19 ? words[26] : id==18 ? words[5] : id==17 ? words[6] : id==16 ? words[4] : id==14 ? words[23] : id==15 ? words[24] : id==12 ? words[21] : id==13 ? words[22] : id==3 ? words[5] : id==4 ? words[6] : id>=10 ? words[7] : words[4];
        if (words[1]==3 && (id==8 || id==21)) {
            if (count>expected) return 0;
        } else if (count!=expected) return 0;
        for (unsigned j=1;j<27;j++) if (chunks[j] && count && sizes[j] && offset<ends[j] && offset+count*size>starts[j]) return 0;
        starts[id]=offset;ends[id]=offset+count*size;
        if(upload && (id==10 || id==11)){
            if(offset<cut_start || offset+(size_t)count*size>cut_end)return 0;
            chunks[id]=(const unsigned char *)upload+offset-cut_start;
        }else{
            if(upload && count && offset<cut_end && offset+(size_t)count*size>cut_start)return 0;
            size_t resident_offset=offset-(upload && offset>=cut_end?cut_end-cut_start:0);
            if(resident_offset>bytes || (size_t)count*size>bytes-resident_offset)return 0;
            chunks[id]=p+resident_offset;
        }
        sizes[id]=count;
    }
    for (unsigned index_kind=25; index_kind<=26; index_kind++) {
        unsigned table=index_kind==25 ? 8 : 21;
        unsigned total=index_kind==25 ? words[4] : words[28];
        const uint16_t *indices=chunks[index_kind];
        if (!indices && sizes[table]!=total) return 0;
        if (indices) {
            for (unsigned i=0;i<total;i++) if (indices[i]>=sizes[table]) return 0;
        }
    }
    for (int i=1;i<12;i++) if (!chunks[i]) return 0;
    for (int i=12;i<16;i++) if (words[21+i-12] && !chunks[i]) return 0;
    if (words[21]>2048 || words[23]>128 || words[24]>10000) return 0;
    if(words[25]>64 || words[26]>4096)return 0;
    if(words[25] && (!chunks[16] || !chunks[17] || !chunks[18] || !chunks[19]))return 0;
    const uint8_t (*triangle_zones)[2]=chunks[16],(*plane_zones)[2]=chunks[17];
    const ScenePortal *portals=chunks[19];
    for(unsigned i=0;i<sizes[16];i++) if(triangle_zones[i][0]>=64 || triangle_zones[i][1]>=64)return 0;
    for(unsigned i=0;i<sizes[17];i++) if(plane_zones[i][0]>=64 || plane_zones[i][1]>=64)return 0;
    for(unsigned i=0;i<sizes[19];i++) if(portals[i].zones[0]>=64 || portals[i].zones[1]>=64)return 0;
    if(words[27]>32767 || words[28]>300000)return 0;
    if(words[27] && (!chunks[20] || !chunks[21] || !chunks[22]))return 0;
    const SceneHull *hulls=chunks[20];const uint16_t *plane_hulls=chunks[22];
    for(unsigned i=0;i<words[27];i++)if(hulls[i].first>words[28] || hulls[i].count>words[28]-hulls[i].first)return 0;
    for(unsigned i=0;i<sizes[22];i++)if(plane_hulls[i]!=65535 && plane_hulls[i]>=words[27])return 0;
    const MoverDef *movers=chunks[14];
    const MoverTriangle *mesh=chunks[15];
    for (unsigned i=0;i<words[23];i++) {
        const MoverDef *d=&movers[i];
        if (d->actor>=words[21] || (unsigned)d->first+d->count>words[24] || d->key_count<2 || d->key_count>8 || ((d->flags>>8)&7)>=d->key_count || d->mode<1 || d->mode>5) return 0;
    }
    for (unsigned i=0;i<words[24];i++) if (mesh[i].material>=words[7]) return 0;
    Scene s={.triangles=chunks[1],.colors=chunks[2],.tree=chunks[3],.planes=chunks[4],.uv=chunks[5],
             .materials=chunks[6],.flags=chunks[7],.pan_speeds=pan_stride==2?chunks[24]:NULL,.pan_entries=pan_stride==4?chunks[24]:NULL,.pan_count=pan_stride==4?sizes[24]:0,.face_indices=chunks[25],.hull_plane_indices=chunks[26],.faces=chunks[8],.bounds=chunks[9],
             .triangle_count=words[4],.tree_count=words[5],.plane_count=words[6],.quads=chunks[23],.quad_count=sizes[23],
             .triangle_zones=triangle_zones,.plane_zones=plane_zones,.tree_zones=chunks[18],.portals=portals,.zone_count=words[25],.portal_count=words[26],.hulls=hulls,.hull_planes=chunks[21],.plane_hulls=plane_hulls,.hull_count=words[27],.hull_plane_count=words[28]};
    for(unsigned i=0;i<s.pan_count;i++)if(s.pan_entries[i].primitive>=s.triangle_count || (i && s.pan_entries[i-1].primitive>=s.pan_entries[i].primitive))return 0;
    for (int j=0;j<3;j++) {
        s.spawn[j]=(int32_t)words[10+j];
        if (s.spawn[j]<-32767 || s.spawn[j]>32767) return 0;
    }
    s.yaw=(int)words[13];s.pitch=(int)words[14];s.root_outside=(int)words[15];
    s.step=(int)words[16];s.radius=(int)words[17];s.near_clip=(int)words[18];s.far_clip=(int)words[19];s.view_scale=(int)words[20];
    if (s.root_outside<0 || s.root_outside>1 || s.step<=0 || s.radius<s.step || s.near_clip<=0 || s.far_clip<=s.near_clip || s.view_scale<=0) return 0;
    if(words[29]>words[4] || sizes[23]!=words[29])return 0;
    for(unsigned i=0;i<s.quad_count;i++)if(s.quads[i].primitive>=s.triangle_count || (i && s.quads[i-1].primitive>=s.quads[i].primitive) || (s.flags[s.quads[i].primitive]&48)!=48)return 0;
    unsigned stored=0;
    for (unsigned i=0;i<s.triangle_count;i++) {
        if (s.materials[i]>=words[7] || (words[1]==1 && (s.flags[i]&48)) || ((s.flags[i]&32) && !(s.flags[i]&16))) return 0;
        if(s.flags[i]&32){if(stored>=s.quad_count || s.quads[stored++].primitive!=i)return 0;}
        if(s.flags[i]&16) {
            int16_t fourth_point[5];scene_fourth(&s,i,fourth_point);
            for(int j=0;j<3;j++) {
                int fourth=(s.flags[i]&32) ? fourth_point[j] : s.triangles[i][j]-s.triangles[i][3+j]+s.triangles[i][6+j];
                if(fourth< -32768 || fourth>32767 || fourth<s.bounds[i].low[j] || fourth>s.bounds[i].high[j])return 0;
            }
            for(int j=0;j<2;j++) {
                int uv=(s.flags[i]&32) ? fourth_point[3+j] : s.uv[i][j]-s.uv[i][2+j]+s.uv[i][4+j];
                if(uv< -32768 || uv>32767)return 0;
            }
        }
    }
    for (unsigned i=0;i<s.tree_count;i++) {
        const SceneTree *n=&s.tree[i];
        if (n->count ? ((unsigned)n->first+n->count>s.triangle_count) : (n->first>=s.tree_count || n->right>=s.tree_count || n->first<=i || n->right<=i)) return 0;
    }
    for (unsigned i=0;i<s.plane_count;i++) {
        const ScenePlane *n=&s.planes[i];
        if (n->back< -1 || n->front< -1 || n->back>=(int)s.plane_count || n->front>=(int)s.plane_count) return 0;
    }
    m->texture_upload=upload;m->texture_upload_bytes=cut_end-cut_start;
    m->allocation=data;m->bytes=bytes;m->capacity=bytes;m->scene=s;m->texels=chunks[10];m->palettes=chunks[11];
    m->materials=sizes[10];m->unit_scale_q16=(int)words[9];
    m->texture_size=texture_size;
    m->actors=chunks[12];m->actor_count=sizes[12];m->strings=chunks[13];m->string_bytes=sizes[13];
    m->movers=movers;m->mover_triangles=mesh;m->mover_count=words[23];m->mover_triangle_count=words[24];
    if (m->actor_count>2048 || (m->string_bytes && m->strings[m->string_bytes-1])) { memset(m,0,sizeof(*m));return 0; }
    return 1;
}
int map_file_parse(MapFile *m,void *data,size_t bytes){return map_file_parse_internal(m,data,bytes,bytes,NULL,0,0);}
int map_file_load_resident(MapFile *m,const char *path){memset(m,0,sizeof(*m));return map_file_reload_resident(m,path);}
int map_file_reload_resident(MapFile *m,const char *path){
    void *previous=m->allocation;size_t capacity=m->capacity;
    free(m->texture_upload);memset(m,0,sizeof(*m));m->allocation=previous;m->capacity=capacity;
    FILE *f=fopen(path,"rb");if(!f)return 0;
    if(fseek(f,0,SEEK_END)){fclose(f);return 0;}
    long length=ftell(f);rewind(f);
    unsigned char header[128+32*16];
    if(length<128 || length>3*1024*1024 || fread(header,1,128,f)!=128){fclose(f);return 0;}
    unsigned count=read32(header+12);if(count>32 || fread(header+128,16,count,f)!=count){fclose(f);return 0;}
    size_t first=0,tex=0,palette_first=0,pal=0;
    for(unsigned i=0;i<count;i++){
        const unsigned char *e=header+128+i*16;unsigned id=read32(e);
        if(id==10){first=read32(e+4);tex=(size_t)read32(e+8)*read32(e+12);}
        if(id==11){palette_first=read32(e+4);pal=(size_t)read32(e+8)*read32(e+12);}
    }
    size_t total=(size_t)length;
    if(!tex || !pal || first<128+count*16 || first>total || tex>total-first || pal>total-first-tex || palette_first!=first+tex){fclose(f);return 0;}
    size_t end=first+tex+pal;
    size_t resident=total-tex-pal;
    if(resident>capacity){free(previous);previous=NULL;capacity=0;m->allocation=NULL;m->capacity=0;}
    void *data=previous?previous:malloc(resident);
    if(!data){fclose(f);return 0;}
    void *upload=malloc(tex+pal);
    int ok=upload && !fseek(f,0,SEEK_SET) && fread(data,1,first,f)==first &&
        !fseek(f,(long)end,SEEK_SET) && fread((unsigned char *)data+first,1,total-end,f)==total-end &&
        !fseek(f,(long)first,SEEK_SET) && fread(upload,1,tex+pal,f)==tex+pal;
    fclose(f);MapFile parsed;
    if(!ok || !map_file_parse_internal(&parsed,data,resident,total,upload,first,end)){
        free(upload);if(data!=previous)free(data);return 0;
    }
    *m=parsed;m->capacity=previous?capacity:resident;return 1;
}
int map_file_load(MapFile *m,const char *path) {
    memset(m,0,sizeof(*m));
    return map_file_reload(m,path);
}
int map_file_reload(MapFile *m,const char *path) {
    free(m->texture_upload);
    void *previous=m->allocation;size_t capacity=m->capacity;
    memset(m,0,sizeof(*m));m->allocation=previous;m->capacity=capacity;
    FILE *f=fopen(path,"rb");if (!f) return 0;
    if (fseek(f,0,SEEK_END)) { fclose(f);return 0; }
    long bytes=ftell(f);rewind(f);
    if (bytes<128 || bytes>3*1024*1024) { fclose(f);return 0; }
    /* Reload already invalidates the old map. Free it before growing so a
     * compacted map never requires two complete levels at once. */
    if((size_t)bytes>capacity){free(previous);previous=NULL;capacity=0;m->allocation=NULL;m->capacity=0;}
    void *data=(size_t)bytes<=capacity ? previous : malloc((size_t)bytes);
    if (!data) { fclose(f);return 0; }
    size_t got=fread(data,1,(size_t)bytes,f);fclose(f);
    MapFile parsed;
    if (got!=(size_t)bytes || !map_file_parse(&parsed,data,(size_t)bytes)) { if(data!=previous)free(data);return 0; }
    if(data!=previous) { free(previous);capacity=(size_t)bytes; }
    *m=parsed;m->capacity=capacity;
    return 1;
}
#define MAP_POINTER_FIELDS(X) \
    X(scene.triangles) X(scene.colors) X(scene.tree) X(scene.planes) X(scene.uv) \
    X(scene.materials) X(scene.flags) X(scene.pan_speeds) X(scene.pan_entries) X(scene.faces) X(scene.bounds) \
    X(scene.triangle_zones) X(scene.plane_zones) X(scene.tree_zones) X(scene.portals) \
    X(scene.hulls) X(scene.hull_planes) X(scene.plane_hulls) X(scene.quads) X(scene.face_indices) X(scene.hull_plane_indices) \
    X(actors) X(strings) X(movers) X(mover_triangles)
size_t map_file_discard_textures(MapFile *m) {
    if(m->texture_upload){size_t bytes=m->texture_upload_bytes;free(m->texture_upload);m->texture_upload=NULL;m->texture_upload_bytes=0;m->texels=NULL;m->palettes=NULL;m->texture_discarded_bytes+=bytes;return bytes;}
    if(!m->allocation || !m->texels || !m->palettes || !m->materials)return 0;
    unsigned char *base=m->allocation;
    size_t first=(const unsigned char *)m->texels-base;
    size_t tex=(size_t)m->materials*m->texture_size*m->texture_size;
    size_t pal=(size_t)m->materials*512,end=first+tex+pal;
    if((const unsigned char *)m->palettes!=base+first+tex || end>m->bytes)return 0;
    size_t offsets[27],at=0;
#define SAVE_OFFSET(field) offsets[at++]=m->field ? (size_t)((const unsigned char *)m->field-base) : SIZE_MAX;
    MAP_POINTER_FIELDS(SAVE_OFFSET)
#undef SAVE_OFFSET
    size_t count=at,removed=tex+pal,new_bytes=m->bytes-removed;
    memmove(base+first,base+end,m->bytes-end);
    void *smaller=realloc(base,new_bytes);
    if(smaller){m->allocation=smaller;m->capacity=new_bytes;}
    base=m->allocation;
    for(size_t i=0;i<count;i++)if(offsets[i]!=SIZE_MAX && offsets[i]>=end)offsets[i]-=removed;
    at=0;
#define RESTORE_POINTER(field) m->field=offsets[at]==SIZE_MAX ? NULL : (const void *)(base+offsets[at]);at++;
    MAP_POINTER_FIELDS(RESTORE_POINTER)
#undef RESTORE_POINTER
    m->texels=NULL;m->palettes=NULL;m->bytes=new_bytes;m->texture_discarded_bytes+=removed;
    return removed;
}
#undef MAP_POINTER_FIELDS
void map_file_unload(MapFile *m) { free(m->texture_upload);free(m->allocation);memset(m,0,sizeof(*m)); }
