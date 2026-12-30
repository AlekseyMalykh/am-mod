#ifndef AM_ARRANGE_MIDI_TAKE_H
#define AM_ARRANGE_MIDI_TAKE_H
#include "step_native.h"
#include <string.h>
#define AM_ARRANGE_MIDI_CAPACITY 8192u
#define AM_ARRANGE_MIDI_KEYS 32u /* physical pads 0-15, external MIDI 16-31 */
/* UI-owner values only. Monitoring remains in the existing Synth input worker. */
struct am_arrange_midi_take {
 unsigned active,fault,count,held[AM_ARRANGE_MIDI_KEYS];uint64_t epoch;int64_t from,last,grid;
 struct step_event events[AM_ARRANGE_MIDI_CAPACITY];
};
static inline void am_arrange_midi_begin(struct am_arrange_midi_take*t,int64_t from,uint64_t epoch){
 memset(t,0,sizeof *t);t->from=t->last=from;t->epoch=epoch;t->active=1;
}
/* Absolute song grid, bounded to this take's start and the song's last tick.
 * Only the onset moves; recorded gate, velocity and native choices survive. */
static inline int64_t am_arrange_midi_onset(const struct am_arrange_midi_take*t,unsigned index,int64_t limit){
 int64_t at=t->from+t->events[index].time;
 if(t->grid>0){int64_t q=at/t->grid+(at%t->grid>=t->grid/2);at=q*t->grid;
  if(at>=limit)at=(limit-1)/t->grid*t->grid;
  if(at<t->from)at=t->from;}
 return at;
}
static inline void am_arrange_midi_quantize(struct am_arrange_midi_take*t,int64_t limit){
 if(!t->grid||limit<=t->from)return;
 for(unsigned i=0;i<t->count;++i){int64_t at=am_arrange_midi_onset(t,i,limit);t->events[i].time=at-t->from;
  if(at>=t->last)t->last=at+1;}
}
static inline void am_arrange_midi_close_key(struct am_arrange_midi_take*t,unsigned key,int64_t tick){
 if(!t->held[key])return;
 struct step_event*e=t->events+t->held[key]-1;int64_t duration=tick-t->from-e->time;
 if(duration<1)duration=1;
 memcpy(e->data+24,&duration,sizeof duration);t->held[key]=0;
}
static inline int am_arrange_midi_input(struct am_arrange_midi_take*t,unsigned key,const struct step_event*on,int64_t tick){
 if(!t->active||key>=AM_ARRANGE_MIDI_KEYS)return 0;
 if(tick<t->last||tick<t->from){t->fault=1;return 0;}
 t->last=tick;am_arrange_midi_close_key(t,key,tick);
 if(!on)return 1;
 if(t->count==AM_ARRANGE_MIDI_CAPACITY||(on->type&0xffu)!=3u){t->fault=1;return 0;}
 unsigned index=t->count++;t->events[index]=*on;t->events[index].time=tick-t->from;
 int64_t duration=1;memcpy(t->events[index].data+24,&duration,sizeof duration);t->held[key]=index+1;return 1;
}
static inline void am_arrange_midi_finish(struct am_arrange_midi_take*t,int64_t tick){
 if(!t->active)return;
 if(tick<t->last)tick=t->last;
 for(unsigned key=0;key<AM_ARRANGE_MIDI_KEYS;++key)am_arrange_midi_close_key(t,key,tick);
 t->last=tick;t->active=0;
}
#endif
