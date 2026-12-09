#include "arrange_frame_shadow.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>

/* Static zero initialization, before either owner starts; never reset live. */
static struct am_frame_bridge bridge;
static _Atomic unsigned rate_hint,disabled;
static uint64_t audio_scope,audio_binding; /* audio owner only */
static uint64_t ticket,session_epoch,last_log,logged_ack; /* UI owner only */
static int64_t session_from,session_to;
static double session_bpm;
static unsigned session,session_looping;

int am_arrange_shadow_read(struct am_frame_snapshot*out){return am_frame_bridge_read(&bridge,out);}

void am_arrange_shadow_audio(uint64_t scope,uint64_t previous_scope,uint64_t epoch,
                             uint64_t binding,double rate,unsigned frames){
 if(!scope||previous_scope||scope==audio_scope)return;
 audio_scope=scope;
 unsigned r=rate>=8000&&rate<=192000&&rate==(unsigned)rate?(unsigned)rate:0;
 struct am_arrange_frame_span span;
 /* Refuse queued commands from an obsolete binding. A later UI Play may
  * start a new session; never silently restart an invalidated current one. */
 if(!binding||(audio_binding&&audio_binding!=binding)||atomic_load_explicit(&disabled,memory_order_acquire)){
  audio_binding=binding;
  atomic_store_explicit(&rate_hint,0,memory_order_release);
  am_frame_bridge_process(&bridge,0,0,frames,&span);return;
 }
 audio_binding=binding;
 if(!epoch||!frames||frames>8192)r=0;
 /* No need to publish an unchanged idle state on every hardware buffer. */
 if(bridge.audio.running||bridge.audio.epoch!=epoch||bridge.rate!=r||
    atomic_load_explicit(&bridge.head,memory_order_acquire)!=atomic_load_explicit(&bridge.tail,memory_order_relaxed))
  am_frame_bridge_process(&bridge,epoch,r,frames,&span);
 atomic_store_explicit(&rate_hint,r,memory_order_release);
}

void am_arrange_shadow_stop(void){
 if(!session)return;
 struct am_frame_command c={.kind=AM_FRAME_CMD_STOP,.epoch=session_epoch};
 uint64_t t=am_frame_bridge_submit(&bridge,&c);
 /* At most one ordinary command is outstanding; Stop has reserved capacity.
  * Fail closed even if the command counter is exhausted. */
 if(t)ticket=t;else atomic_store_explicit(&disabled,1,memory_order_release);
 struct am_frame_snapshot s={0};int have=am_arrange_shadow_read(&s);
 fprintf(stderr,"SHADOW_TRANSPORT stop ticket=%" PRIu64 " queued=%d snapshot=%d pos=%.3f\n",ticket,t!=0,have,s.position);
 session=0;
}

void am_arrange_shadow_ui(uint64_t epoch,int64_t from,int64_t to,int64_t requested,
                          int64_t native_at,double bpm,unsigned looping,uint64_t now){
 if(!epoch||from<0||to<=from||to>(INT64_C(1)<<40)||native_at<from||native_at>=to||
    !isfinite(bpm)||bpm<20||bpm>999||looping>1)return;
 if(atomic_load_explicit(&disabled,memory_order_acquire))return;
 if(session&&(session_epoch!=epoch||session_from!=from||session_to!=to||session_looping!=looping)){
  am_arrange_shadow_stop();return;
 }
 struct am_frame_snapshot s;
 if(!am_arrange_shadow_read(&s))return;
 unsigned rate=atomic_load_explicit(&rate_hint,memory_order_acquire);
 if(!session){
  if(!rate||s.acknowledged!=ticket)return;
  struct am_frame_command c={.kind=AM_FRAME_CMD_START,.epoch=epoch,
   .plan={epoch,from,to,bpm,rate,looping},.at=native_at};
  uint64_t t=am_frame_bridge_submit(&bridge,&c);if(!t)return;
  ticket=t;session=1;session_epoch=epoch;session_from=from;session_to=to;
  session_looping=looping;session_bpm=bpm;last_log=now;logged_ack=s.acknowledged;
  /* Anchor once on confirmed native playback, not on the asynchronous Play
   * request. Thereafter position is advanced solely by output audio frames. */
  fprintf(stderr,"SHADOW_TRANSPORT start ticket=%" PRIu64 " epoch=%" PRIu64 " from=%" PRId64 " to=%" PRId64 " requested=%" PRId64 " anchor=%" PRId64 " bpm=%.6f rate=%u loop=%u\n",
   ticket,epoch,from,to,requested,native_at,bpm,rate,looping);
  return;
 }
 if(s.acknowledged!=logged_ack||now-last_log>=1000){
  unsigned comparable=s.valid&&s.epoch==epoch&&s.acknowledged==ticket;
  double delta=comparable?s.position-(double)native_at:0,length=(double)(to-from);
  if(comparable&&looping){if(delta>length/2)delta-=length;else if(delta< -length/2)delta+=length;}
  fprintf(stderr,"SHADOW_TRANSPORT compare ticket=%" PRIu64 " ack=%" PRIu64 " epoch=%" PRIu64 " native=%" PRId64 " shadow=%.3f delta=%.3f comparable=%u running=%u valid=%u accepted=%u fault=%u rate=%u\n",
   ticket,s.acknowledged,s.epoch,native_at,s.position,delta,comparable,s.running,s.valid,s.accepted,s.fault,rate);
  last_log=now;logged_ack=s.acknowledged;
 }
 if(s.acknowledged==ticket&&s.accepted&&s.valid&&s.running&&s.epoch==epoch&&bpm!=session_bpm){
  struct am_frame_command c={.kind=AM_FRAME_CMD_TEMPO,.epoch=epoch,.bpm=bpm};
  uint64_t t=am_frame_bridge_submit(&bridge,&c);if(t){ticket=t;session_bpm=bpm;}
 }
}
