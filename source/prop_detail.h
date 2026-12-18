#ifndef PROP_DETAIL_H
#define PROP_DETAIL_H
/* Projected bounding-sphere diameter in pixels, with hysteresis. */
static inline unsigned prop_detail(unsigned previous,unsigned pixels) {
    if(previous>2)return pixels>=96 ? 0 : pixels>=48 ? 1 : 2;
    if(previous==0)return pixels<80 ? (pixels<40 ? 2 : 1) : 0;
    if(previous==1)return pixels>112 ? 0 : pixels<40 ? 2 : 1;
    return pixels>112 ? 0 : pixels>56 ? 1 : 2;
}
#endif
