#ifndef AM_ARRANGE_METER_MAP_H
#define AM_ARRANGE_METER_MAP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AM_ARRANGE_PPQ 960

struct am_arrange_meter {
    unsigned numerator;
    unsigned denominator;
};

struct am_arrange_meter_point {
    int64_t tick;
    struct am_arrange_meter meter;
};

struct am_arrange_bbt {
    int64_t bar;
    unsigned beat;
    unsigned tick;
};

int am_arrange_meter_valid(struct am_arrange_meter);
int64_t am_arrange_meter_beat(struct am_arrange_meter);
int64_t am_arrange_meter_bar(struct am_arrange_meter);

int am_arrange_meter_map_valid(
    const struct am_arrange_meter_point *,
    unsigned count
);

int am_arrange_meter_position(
    const struct am_arrange_meter_point *,
    unsigned count,
    int64_t tick,
    struct am_arrange_bbt *
);

#ifdef __cplusplus
}
#endif
#endif
