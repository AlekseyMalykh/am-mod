#ifndef AM_ARRANGE_PROBABILITY_H
#define AM_ARRANGE_PROBABILITY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct am_arrange_probability_key {
    uint64_t seed;
    uint64_t track;
    uint64_t clip;
    uint64_t pattern;
    uint64_t event;
    uint64_t cycle;
    uint64_t lap;
};

uint64_t am_arrange_probability_hash(
    const struct am_arrange_probability_key *
);

int am_arrange_probability_accept(
    const struct am_arrange_probability_key *,
    unsigned percent
);

#ifdef __cplusplus
}
#endif
#endif
