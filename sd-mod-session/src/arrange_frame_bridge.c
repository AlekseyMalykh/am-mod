#include "arrange_frame_bridge.h"
#include <string.h>
#include <limits.h>
#if ATOMIC_INT_LOCK_FREE != 2 || ATOMIC_LONG_LOCK_FREE != 2 || ATOMIC_LLONG_LOCK_FREE != 2
#error Frame bridge requires lock-free integer atomics
#endif
_Static_assert(sizeof(double)==sizeof(uint64_t),"64-bit double required");
void am_frame_bridge_init(struct am_frame_bridge*b){
 memset(b,0,sizeof *b);
#define INIT(x) atomic_init(&b->x,0)
 INIT(head);INIT(tail);INIT(generation);INIT(epoch);INIT(serial);INIT(acknowledged);INIT(position_bits);
 INIT(running);INIT(fault);INIT(accepted);INIT(valid);
#undef INIT
}
uint64_t am_frame_bridge_submit(struct am_frame_bridge*b,const struct am_frame_command*c){
 if(!b||!c||!c->epoch||c->kind<AM_FRAME_CMD_START||c->kind>AM_FRAME_CMD_STOP||b->submitted==UINT64_MAX)return 0;
 unsigned h=atomic_load_explicit(&b->head,memory_order_relaxed);
 unsigned t=atomic_load_explicit(&b->tail,memory_order_acquire);
 if(h-t>=AM_FRAME_BRIDGE_CAP-(c->kind!=AM_FRAME_CMD_STOP))return 0;
 uint64_t ticket=++b->submitted;
 b->queue[h%AM_FRAME_BRIDGE_CAP]=(struct am_frame_packet){*c,ticket};
 atomic_store_explicit(&b->head,h+1,memory_order_release);
 return ticket;
}
static void publish(struct am_frame_bridge*b){
 uint64_t bits;memcpy(&bits,&b->audio.position,sizeof bits);
 /* Sequentially consistent atomic fields + generation bracket; single writer. */
 atomic_fetch_add(&b->generation,1);
 atomic_store(&b->epoch,b->audio.epoch);atomic_store(&b->serial,b->audio.serial);
 atomic_store(&b->acknowledged,b->audio.acknowledged);atomic_store(&b->position_bits,bits);
 atomic_store(&b->running,b->audio.running);atomic_store(&b->fault,b->audio.fault);
 atomic_store(&b->accepted,b->audio.accepted);atomic_store(&b->valid,b->audio.valid);
 atomic_fetch_add(&b->generation,1);
}
int am_frame_bridge_read(const struct am_frame_bridge*b,struct am_frame_snapshot*out){
 if(!b||!out)return 0;
 for(unsigned attempt=0;attempt<4;++attempt){
  uint64_t g=atomic_load(&b->generation);if(g&1)continue;
  struct am_frame_snapshot s={0};uint64_t bits;
  s.epoch=atomic_load(&b->epoch);s.serial=atomic_load(&b->serial);
  s.acknowledged=atomic_load(&b->acknowledged);bits=atomic_load(&b->position_bits);
  memcpy(&s.position,&bits,sizeof bits);
  s.running=atomic_load(&b->running);s.fault=atomic_load(&b->fault);
  s.accepted=atomic_load(&b->accepted);s.valid=atomic_load(&b->valid);
  if(g==atomic_load(&b->generation)){*out=s;return 1;}
 }
 return 0;
}
static void invalidate(struct am_frame_bridge*b,unsigned fault){
 am_arrange_frame_stop(&b->core);b->core.plan.epoch=0;
 b->audio.valid=0;b->audio.position=0;b->audio.fault=fault;
}
int am_frame_bridge_process(struct am_frame_bridge*b,uint64_t epoch,unsigned rate,unsigned frames,struct am_arrange_frame_span*out){
 if(!b||!out)return 0;
 memset(out,0,sizeof *out);
 unsigned context=epoch&&rate>=8000&&rate<=192000&&frames&&frames<=8192;
 if(b->audio.epoch!=epoch||b->rate!=rate||!context){
  unsigned fault=!context?AM_FRAME_ARGUMENT:b->audio.epoch!=epoch?AM_FRAME_EPOCH:AM_FRAME_RATE;
  if(b->audio.valid||!context)invalidate(b,fault);
  b->audio.epoch=epoch;b->rate=rate;
 }
 unsigned t=atomic_load_explicit(&b->tail,memory_order_relaxed);
 unsigned h=atomic_load_explicit(&b->head,memory_order_acquire);
 /* Fixed initial head bounds work per buffer, even if producer refills. */
 while(t!=h){
  struct am_frame_packet p=b->queue[t%AM_FRAME_BRIDGE_CAP];
  atomic_store_explicit(&b->tail,++t,memory_order_release);
  const struct am_frame_command*c=&p.command;int ok=0;
  if(context&&c->epoch==epoch){
   if(c->kind==AM_FRAME_CMD_START&&c->plan.epoch==epoch&&c->plan.rate==rate){
    ok=am_arrange_frame_start(&b->core,&c->plan,c->at);
    if(ok){b->audio.valid=1;b->audio.position=(double)((c->plan.looping&&c->at==c->plan.to)?c->plan.from:c->at);}
   }else if(c->kind==AM_FRAME_CMD_STOP){am_arrange_frame_stop(&b->core);ok=1;}
   else if(b->audio.valid&&c->kind==AM_FRAME_CMD_SEEK){
    ok=am_arrange_frame_seek(&b->core,c->at);
    if(ok)b->audio.position=(double)((b->core.plan.looping&&c->at==b->core.plan.to)?b->core.plan.from:c->at);
   }else if(b->audio.valid&&c->kind==AM_FRAME_CMD_TEMPO)ok=am_arrange_frame_tempo(&b->core,c->bpm);
  }
  b->audio.acknowledged=p.ticket;b->audio.accepted=(unsigned)ok;
  if(ok&&b->audio.valid)b->audio.fault=b->core.fault;
 }
 int result=0;
 if(context&&b->audio.valid&&b->core.running){
  result=am_arrange_frame_advance(&b->core,epoch,rate,frames,out);
  if(result)b->audio.position=out->next_position;
  else if(b->core.fault)invalidate(b,b->core.fault);
 }
 b->audio.running=b->core.running;b->audio.serial=b->core.serial;
 publish(b);return result;
}
