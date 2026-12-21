#ifndef SIGHTS_H
#define SIGHTS_H
/* Coordinates relative to the centre of the 16x16 HUD tile group. */
static inline int sight_pixel(int shape,int x,int y){
    int r=x*x+y*y;
    if(shape==1)return r<=1;
    if(shape==2)return (!x || !y) && r>=4 && r<=25;
    if(shape==3)return r>=20 && r<=29;
    return shape==0 && (!x || !y) && (!r || r==4 || r==9 || r==16);
}
#endif
