#ifndef AM_REPEAT_GESTURE_H
#define AM_REPEAT_GESTURE_H
#include <stdint.h>
/* Value-only: active bit0, physical-down bit1, previous latch bit2, start ms above.
 * Tap toggles; a hold is momentary even when it began from a latched state.
 * One packed value lets producer/cancel use a single atomic ownership word. */
#define AM_REPEAT_HOLD_MS 350u
static inline uint64_t am_repeat_gesture_edge(uint64_t state,unsigned down,uint64_t now){
 if(down){if(state&2u)return state;return (now<<3)|2u|((state&1u)<<2)|1u;}
 if(!(state&2u))return state;
 uint64_t start=state>>3;if(now>=start&&now-start>=AM_REPEAT_HOLD_MS)return 0;
 return (state&4u)?0u:1u;
}
#endif
