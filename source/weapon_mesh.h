#ifndef WEAPON_MESH_H
#define WEAPON_MESH_H
typedef struct {
    const short (*positions)[3];
    const unsigned short (*triangles)[3];
    const short (*uv)[6];
    const short (*muzzle)[3];
    const unsigned char *pixels;
    const unsigned short *palette;
    unsigned vertices,polygons;
} WeaponMesh;
#endif
