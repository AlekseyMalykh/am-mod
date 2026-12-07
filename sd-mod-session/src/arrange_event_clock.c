#include "arrange_event_clock.h"
#include <float.h>
#include <math.h>

int am_arrange_event_offset(
    long double begin,
    long double step,
    long double target,
    unsigned frames,
    unsigned *offset
){
    if(!offset || !isfinite(begin) ||
       !isfinite(step) || !isfinite(target) ||
       begin < 0 || target < 0 ||
       step <= 0 || !frames || frames > 8192)
        return -1;

    long double q=(target-begin)/step;

    if(!isfinite(q))return -1;

    long double tolerance=
        16.0L*LDBL_EPSILON*fmaxl(1.0L,fabsl(q));

    /*
     * A crossing between the previous and current sample
     * belongs to frame zero, unless this is a fresh seek.
     * The scheduler owns seek/chase policy.
     */
    long double index=ceill(q-tolerance);

    if(index<0 || index>=frames)return 0;

    *offset=(unsigned)index;
    return 1;
}
