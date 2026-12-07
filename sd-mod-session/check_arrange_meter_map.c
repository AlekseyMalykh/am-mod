#include "src/arrange_meter_map.h"
#include <assert.h>
#include <stdio.h>

static void check(
    const struct am_arrange_meter_point *map,
    unsigned count,
    int64_t tick,
    int64_t bar,
    unsigned beat,
    unsigned remainder
){
    struct am_arrange_bbt p;
    assert(am_arrange_meter_position(map,count,tick,&p));
    assert(p.bar==bar);
    assert(p.beat==beat);
    assert(p.tick==remainder);
}

int main(void){
    assert(am_arrange_meter_bar(
        (struct am_arrange_meter){4,4})==3840);

    assert(am_arrange_meter_bar(
        (struct am_arrange_meter){3,4})==2880);

    assert(am_arrange_meter_bar(
        (struct am_arrange_meter){5,4})==4800);

    assert(am_arrange_meter_bar(
        (struct am_arrange_meter){7,8})==3360);

    const struct am_arrange_meter_point map[]={
        {0,{4,4}},
        {3840,{3,4}},
        {6720,{7,8}},
        {10080,{5,4}}
    };

    assert(am_arrange_meter_map_valid(map,4));

    check(map,4,0,1,1,0);
    check(map,4,3839,1,4,959);
    check(map,4,3840,2,1,0);
    check(map,4,6719,2,3,959);
    check(map,4,6720,3,1,0);
    check(map,4,10079,3,7,479);
    check(map,4,10080,4,1,0);
    check(map,4,14880,5,1,0);

    /* Reject ambiguous or invalid map boundaries. */
    const struct am_arrange_meter_point bad[]={
        {0,{4,4}},
        {1000,{7,8}}
    };

    assert(!am_arrange_meter_map_valid(bad,2));
    assert(!am_arrange_meter_valid(
        (struct am_arrange_meter){4,0}));
    assert(!am_arrange_meter_valid(
        (struct am_arrange_meter){4,3}));

    puts("PASS meter map 4/4 3/4 7/8 5/4");
    return 0;
}
