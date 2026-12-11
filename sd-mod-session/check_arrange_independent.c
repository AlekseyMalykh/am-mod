#include "arrange_independent.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#ifdef CHECK_OLD_START
void am_arrange_independent_start_at(int64_t tick){(void)tick;}
#endif
struct pos{char pad[0x130];int64_t tick;};
struct seq{char pad[0x480];int index;};
struct player{char pad[0xc0];struct seq*seq;};
struct engine{char pad[0x448];struct player*player;char pad2[0x790-0x448-8];struct pos*pos;};
static struct pos P;static struct seq S;static struct player PL;static struct engine E;
static int64_t step;            /* ticks per engine call */
static int outside;             /* device: position moves between calls */
static int64_t span_native=3840;/* native loop */
static int64_t got_tick[64],got_time[64];static unsigned expected_frame_offset=96;static int got;
static void *track_seen;
static void fake_entry(void*engine,int64_t when,uint64_t frame_offset,void*track,const struct step_event*e){
 assert(engine==&E&&frame_offset==expected_frame_offset&&e->time>=0&&e->time<span_native);
 track_seen=track;got_time[got]=when;got_tick[got]=(int64_t)e->data[0];++got;}
static void fake_original(void*engine,unsigned a,int64_t limit,void*c){(void)engine;(void)a;(void)limit;(void)c;
 if(!outside){P.tick+=step;if(P.tick>=span_native)P.tick-=span_native;}}
static void move(void){P.tick+=step;if(P.tick>=span_native)P.tick-=span_native;}
int main(void){
 E.pos=&P;E.player=&PL;PL.seq=&S;S.index=127;
 uintptr_t track_obj[4]={0x1234};
 uintptr_t image=(uintptr_t)fake_entry-0x211a230u;
 am_arrange_independent_original=fake_original;
 struct step_event ev[4];memset(ev,0,sizeof ev);
 int64_t ticks[4]={0,960,1920,3839};
 for(int i=0;i<4;++i){ev[i].time=ticks[i];ev[i].type=3;ev[i].data[0]=(unsigned char)(i+1);}
 /* stopped at old position 2898, then locate to 0 (seq switch), then play */
 P.tick=2898;step=0;
 assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,1));
 int64_t t=100000;am_arrange_independent_tick(&E,expected_frame_offset,t,0);assert(got==0);
 P.tick=0;am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==0); /* locate back: nothing */
 step=480;                                   /* 480 ticks per 256 frames */
 for(int k=0;k<8;++k)am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);
 /* one full loop: notes 1..4 once, note 1 at loop start, note4 just before wrap */
 printf("got=%d:",got);for(int i=0;i<got;++i)printf(" n%lld@%lld",(long long)got_tick[i],(long long)got_time[i]);printf("\n");
 assert(got==4&&got_tick[0]==1&&got_tick[1]==2&&got_tick[2]==3&&got_tick[3]==4);
 assert(got_time[0]==100256&&got_time[1]==100256+512&&got_time[2]==100256+1024);
 /* second loop: wrap emits note1 again */
 am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==5&&got_tick[4]==1);
 assert(track_seen==track_obj);expected_frame_offset=17;
 /* ordinary sequence playing: nothing */
 S.index=3;int before=got;for(int k=0;k<8;++k)am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==before);
 S.index=127;
 /* clear: nothing */
 am_arrange_independent_clear();before=got;for(int k=0;k<8;++k)am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==before);
 /* destroyed track (vptr changed) refuses and deactivates */
 assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,2));
 track_obj[0]=0;before=got;am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);
 assert(got==before&&!am_arrange_independent_active());
 /* Device case (indep4): the stock player moves the position between engine
  * ticks, never inside the hooked call. Same loop, same notes. */
 am_arrange_independent_clear();assert(am_arrange_independent_publish(image,(track_obj[0]=0x1234,track_obj),ev,4,3840,3));
 outside=1;P.tick=0;step=0;got=0;am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);
 step=480;for(int k=0;k<8;++k){move();am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);}
 assert(got==4&&got_tick[0]==1&&got_tick[3]==4);
 move();am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==5&&got_tick[4]==1); /* wrap */
 /* a locate back while playing (cursor to bar start) is not a wrap */
 P.tick=480;am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);int n=got;P.tick=0;am_arrange_independent_tick(&E,expected_frame_offset,t+=256,0);assert(got==n);
 am_arrange_independent_clear();
 /* The stock transport calls the secondary entry (this = engine+0x98). */
 am_arrange_independent_original2=fake_original;
 assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,4));
 outside=1;P.tick=0;step=0;got=0;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);
 step=480;for(int k=0;k<8;++k){move();am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);}
 assert(got==4&&got_tick[0]==1&&got_tick[3]==4);
 am_arrange_independent_clear();
 /* Repeat Play: device rewinds from a retained Stop position straight to
  * the first advanced tick; no callback observes exactly zero. */
 for(unsigned trial=0;trial<3;++trial){
  int64_t anchor=trial==2?960:0;
  am_arrange_independent_clear();got=0;P.tick=2898;step=0;outside=1;
  assert(am_arrange_independent_publish(image,track_obj,ev,4,3840,5+trial));
  am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);
  am_arrange_independent_start_at(anchor);
  /* Stopped callbacks cannot emit the earlier part of the song. */
  am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);assert(got==0);
  P.tick=anchor+1;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);
  assert(got==1&&got_tick[0]==(anchor?2:1));
  /* Same position cannot duplicate the first note. */
  am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);assert(got==1);
  P.tick=1921;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);assert(got_tick[got-1]==3);
  P.tick=3839;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);
  P.tick=0;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);assert(got_tick[got-1]==4);
  P.tick=1;am_arrange_independent_tick2((char*)&E+0x98,expected_frame_offset,t+=256,0);assert(got_tick[got-1]==1);
  assert(got==(anchor?4:5)); /* Continue first pass; following loop starts at zero. */
 }
 am_arrange_independent_clear();
 puts("PASS repeated Play from stale Stop, first note exactly once, Loop wrap, Continue at 960 then full next loop");
 puts("PASS independent Arrange emission: locate ignored, exact times, loop wrap, Seq128-only, clear, stale track refused");
 return 0;}
