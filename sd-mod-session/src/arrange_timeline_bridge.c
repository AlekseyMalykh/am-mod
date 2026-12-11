#include "arrange_timeline_bridge.h"
#include <string.h>
#include <math.h>

void am_timeline_bridge_init(struct am_timeline_bridge*b){memset(b,0,sizeof *b);}
static uint64_t submit(struct am_timeline_bridge*b,struct am_timeline_command*c){
 unsigned head=atomic_load_explicit(&b->head,memory_order_relaxed);
 unsigned tail=atomic_load_explicit(&b->tail,memory_order_acquire);
 unsigned used=head-tail,limit=c->kind==AM_TIMELINE_STOP?AM_TIMELINE_QUEUE:AM_TIMELINE_QUEUE-1;
 if(!c->epoch||used>=limit||b->submitted==UINT64_MAX)return 0;
 c->ticket=++b->submitted;b->queue[head%AM_TIMELINE_QUEUE]=*c;
 atomic_store_explicit(&b->head,head+1,memory_order_release);return c->ticket;
}
uint64_t am_timeline_bridge_start(struct am_timeline_bridge*b,uint64_t epoch,
 int64_t from,int64_t to,int64_t at,unsigned rate,unsigned looping,
 const struct am_arrange_tempo_point*p,unsigned count){
 if(!b||!epoch||from<0||to<=from||to>(INT64_C(1)<<40)||at<from||at>to||
    rate<8000||rate>192000||looping>1||!count||count>AM_TIMELINE_POINTS)return 0;
 struct am_timeline_command c={.kind=AM_TIMELINE_START,.epoch=epoch,
  .from=from,.to=to,.at=at,.rate=rate,.looping=looping,.count=count};
 struct am_arrange_tempo_prepared tempo;
 if(!am_arrange_tempo_prepare(p,count,c.segments,AM_TIMELINE_POINTS,&tempo))return 0;
 struct am_arrange_timeline_plan plan={epoch,from,to,rate,looping,tempo};
 struct am_arrange_timeline_transport candidate;
 if(!am_arrange_timeline_start(&candidate,&plan,at))return 0;
 return submit(b,&c);
}
uint64_t am_timeline_bridge_seek(struct am_timeline_bridge*b,uint64_t epoch,int64_t at){
 if(!b||!epoch||at<0)return 0;
 struct am_timeline_command c={.kind=AM_TIMELINE_SEEK,.epoch=epoch,.at=at};return submit(b,&c);
}
uint64_t am_timeline_bridge_stop(struct am_timeline_bridge*b,uint64_t epoch){
 if(!b||!epoch)return 0;
 struct am_timeline_command c={.kind=AM_TIMELINE_STOP,.epoch=epoch};return submit(b,&c);
}
static void publish(struct am_timeline_bridge*b){
 struct am_timeline_snapshot*s=&b->audio;uint64_t position,bpm;
 memcpy(&position,&s->position,8);memcpy(&bpm,&s->bpm,8);
 atomic_fetch_add_explicit(&b->generation,1,memory_order_acq_rel);
#define PUT(f) atomic_store_explicit(&b->f,s->f,memory_order_relaxed)
 PUT(epoch);PUT(serial);PUT(acknowledged);PUT(frame);PUT(wraps);
 PUT(running);PUT(valid);PUT(accepted);PUT(fault);
#undef PUT
 atomic_store_explicit(&b->position_bits,position,memory_order_relaxed);
 atomic_store_explicit(&b->bpm_bits,bpm,memory_order_relaxed);
 atomic_fetch_add_explicit(&b->generation,1,memory_order_release);
}
int am_timeline_bridge_process(struct am_timeline_bridge*b,uint64_t epoch,
 unsigned rate,unsigned frames,struct am_arrange_timeline_span*out){
 if(!b||!out)return 0;
 memset(out,0,sizeof *out);
 unsigned tail=atomic_load_explicit(&b->tail,memory_order_relaxed);
 unsigned head=atomic_load_explicit(&b->head,memory_order_acquire);
 for(unsigned budget=0;tail!=head&&budget<AM_TIMELINE_QUEUE;++budget,++tail){
  const struct am_timeline_command*c=b->queue+tail%AM_TIMELINE_QUEUE;
  unsigned accepted=0;
  if(c->epoch==epoch&&epoch&&rate>=8000&&rate<=192000&&frames&&frames<=8192){
   if(c->kind==AM_TIMELINE_START&&c->rate==rate){
    /* Stop retires consumers before this new plan is admitted by the caller.
     * The clock itself owns both its map and transport storage. */
    memcpy(b->segments,c->segments,c->count*sizeof *c->segments);
    struct am_arrange_timeline_plan p={c->epoch,c->from,c->to,c->rate,c->looping,{b->segments,c->count}};
    accepted=am_arrange_timeline_start(&b->core,&p,c->at);
    if(accepted){b->audio.epoch=epoch;b->audio.wraps=0;b->audio.position=(double)(c->at==c->to&&c->looping?c->from:c->at);}
   }else if(c->epoch==b->core.plan.epoch){
    if(c->kind==AM_TIMELINE_STOP){am_arrange_timeline_stop(&b->core);accepted=1;}
    else if(c->kind==AM_TIMELINE_SEEK){accepted=am_arrange_timeline_seek(&b->core,c->at);if(accepted)b->audio.position=(double)(c->at==b->core.plan.to&&b->core.plan.looping?b->core.plan.from:c->at);}
   }
  }
  b->audio.acknowledged=c->ticket;b->audio.accepted=accepted;
  if(accepted)++b->audio.serial;
 }
 atomic_store_explicit(&b->tail,tail,memory_order_release);
 int valid=epoch&&epoch==b->core.plan.epoch&&rate==b->core.plan.rate&&frames&&frames<=8192;
 int result=0;
 if(!valid){am_arrange_timeline_stop(&b->core);b->audio.fault=b->audio.epoch!=0;}
 else {
  result=am_arrange_timeline_advance(&b->core,epoch,rate,frames,out);
  b->audio.fault=b->core.fault;
  if(result){b->audio.position=(double)out->next_tick;b->audio.bpm=(double)out->next_bpm;b->audio.wraps+=out->wraps;}
 }
 b->audio.valid=valid;b->audio.running=b->core.running;b->audio.frame=b->core.frames;
 publish(b);return result;
}
int am_timeline_bridge_read(const struct am_timeline_bridge*b,struct am_timeline_snapshot*out){
 if(!b||!out)return 0;
 for(unsigned retry=0;retry<3;++retry){
  uint64_t v=atomic_load_explicit(&b->generation,memory_order_acquire);if(v&1u)continue;
  struct am_timeline_snapshot s;
#define GET(f) s.f=atomic_load_explicit(&b->f,memory_order_relaxed)
  GET(epoch);GET(serial);GET(acknowledged);GET(frame);GET(wraps);
  GET(running);GET(valid);GET(accepted);GET(fault);
#undef GET
  uint64_t position=atomic_load_explicit(&b->position_bits,memory_order_relaxed),bpm=atomic_load_explicit(&b->bpm_bits,memory_order_relaxed);
  memcpy(&s.position,&position,8);memcpy(&s.bpm,&bpm,8);
  atomic_thread_fence(memory_order_acquire);
  if(v!=atomic_load_explicit(&b->generation,memory_order_relaxed))continue;
  *out=s;return 1;
 }
 return 0;
}
