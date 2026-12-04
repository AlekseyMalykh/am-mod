#include "src/arrange_transport.h"
#include <assert.h>
#include <stdio.h>
struct fake {unsigned flags,plays,stops;int64_t tick,start;int signal;};
static unsigned state(void*p){return ((struct fake*)p)->flags;}
static int64_t clock_read(void*p,uint64_t*s,unsigned*r){struct fake*f=p;if(s)*s=7;if(r)*r=f->flags&AM_ARRANGE_RUNNING;return f->tick;}
static void play(void*p,int64_t from){struct fake*f=p;++f->plays;f->start=from;}
static void stop(void*p,int signal){struct fake*f=p;++f->stops;f->signal=signal;}
int main(void){
 struct fake f={0};struct am_arrange_transport_backend b={99,state,clock_read,play,stop,&f};
 am_arrange_transport_play(&b,3840);assert(f.plays==1&&f.start==3840&&!am_arrange_transport_state(&b)); /* asynchronous acknowledgement */
 f.flags=AM_ARRANGE_RUNNING|AM_ARRANGE_CLOCK_VALID;f.tick=8640;uint64_t serial=0;unsigned running=0;
 int64_t raw=am_arrange_transport_clock(&b,&serial,&running);assert(raw==8640&&running&&serial==7);
 struct am_arrange_transport_view v={0};assert(am_arrange_transport_position(raw,3840,11520,20000,&v));assert(v.position==4800&&v.progress==960&&v.duration==7680);
 assert(am_arrange_transport_position(7680,3840,11520,20000,&v)&&v.position==3840&&v.progress==0);
 assert(am_arrange_transport_position(960,3840,0,20000,&v)&&v.position==4800&&v.progress==4800&&v.duration==20000);
 assert(am_arrange_transport_position(20000,3840,0,20000,&v)&&v.progress==20000);
 assert(!am_arrange_transport_position(-1,3840,11520,20000,&v));assert(!am_arrange_transport_position(0,3840,3000,20000,&v));assert(!am_arrange_transport_position(INT64_MAX,1,0,20000,&v));
 am_arrange_transport_stop(&b,1);assert(f.stops==1&&f.signal==1);
 serial=running=99;assert(am_arrange_transport_clock(NULL,&serial,&running)==-1&&!serial&&!running);assert(!am_arrange_transport_state(NULL));am_arrange_transport_play(NULL,0);am_arrange_transport_stop(NULL,1);
 puts("PASS Arrange transport contract: alternative backend without Sequence/Song, async Play acknowledgement, exact loop wrap and song cursor, linear progress clamp, missing clock and overflow refusal");
}
