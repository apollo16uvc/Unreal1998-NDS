#ifndef ACTORS71_H
#define ACTORS71_H
typedef struct {s16 x,y,z;} FlightPoint;
typedef struct {u16 index[3],texture;s16 uv[6];} FlightFace;
typedef struct {u16 first,count,base;s16 x,y,z,c,s;u16 color;} FlightPose;
typedef struct {
    u16 offset[1559];
    FlightPose pose[ACTOR_DRAWS];
    FlightFace face[ACTOR_FACES];
    FlightPoint vertex[ACTOR_POINTS];
} FlightActors;
_Static_assert(sizeof(FlightActors)==ACTOR_ART_BYTES,"actor layout");
static void draw_flight_actors(const FlightActors *a,unsigned frame,int flash,int large,int small){
    // Mover37 is closed on the intro path. Its corners are all buried
    // inside masonry, so the exporter cannot test visibility at vertices.
    // Send the two exterior Tile5 triangles and let depth trim the arch.
    static const FlightPose glass={822,2,16795,-3520,11072,-5824,0,4096,RGB15(24,28,31)};
    unsigned end=a->offset[frame+1];
    for(unsigned k=a->offset[frame];k<=end;k++){
        const FlightPose *p=k==end?&glass:&a->pose[k];
        const FlightPoint *base=a->vertex+p->base;
        m4x3 local={{p->c,0,p->s,0,4096,0,-p->s,0,p->c,p->x,p->y,p->z}};
        glPushMatrix();
        glMultMatrix4x3(&local);
        int r=p->color&31,g=(p->color>>5)&31,b=p->color>>10;
        /* Keep the baked base. Vary nearby fixtures with the same
         * warm phases that light the surrounding stone. */
        for(unsigned j=0;j<sizeof(lamps66)/sizeof(*lamps66);j++){
            const s16 *torch=lamps66[j];
            int d=abs(p->x-torch[0])+abs(p->y-torch[1])+abs(p->z-torch[2]);
            if(d>=2048)continue;
            int heat=(j<2?large:small)*(2048-d)/2048;
            r+=heat;g+=heat*2/3;
        }
        r=r<0?0:r>31?31:r;g=g<0?0:g>31?31:g;
        glColor(RGB15(r+flash*(31-r)/9,g+flash*(31-g)/8,b+flash*(31-b)/6));
        unsigned last=~0u;
        for(unsigned j=0;j<p->count;j++){
            const FlightFace *f=&a->face[p->first+j];
            if(f->texture!=last){
                if(j)glEnd();
                last=f->texture;
                GFX_TEX_FORMAT=(INTRO_TEX+(INTRO_BYTES-ACTOR_TEXTURE_BYTES)/8+last*512)
                    |(3u<<16)|(3u<<20)|(3u<<23)|(4u<<26)|BIT(29);
                GFX_PAL_FORMAT=WATER_PAL+1+last*32;
                glBegin(GL_TRIANGLES);
            }
            for(int i=0;i<3;i++){
                const FlightPoint *v=base+f->index[i];
                glTexCoord2t16(2*f->uv[2*i],2*f->uv[2*i+1]);
                glVertex3v16(v->x,v->y,v->z);
            }
        }
        glEnd();
        glPopMatrix(1);
    }
}
#endif
