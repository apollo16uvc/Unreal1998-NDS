#ifndef TEXTURE_DETAIL_H
#define TEXTURE_DETAIL_H
/* Optional resident high-detail textures; palettes can include a baked authored detail layer. */
typedef struct {unsigned map,material,size;const unsigned char *pixels;const unsigned short *palette;} TextureDetail;
#endif
