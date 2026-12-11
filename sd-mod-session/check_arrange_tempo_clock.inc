#include "src/arrange_tempo_clock.h"
#include "src/arrange_independent.h"
static _Alignas(8) unsigned char live_clock[0x8a0],pulse[0x80],clock_rate[88];
static _Alignas(8) unsigned char tempo_engine[0x798],tempo_player[0xc8],tempo_sequence[0x488],tempo_position[0x138],tempo_transport[0x150];
static unsigned clock_running;
static unsigned pulse_callbacks;
static double buffer_bpm;
static uint64_t clock_project_epoch=7;
uint64_t pt_epoch(void){return clock_project_epoch;}
static unsigned test_clock_running(void*self){(void)self;return clock_running;}
static void tempo_original(void*self,unsigned offset,int64_t until,void*context){
 (void)self;(void)offset;(void)until;(void)context;
 if(clock_running){int64_t tick;memcpy(&tick,tempo_position+0x130,8);++tick;memcpy(tempo_position+0x130,&tick,8);}
}
static void tempo_native_tick(int64_t at){
 memcpy(tempo_position+0x130,&at,8);
 am_arrange_independent_before_music(tempo_engine);
 am_arrange_independent_tick2(tempo_engine+0x98,0,1000000+at,NULL);
}
static void phase_tick(void*self,uint64_t frame,unsigned offset){
 (void)self;assert(offset<128);++pulse_callbacks;
 double before;memcpy(&before,live_clock+0x158,8);assert(fabs(before*60-buffer_bpm)<.0001);
 // This callback runs INSIDE the real stock pulse loop, not at a buffer edge.
 am_arrange_independent_tick2(tempo_engine+0x98,offset,(int64_t)frame,NULL);
 double after;memcpy(&after,live_clock+0x158,8);
 assert(after==before&&"native pulse callback must not re-enter BPM/property mutation");
}
static void phase_noop(void*self,uint64_t frame,unsigned count){(void)self;(void)frame;(void)count;}
static void check_linear_buffer_phase(void){
 unsigned char other[0x80]={0};uintptr_t methods[4]={0,0,base+0x21421c0,(uintptr_t)phase_tick};
 uintptr_t other_methods[3]={0,0,(uintptr_t)phase_noop};void*p=methods;memcpy(pulse,&p,8);
 p=other_methods;memcpy(other,&p,8);p=other;memcpy(live_clock+0x100,&p,8);
 uint64_t phase=0;memcpy(pulse+56,&phase,8);unsigned frames=128;memcpy(live_clock+72,&frames,4);
 p=clock_rate;memcpy(live_clock+0xc0,&p,8);
 for(unsigned block=0;block<1024;++block){
  int64_t at=(block*17)%960;memcpy(tempo_position+0x130,&at,8);
  am_arrange_independent_before_music(tempo_engine);buffer_bpm=120.+at/16.;
  double bps;memcpy(&bps,live_clock+0x158,8);assert(fabs(bps*60-buffer_bpm)<.0001);
  uint64_t increment;memcpy(&increment,pulse+64,8);
  __uint128_t sum=(__uint128_t)phase+(__uint128_t)increment*frames;
  const unsigned expected=(unsigned)(sum>>63),before=pulse_callbacks;
  phase=(uint64_t)sum&UINT64_C(0x7fffffffffffffff);
  uint64_t frame=(uint64_t)block*frames;memcpy(live_clock+64,&frame,8);
  FN(0x2142c00,void(*)(void*))(live_clock);
  uint64_t actual;memcpy(&actual,pulse+56,8);
  assert(actual==phase&&pulse_callbacks-before==expected);
 }
 p=NULL;memcpy(pulse,&p,8);memcpy(live_clock+0x100,&p,8);
 puts("PASS Linear buffer phase: 1024 real stock pulse blocks, exact Q63 phase continuity and pulse count, no BPM setter re-entry from native tick callbacks");
}
static void check_clock_value(double bpm,int64_t frames){
 double value;memcpy(&value,live_clock+0x158,8);assert(fabs(value*60-bpm)<.0001);
 void*converter[3]={clock_rate,live_clock+0x108,NULL};
 assert(FN(0x2159ab0,int64_t(*)(void*,int64_t,uint64_t,uint64_t,uint64_t,uint64_t))(converter,960,0,0,0,0)==frames);
}
static void check_real_tempo_clock(void){
 assert(am_arrange_tempo_clock_supported(base));
 float rate=44100;memcpy(clock_rate+80,&rate,4);memcpy(pulse+48,&rate,4);
 void*ptr=pulse;memcpy(live_clock+0xf8,&ptr,8);
 const unsigned offsets[]={0x108,0x160,0x1b8,0x210};
 for(unsigned i=0;i<4;++i){void*property=live_clock+offsets[i];FN(0x236f0d0,void(*)(void*))(property);assert(!pthread_mutex_init((pthread_mutex_t*)((char*)property+32),NULL));}
 FN(0x2142f90,void(*)(void*,double))(live_clock,87.5);check_clock_value(87.5,30240);
 ptr=live_clock;memcpy(tempo_engine+0x788,&ptr,8);ptr=tempo_player;memcpy(tempo_engine+0x448,&ptr,8);
 ptr=tempo_sequence;memcpy(tempo_player+0xc0,&ptr,8);int slot=127;memcpy(tempo_sequence+0x480,&slot,4);
 ptr=tempo_position;memcpy(tempo_engine+0x790,&ptr,8);ptr=tempo_transport;memcpy(tempo_engine+0x768,&ptr,8);
 uintptr_t methods[4]={0,0,0,(uintptr_t)test_clock_running};void*playing=methods;void*playing_object=&playing;memcpy(tempo_transport+0x148,&playing_object,8);
 struct am_arrange_tempo_point points[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
 assert(am_arrange_tempo_publish(points,3,0));uintptr_t track[4]={0x1234};
 assert(am_arrange_independent_publish(base,track,NULL,0,3840,7));am_arrange_independent_original2=tempo_original;
 clock_running=0;tempo_native_tick(3000);check_clock_value(87.5,30240);
 am_arrange_independent_start_at(0);clock_running=1;tempo_native_tick(0);check_clock_value(120,22050);
 tempo_native_tick(480);check_clock_value(150,17640);tempo_native_tick(960);check_clock_value(180,14700);
 tempo_native_tick(1920);check_clock_value(90,29400);
 /* Loop reset uses the same map, not the last tempo of the previous lap. */
 tempo_native_tick(0);check_clock_value(120,22050);
 clock_running=0;tempo_native_tick(3000);check_clock_value(87.5,30240);
 /* Continue must apply cursor tempo before any note, even while the old
  * stopped position is still visible to the native callback. */
 am_arrange_independent_start_at(1920);clock_running=1;tempo_native_tick(3000);check_clock_value(90,29400);
 tempo_native_tick(1920);check_clock_value(90,29400);
 /* A new native setting is preserved on Stop instead of the old baseline. */
 FN(0x2142f90,void(*)(void*,double))(live_clock,75);tempo_native_tick(480);check_clock_value(150,17640);
 clock_running=0;tempo_native_tick(481);check_clock_value(75,35280);
 /* A different native Sequence is not driven by Arrange. */
 slot=3;memcpy(tempo_sequence+0x480,&slot,4);clock_running=1;tempo_native_tick(0);check_clock_value(75,35280);
 /* Project replacement must not restore the previous project's baseline,
  * even if its new clock happens to equal the last applied curve value. */
 slot=127;memcpy(tempo_sequence+0x480,&slot,4);tempo_native_tick(480);check_clock_value(150,17640);
 check_linear_buffer_phase();tempo_native_tick(480);check_clock_value(150,17640);
 clock_project_epoch=8;tempo_native_tick(0);check_clock_value(150,17640);assert(!am_arrange_independent_active());
 am_arrange_independent_clear();tempo_native_tick(0);
 unsigned stats[4];am_arrange_tempo_clock_stats(stats);assert(stats[0]>=6&&stats[1]==2&&!stats[3]);
 float original_seq,original_master;memcpy(&original_seq,sequence+0x188,4);memcpy(&original_master,project+0xac0,4);assert(original_seq==87.5f&&original_master==160.f);
 for(unsigned i=0;i<4;++i)assert(!pthread_mutex_destroy((pthread_mutex_t*)(live_clock+offsets[i]+32)));
 puts("PASS real clock connection: production Engine adapter -> stock music-clock BPM setter -> stock sample converter; 120/150/180/90, Step/Linear, Loop reset, stale-position Continue, Stop baseline restore, later native tempo preserved, other Sequence untouched");
}
