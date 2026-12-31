#ifndef NYLEVE_SKY_H
#define NYLEVE_SKY_H
/* NyLeve's high-detail SkyZoneInfo0 is its own tiny landscape. Retain the
 * BSP UVs, irregular quads and alpha flags. Only camera rotation follows
 * the player. The low-detail zone and fake-backdrop faces never occlude it. */
enum { NY_SKY_ZONE=16,NY_SKY_CAMERA=220,NY_SKY_MAX=96 };
static uint16_t ny_sky_faces[NY_SKY_MAX];
static unsigned ny_sky_count,ny_sky_vertices;
enum { NY_SKY_SIZE=128, NY_SKY_BYTES=84*1024+7*8+32+3*16 };
static const uint8_t ny_sky_order[]={36,37,38,40,41,42,43,44,45,46,47};
/* A5I3 clouds, moon and flare, 16-colour ground, four-colour
 * backgrounds and masked ridges. Each palette precedes its pixels. */
static unsigned ny_sky_colors(unsigned i){
    return i==38 || i==41 || i==47 ? 8 : i==40 ? 16 : 4;
}
static uint8_t *ny_sky_load(uint8_t *data){
    if(!ny_sky_count)return NULL;
    FILE *f=fopen("nitro:/maps/nyleve.sky","rb");
    if(!f)return NULL;
    if(fread(data,1,NY_SKY_BYTES,f)!=NY_SKY_BYTES)data=NULL;
    fclose(f);return data;
}
static void ny_sky_index(MapFile *map){
    ny_sky_count=ny_sky_vertices=0;
    Scene *s=&map->scene;
    if(!s->triangle_zones || !s->flags || map->actor_count<=NY_SKY_CAMERA)return;
    for(unsigned i=0;i<s->triangle_count;i++){
        unsigned z=s->triangle_zones[i][1];
        if(z==NY_SKY_ZONE && ny_sky_count<NY_SKY_MAX){
            ny_sky_faces[ny_sky_count++]=i;
            ny_sky_vertices+=3+!!(s->flags[i]&16);
        }
        if(z==NY_SKY_ZONE || z==17 || s->materials[i]==3)((uint8_t*)s->flags)[i]|=2;
    }
}
static inline unsigned ny_horizon(void){
    return ny_sky_count && horizon_texture;
}
static void ny_sky_draw(int forward_y,int up_y){
    const Scene *s=&bsp_scene;
    const int16_t *camera=loaded_map.actors[NY_SKY_CAMERA].position;
    /* Four times the 60.53 degree HUD projection keeps distinct far
     * depths for the sky, moon, cloud plane and mountain silhouette. */
    m4x4 projection={{17551,0,0,0, 0,28082,0,0, 0,0,-16384,-16384, 0,0,0,0}};
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glEnable(GL_TEXTURE_2D);
    static const uint8_t order[]={37,36,40,41,38,47,42,43,44,45,46};
    for(unsigned k=0;k<sizeof(order);k++){
        unsigned material=order[k];
        projection.m[10]=-16384+(k<3?0:k<4?1:k<6?2:3);
        glLoadMatrix4x4(&projection);
        bind_map(game_texture_ids[material],material>=42 && material<=46);
        int pan=material==38?(campaign.ticks*7/10)&1023:0;
        glColor(RGB15(31,31,31));
        glPolyFmt(POLY_CULL_NONE|POLY_RENDER_FAR_POLYS|POLY_ALPHA(31)|POLY_ID(53+k%9));
        for(unsigned j=0;j<ny_sky_count;j++){
            unsigned i=ny_sky_faces[j];
            if(s->materials[i]!=material)continue;
            int n=3+!!(s->flags[i]&16);
            glBegin(n==4?GL_QUADS:GL_TRIANGLES);
            for(int v=0;v<n;v++){
                int16_t q[5];
                if(v==3)scene_fourth(s,i,q);
                const int16_t *p=v==3?q:s->triangles[i]+3*v;
                const int16_t *uv=v==3?q+3:s->uv[i]+2*v;
                int factor=world_texture_sizes[material]/64;
                glTexCoord2t16((uv[0]+(pan&511)*2)*factor,(uv[1]+pan)*factor);
                glVertex3v16((p[0]-camera[0])*16,(p[1]-camera[1])*16,(p[2]-camera[2])*16);
            }
            glEnd();
        }
    }
    if(ny_horizon() && (unsigned)fog_range<RANGE_COUNT){
        static const u8 veil[]={31,28,25,16};
        glBindTexture(0,0);
        glBindTexture(0,horizon_texture);
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        // Scale by the inverse vertical projection. At 4095 the DS
        // rounds the veil into the ridge depth and drops it.
        /* As the eye submerges, extend the haze over the sky without
         * tinting the HUD or adding a second translucent layer. */
        int dry=DIVE_TICKS-valley.wet;
        int up=up_y*16384/28082;
        horizon_draw(0,up*dry/DIVE_TICKS,(forward_y*dry-512*(int)valley.wet)/DIVE_TICKS,
                     4094,valley.rgb,air_mix(veil[fog_range],29,valley.wet,DIVE_TICKS));
        glPopMatrix(1);
        glMatrixMode(GL_PROJECTION);
    }
    glPopMatrix(1);
    glMatrixMode(GL_MODELVIEW);
}
#endif
