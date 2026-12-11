#ifndef AM_ARRANGE_RECORD_PREROLL_H
#define AM_ARRANGE_RECORD_PREROLL_H
#include <stdint.h>
#include <math.h>
/* Music owner only. Count musical beats with PCM frames, never a UI timer.
 * Playback starts at the first whole buffer after the final count-in sample.
 * This rounds once by less than one buffer; the song clock itself starts at 0. */
struct am_arrange_record_preroll {
 uint64_t elapsed,end;
 long double beat_frames;
 unsigned beats,per_bar,ticks;
};
static inline int am_arrange_record_preroll_begin(struct am_arrange_record_preroll*p,
 unsigned beats,unsigned ticks,unsigned per_bar,double bpm,unsigned rate){
 p->elapsed=p->end=0;p->beat_frames=0;p->beats=p->per_bar=p->ticks=0;
 if(!beats)return 1;
 if(beats>64||!per_bar||per_bar>32||!ticks||ticks>3840||!rate||
    !isfinite(bpm)||bpm<20||bpm>999)return 0;
 p->beat_frames=(long double)rate*60*ticks/(bpm*960.L);
 p->end=(uint64_t)ceill(beats*p->beat_frames-1e-9L);
 p->beats=beats;p->per_bar=per_bar;p->ticks=ticks;return 1;
}
static inline unsigned am_arrange_record_preroll_left(const struct am_arrange_record_preroll*p){
 if(p->elapsed>=p->end)return 0;
 return (unsigned)ceill(p->beats-p->elapsed/p->beat_frames-1e-9L);
}
typedef void (*am_arrange_record_preroll_click)(void*,unsigned,unsigned);
/* 1 consumes a count-in buffer; 0 admits this buffer to song playback. */
static inline int am_arrange_record_preroll_process(struct am_arrange_record_preroll*p,
 unsigned frames,am_arrange_record_preroll_click click,void*user){
 if(p->elapsed>=p->end||!frames)return 0;
 for(unsigned i=0;i<p->beats;++i){
  uint64_t at=(uint64_t)ceill(i*p->beat_frames-1e-9L);
  if(at>=p->elapsed&&at-p->elapsed<frames&&click)click(user,(unsigned)(at-p->elapsed),i%p->per_bar==0);
 }
 p->elapsed+=frames;return 1;
}
#endif
