#include "arrange_independent.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
struct pos{char pad[0x130];int64_t tick;};
struct seq{char pad[0x480];int index;};
struct player{char pad[0xc0];struct seq*seq;};
struct engine{char pad[0x448];struct player*player;char pad2[0x790-0x448-8];struct pos*pos;};
static struct pos P;static struct seq S;static struct player PL;static struct engine E;
static int64_t step;            /* ticks per engine call */
static int outside;             /* device: position moves between calls */
static int64_t span_native=3840;/* native loop */
static int64_t got_tick[64],got_time[64];static int got;
static void *track_seen;
static void fake_entry(void*engine,int64_t when,const void*ev,void*track,unsigned a,unsigned src,unsigned one){
 const struct step_event*e=ev;assert(engine==&E&&a==0&&src==0x7ffffff7u&&one==1&&e->time==0);
 track_seen=track;got_time[got]=when;got_tick[got]=(int64_t)e->data[0];++got;}
static void fake_original(void*engine,unsigned a,int64_t limit,void*c){(void)engine;(void)a;(void)limit;(void)c;
 if(!outside){P.tick+=step;if(P.tick>=span_native)P.tick-=span_native;}}
static void move(void){P.tick+=step;if(P.tick>=span_native)P.tick-=span_native;}
int main(void){
 E.pos=&P;E.player=&PL;PL.seq=&S;S.index=127;
 uintptr_t track_obj[4]={0x1234};
 uintptr_t image=(uintptr_t)fake_entry-0x211aa30u;
 am_arrange_independent_original=fake_original;
 struct step_event ev[4];memset(ev,0,sizeof ev);
 int64_t ticks[4]={0,960,1920,3839};
 for(int i=0;i<4;++i){ev[i].time=ticks[i];ev[i].type=3;ev[i].data[0]=(unsigned char)(i+1);}
 /* stopped at old position 2898, then locate to 0 (seq switch), then play */
 P.tick=2898;step=0;
 assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,1));
 int64_t t=100000;am_arrange_independent_tick(&E,0,t,0);assert(got==0);
 P.tick=0;am_arrange_independent_tick(&E,0,t+=256,0);assert(got==0); /* locate back: nothing */
 step=480;                                   /* 480 ticks per 256 frames */
 for(int k=0;k<8;++k)am_arrange_independent_tick(&E,0,t+=256,0);
 /* one full loop: notes 1..4 once, note 1 at loop start, note4 just before wrap */
 printf("got=%d:",got);for(int i=0;i<got;++i)printf(" n%lld@%lld",(long long)got_tick[i],(long long)got_time[i]);printf("\n");
 assert(got==4&&got_tick[0]==1&&got_tick[1]==2&&got_tick[2]==3&&got_tick[3]==4);
 assert(got_time[0]==100256&&got_time[1]==100256+512&&got_time[2]==100256+1024);
 /* second loop: wrap emits note1 again */
 am_arrange_independent_tick(&E,0,t+=256,0);assert(got==5&&got_tick[4]==1);
 assert(track_seen==track_obj);
 /* ordinary sequence playing: nothing */
 S.index=3;int before=got;for(int k=0;k<8;++k)am_arrange_independent_tick(&E,0,t+=256,0);assert(got==before);
 S.index=127;
 /* clear: nothing */
 am_arrange_independent_clear();before=got;for(int k=0;k<8;++k)am_arrange_independent_tick(&E,0,t+=256,0);assert(got==before);
 /* destroyed track (vptr changed) refuses and deactivates */
 assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,2));
 track_obj[0]=0;before=got;am_arrange_independent_tick(&E,0,t+=256,0);am_arrange_independent_tick(&E,0,t+=256,0);
 assert(got==before&&!am_arrange_independent_active());
 /* Device case (indep4): the stock player moves the position between engine
  * ticks, never inside the hooked call. Same loop, same notes. */
 am_arrange_independent_clear();assert(am_arrange_independent_publish(image,(track_obj[0]=0x1234,track_obj),ev,4,3840,3));
 outside=1;P.tick=0;step=0;got=0;am_arrange_independent_tick(&E,0,t+=256,0);
 step=480;for(int k=0;k<8;++k){move();am_arrange_independent_tick(&E,0,t+=256,0);}
 assert(got==4&&got_tick[0]==1&&got_tick[3]==4);
 move();am_arrange_independent_tick(&E,0,t+=256,0);assert(got==5&&got_tick[4]==1); /* wrap */
 /* a locate back while playing (cursor to bar start) is not a wrap */
 P.tick=480;am_arrange_independent_tick(&E,0,t+=256,0);int n=got;P.tick=0;am_arrange_independent_tick(&E,0,t+=256,0);assert(got==n);
 am_arrange_independent_clear();
 puts("PASS independent Arrange emission: locate ignored, exact times, loop wrap, Seq128-only, clear, stale track refused");
 return 0;}
