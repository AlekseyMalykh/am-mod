#ifndef AM_ARRANGE_TRANSPORT_H
#define AM_ARRANGE_TRANSPORT_H
#include <stdint.h>
/* UI/control owner only. No native Sequence, Song or GUI pointers in the
 * consumer contract. A backend may acknowledge Play/Stop asynchronously. */
enum am_arrange_transport_backend_kind {AM_ARRANGE_TRANSPORT_NATIVE_SEQUENCE=1,AM_ARRANGE_TRANSPORT_INDEPENDENT_SYNTH=2};
enum am_arrange_transport_flags {AM_ARRANGE_RUNNING=1,AM_ARRANGE_CLOCK_VALID=2,AM_ARRANGE_NATIVE_RECORDING=4};
enum am_arrange_transport_phase {AM_ARRANGE_IDLE=0,AM_ARRANGE_WAITING=1,AM_ARRANGE_PLAYING=2,AM_ARRANGE_STOPPING=3,AM_ARRANGE_PREPARING=4};
struct am_arrange_transport_backend {
 unsigned kind;
 unsigned (*state)(void*);
 int64_t (*clock)(void*,uint64_t*,unsigned*);
 void (*play)(void*,int64_t);
 void (*stop)(void*,int);
 void*user;
};
struct am_arrange_transport_view {
 unsigned backend,flags,looping,recording,phase;
 uint64_t serial;
 int64_t position,progress,duration,from,to;
};
static inline unsigned am_arrange_transport_state(const struct am_arrange_transport_backend*b){return b&&b->state?b->state(b->user):0;}
static inline int64_t am_arrange_transport_clock(const struct am_arrange_transport_backend*b,uint64_t*serial,unsigned*running){
 if(serial)*serial=0;
 if(running)*running=0;
 return b&&b->clock?b->clock(b->user,serial,running):-1;
}
static inline void am_arrange_transport_play(const struct am_arrange_transport_backend*b,int64_t from){if(b&&b->play)b->play(b->user,from);}
static inline void am_arrange_transport_stop(const struct am_arrange_transport_backend*b,int signal){if(b&&b->stop)b->stop(b->user,signal);}
/* Map one backend-local clock to the accepted song window. Reject missing or
 * overflowing positions rather than publishing a different sequence's cursor. */
static inline int am_arrange_transport_position(int64_t raw,int64_t from,int64_t to,int64_t end,struct am_arrange_transport_view*out){
 if(!out||raw<0||from<0||to<0||end<0||(to&&to<=from))return 0;
 out->from=from;out->to=to;out->looping=to>from;
 if(out->looping){out->duration=to-from;out->progress=raw%out->duration;out->position=from+out->progress;return 1;}
 if(raw>INT64_MAX-from)return 0;
 out->position=from+raw;out->duration=end;out->progress=out->position>end?end:out->position;return 1;
}
#ifdef __cplusplus
extern "C" {
#endif
int song_ui_arrange_transport_read(struct am_arrange_transport_view*); /* UI only; 0 while stopped/unready. */
#ifdef __cplusplus
}
#endif
#endif
