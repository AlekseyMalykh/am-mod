#include "arrange_ratchet.h"

static int64_t boundary(
    int64_t duration,
    unsigned count,
    unsigned index
){
    /*
     * Avoid overflow from duration * index.
     */
    const int64_t q=duration/count;
    const int64_t r=duration%count;

    return q*index+(r*index)/count;
}

int am_arrange_ratchet_part_get(
    int64_t onset,
    int64_t duration,
    unsigned count,
    unsigned index,
    struct am_arrange_ratchet_part *out
){
    if(!out ||
       onset<0 ||
       duration<0 ||
       duration>INT64_MAX-onset ||
       !count ||
       count>8 ||
       index>=count)
        return 0;

    /*
     * Multiple distinct musical onsets require
     * at least one tick per subdivision.
     */
    if(count>1 && duration<(int64_t)count)
        return 0;

    const int64_t a=
        boundary(duration,count,index);

    const int64_t b=
        boundary(duration,count,index+1);

    struct am_arrange_ratchet_part result={
        .onset=onset+a,
        .duration=b-a,
        .index=index,
        .count=count
    };

    *out=result;

    return 1;
}
