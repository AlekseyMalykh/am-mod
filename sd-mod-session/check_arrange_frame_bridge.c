#include "arrange_frame_bridge.h"
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
static struct am_frame_bridge b;
static struct am_frame_command cmd(unsigned k,uint64_t epoch){return (struct am_frame_command){.kind=k,.epoch=epoch};}
static struct am_frame_snapshot read_state(void){struct am_frame_snapshot s;assert(am_frame_bridge_read(&b,&s));return s;}
static void basic(void){
 am_frame_bridge_init(&b);struct am_arrange_frame_span span;struct am_frame_command c=cmd(AM_FRAME_CMD_START,1);
 c.plan=(struct am_arrange_frame_plan){1,600000,608640,128,48000,1};c.at=601200;
 uint64_t ticket=am_frame_bridge_submit(&b,&c);assert(ticket==1&&!read_state().running);
 assert(am_frame_bridge_process(&b,1,48000,128,&span));assert(span.position==601200);
 struct am_frame_snapshot s=read_state();assert(s.running&&s.valid&&s.accepted&&s.acknowledged==ticket&&s.position==span.next_position);
 uint64_t wraps=0;for(unsigned i=0;wraps<64;++i){assert(i<200000);assert(am_frame_bridge_process(&b,1,48000,8192,&span));wraps+=span.wraps;assert(span.position>=600000&&span.position<608640);}
 c=cmd(AM_FRAME_CMD_SEEK,1);c.at=603000;assert(am_frame_bridge_submit(&b,&c));
 c=cmd(AM_FRAME_CMD_TEMPO,1);c.bpm=120;assert(am_frame_bridge_submit(&b,&c));assert(am_frame_bridge_process(&b,1,48000,128,&span));assert(span.position==603000&&fabs(span.step-0.04)<1e-12);
 c=cmd(AM_FRAME_CMD_STOP,1);assert(am_frame_bridge_submit(&b,&c));assert(!am_frame_bridge_process(&b,1,48000,128,&span));assert(!read_state().running);
 c=cmd(AM_FRAME_CMD_START,1);c.plan=(struct am_arrange_frame_plan){1,600000,600001,120,48000,0};c.at=600000;assert(am_frame_bridge_submit(&b,&c));assert(am_frame_bridge_process(&b,1,48000,128,&span)&&span.frames==25&&span.ended);assert(!read_state().running&&read_state().position==600001);
 assert(am_frame_bridge_submit(&b,&c));assert(!am_frame_bridge_process(&b,2,48000,128,&span));s=read_state();assert(!s.running&&!s.valid&&!s.accepted&&s.epoch==2);
 c.epoch=2;c.plan.epoch=2;c.plan.looping=1;assert(am_frame_bridge_submit(&b,&c));assert(am_frame_bridge_process(&b,2,48000,128,&span));assert(!am_frame_bridge_process(&b,2,44100,128,&span));assert(!read_state().valid&&read_state().fault==AM_FRAME_RATE);
 c=cmd(AM_FRAME_CMD_TEMPO,2);c.bpm=130;for(unsigned i=0;i<31;++i)assert(am_frame_bridge_submit(&b,&c));assert(!am_frame_bridge_submit(&b,&c));c=cmd(AM_FRAME_CMD_STOP,2);ticket=am_frame_bridge_submit(&b,&c);assert(ticket&&!am_frame_bridge_submit(&b,&c));assert(!am_frame_bridge_process(&b,2,44100,128,&span));assert(read_state().acknowledged==ticket&&read_state().accepted);
 /* Index wrap, unsigned subtraction remains valid. */
 atomic_store(&b.head,~0u-2);atomic_store(&b.tail,~0u-2);for(unsigned i=0;i<6;++i)assert(am_frame_bridge_submit(&b,&c));assert(!am_frame_bridge_process(&b,2,44100,128,&span));assert(atomic_load(&b.head)==atomic_load(&b.tail));
}
#define N 100000u
static void*audio_thread(void*unused){(void)unused;struct am_arrange_frame_span span;while(b.audio.acknowledged<N){am_frame_bridge_process(&b,7,48000,128,&span);sched_yield();}return NULL;}
static void threaded(void){
 am_frame_bridge_init(&b);pthread_t thread;assert(!pthread_create(&thread,NULL,audio_thread,NULL));
 for(unsigned i=1;i<=N;++i){struct am_frame_command c=cmd(AM_FRAME_CMD_START,7);c.plan=(struct am_arrange_frame_plan){7,(int64_t)i*1000,(int64_t)i*1000+100,120,48000,1};c.at=c.plan.from;while(!am_frame_bridge_submit(&b,&c))sched_yield();
 struct am_frame_snapshot s;if(am_frame_bridge_read(&b,&s)&&s.valid){assert(s.epoch==7&&s.accepted&&s.acknowledged<=i&&s.running);double p=s.acknowledged*1000.;assert(s.position>=p&&s.position<p+100);}}
 assert(!pthread_join(thread,NULL));struct am_frame_snapshot s=read_state();assert(s.acknowledged==N&&s.accepted&&s.running);
}
int main(void){basic();threaded();puts("PASS frame bridge: long positions, 64 wraps, seek/tempo/Stop, exact final prefix, stale epoch/rate, full queue, index wrap, concurrent SPSC/snapshot");}
