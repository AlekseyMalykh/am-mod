#ifndef AM_ARRANGE_LOOP_CLOCK_H
#define AM_ARRANGE_LOOP_CLOCK_H
#include <stdint.h>
/* Accept cumulative native ticks or a sequence-local counter wrapping at the
 * loop edge. A backward seek or a missed whole pass refuses the take. */
struct am_arrange_loop_clock {int64_t length,raw,phase;unsigned seen,pass;};
static inline int am_arrange_loop_poll(struct am_arrange_loop_clock*c,int64_t raw){
 if(c->length<1||raw<0)return -1;
 int64_t phase=raw%c->length;unsigned edge=0;
 if(!c->seen){if(raw>=c->length)return -1;c->seen=1;}
 else if(raw>=c->raw){if(raw-c->raw>c->length)return -1;edge=(unsigned)(raw/c->length-c->raw/c->length);if(edge>1)return -1;}
 else{if(c->phase-phase<=c->length/2)return -1;edge=1;}
 c->raw=raw;c->phase=phase;c->pass+=edge;return (int)edge;
}
#endif
