#ifndef AM_PERFORMANCE_REPEAT_H
#define AM_PERFORMANCE_REPEAT_H
#include <stdint.h>
#include <string.h>
/* UI-owned value scheduler, one bounded pulse per held key per call. Physical
 * key ownership stays separate from the short repeated note gates. */
struct am_performance_repeat {unsigned held,sounding,enabled,rate,fresh;int64_t last,slot,birth[16],off[16];};
static inline void am_performance_repeat_reset(struct am_performance_repeat*s){memset(s,0,sizeof *s);s->last=s->slot=-1;for(unsigned i=0;i<16;++i)s->off[i]=-1;}
static inline void am_performance_repeat_key(struct am_performance_repeat*s,unsigned key,int down,int64_t tick){if(key>=16)return;unsigned bit=1u<<key;if(down){s->held|=bit;s->sounding|=bit;s->fresh|=bit;s->birth[key]=tick;s->off[key]=s->enabled?tick+(int64_t)s->rate/2:-1;}else{s->held&=~bit;s->sounding&=~bit;s->fresh&=~bit;s->off[key]=-1;}}
typedef int (*am_repeat_emit)(void*,unsigned,int,int64_t);
struct am_repeat_event {unsigned key;int down;int64_t tick;};
static inline int am_performance_repeat_step(struct am_performance_repeat*s,int enabled,unsigned rate,int64_t tick,am_repeat_emit emit,void*user){
 if(!emit||tick<0||!rate)return 0;
 struct am_performance_repeat next=*s;struct am_repeat_event events[48];unsigned n=0;
#define AM_REPEAT_ADD(k,d,t) do {events[n++]=(struct am_repeat_event){k,d,t};}while(0)
 if(!enabled){if(s->enabled)for(unsigned k=0;k<16;++k)if((s->held&(1u<<k))&&!(s->sounding&(1u<<k))){AM_REPEAT_ADD(k,1,tick);next.sounding|=1u<<k;}next.enabled=0;next.last=tick;next.slot=-1;}
 else if(!s->enabled||rate!=s->rate||tick<s->last){int rewind=s->enabled&&tick<s->last;next.enabled=1;next.rate=rate;next.slot=tick/rate;next.last=tick;
  for(unsigned k=0;k<16;++k)if(s->held&(1u<<k)){if(rewind&&!(s->fresh&(1u<<k))){if(s->sounding&(1u<<k))AM_REPEAT_ADD(k,0,tick);AM_REPEAT_ADD(k,1,tick);next.sounding|=1u<<k;next.birth[k]=tick;}next.off[k]=tick+rate/2;}}
 else{int64_t slot=tick/rate,boundary=slot*rate;int pulse=slot!=s->slot;next.slot=slot;next.last=tick;
  for(unsigned k=0;k<16;++k){unsigned bit=1u<<k;if(!(s->held&bit))continue;
   if(pulse&&s->birth[k]<=boundary){if(next.sounding&bit){int64_t off=next.off[k]>=0&&next.off[k]<boundary?next.off[k]:boundary;AM_REPEAT_ADD(k,0,off);}AM_REPEAT_ADD(k,1,boundary);next.sounding|=bit;next.off[k]=boundary+rate/2;}
   if((next.sounding&bit)&&next.off[k]>=0&&tick>=next.off[k]){AM_REPEAT_ADD(k,0,next.off[k]);next.sounding&=~bit;next.off[k]=-1;}
  }}
#undef AM_REPEAT_ADD
 /* Chronological order across keys; all releases precede attacks at a boundary. */
 for(unsigned i=1;i<n;++i){struct am_repeat_event e=events[i];unsigned j=i;while(j&&(events[j-1].tick>e.tick||(events[j-1].tick==e.tick&&events[j-1].down>e.down))){events[j]=events[j-1];--j;}events[j]=e;}
 for(unsigned i=0;i<n;++i)if(!emit(user,events[i].key,events[i].down,events[i].tick))return 0;
 next.fresh=0;*s=next;return 1;
}
#endif
