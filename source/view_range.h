#ifndef VIEW_RANGE_H
#define VIEW_RANGE_H

/* Value 2 retains the old Full campaign distances in existing saves. */
enum { RANGE_SHORT, RANGE_MEDIUM, RANGE_FAR, RANGE_UNLIMITED, RANGE_COUNT };
static inline int campaign_range(int base,int range){
    /* 2^17 exceeds the diagonal of the entire signed 16-bit map cube.
     * With the campaign near planes the Q12 projection rounds to infinity. */
    return range==RANGE_UNLIMITED ? 131072 : base*(range+2)/4;
}
static inline int castle_step(int range){
    /* Q12 projection term beyond unity. Zero gives an infinite far plane. */
    static const int step[RANGE_COUNT]={24,18,13,0};
    return step[range];
}

/* Shorter projections span more depth codes. Widen the lookup window
 * so nearby surfaces stay clear, including the clamped first entry. */
static inline unsigned range_shift(int range){
    return range<RANGE_FAR?5:6;
}

/* Z buffering concentrates the long distances into the last few fog slots.
 * Invert the quantized projection at each DS table boundary to place the
 * fade in world space. Keep a light atmospheric veil on Unlimited. */
static inline unsigned range_density(unsigned range,unsigned near_plane,
        unsigned horizon,unsigned bias,unsigned step,unsigned i){
    static const unsigned opacity[RANGE_COUNT]={127,125,120,72};
    if(!i)return 0;
    unsigned denominator=bias+(31-i)*step;
    unsigned depth=denominator ? 32768*near_plane/denominator : horizon;
    if(depth>=horizon)return opacity[range];
    unsigned t=depth*256/horizon;
    /* Start with a clear foreground and finish the fade before
     * clipping. Smoothstep flattens both ends of the ramp. */
    if(t<=16)return 0;
    if(t>=232)return opacity[range];
    unsigned x=t-16;
    x+=x*(216-x)/512;
    return (opacity[range]*x*x*(648-2*x)+5038848)/10077696;
}
#endif
