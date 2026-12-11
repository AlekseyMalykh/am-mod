#define _POSIX_C_SOURCE 200809L
#include "record_count_in.h"
#include <stdatomic.h>
#include <math.h>
#include <time.h>
static _Atomic unsigned mode; /* Sample Record and native Seq recording: Off unless chosen */
static _Atomic unsigned arrange_mode=1; /* 4 Dec 2026: Arrange recorder (audio and MIDI): 1 bar by default */static unsigned meter_choice;
static const unsigned meter_beats[]={0,2,3,4,5,6,7,9,12};
static const unsigned meter_ticks[]={0,960,960,960,960,480,480,480,480};
static _Atomic uint64_t click_request,downbeat;
static unsigned owner,total;
static _Atomic unsigned audio_owner,audio_left;
static uint64_t began,period;
extern uint64_t record_count_in_now_ms(void) __attribute__((weak));
static uint64_t milliseconds(void){if(record_count_in_now_ms)return record_count_in_now_ms();struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
unsigned record_count_in_meter_get(void){return meter_choice;}
int record_count_in_meter_set(unsigned value){if(value>=9||owner)return 0;meter_choice=value;return 1;}
unsigned record_count_in_get(void){return atomic_load(&mode);}
int record_count_in_set(unsigned value){if(value>2||owner)return 0;atomic_store(&mode,value);return 1;}
unsigned record_count_in_arrange_get(void){return atomic_load(&arrange_mode);}
int record_count_in_arrange_set(unsigned value){if(value>2||owner)return 0;atomic_store(&arrange_mode,value);return 1;}
unsigned record_count_in_active(void){return owner;}
unsigned record_count_in_left(void){if(!owner)return 0;if(atomic_load_explicit(&audio_owner,memory_order_acquire))return atomic_load(&audio_left);uint64_t elapsed=milliseconds()-began;unsigned beats=(unsigned)(elapsed/period);return beats<total?total-beats:0;}
int record_count_in_audio_prepare(unsigned tag,unsigned*beats,unsigned*ticks,unsigned*per_bar){
 if(!beats||!ticks||!per_bar||owner||tag!=RCI_ARRANGE)return -1;
 *beats=0;*ticks=960;*per_bar=4;
 unsigned bars=record_count_in_arrange_get();if(!bars)return 0;
 unsigned n=meter_choice?meter_beats[meter_choice]:4,u=meter_choice?meter_ticks[meter_choice]:960;
 if(!meter_choice&&record_count_in_meter&&!record_count_in_meter(&n,&u))return -1;
 if(!n||n>32||!u||u>3840)return -1;
 *beats=total=bars*n;*ticks=u;*per_bar=n;owner=tag;
 atomic_store(&audio_left,total);atomic_store_explicit(&audio_owner,tag,memory_order_release);return 1;
}
void record_count_in_audio_progress(unsigned tag,unsigned left){
 if(atomic_load_explicit(&audio_owner,memory_order_acquire)==tag)atomic_store(&audio_left,left);
}
int record_count_in_wait(unsigned tag,float bpm){
 if(!owner){unsigned bars=tag==RCI_ARRANGE||tag==RCI_MIDI_PUNCH?record_count_in_arrange_get():record_count_in_get();if(!bars)return 0;
  if(!isfinite(bpm)||bpm<20||bpm>999)return -1;
  unsigned beats=meter_choice?meter_beats[meter_choice]:4,ticks=meter_choice?meter_ticks[meter_choice]:960;
  if(!meter_choice&&record_count_in_meter&&!record_count_in_meter(&beats,&ticks))return -1;
  if(!beats||beats>32||!ticks||ticks>3840)return -1;
  owner=tag;total=bars*beats;period=(uint64_t)llround(60000.*ticks/(bpm*960.));if(!period)period=1;began=milliseconds();
  atomic_store_explicit(&click_request,((uint64_t)(uint32_t)began<<32)|(period<<16)|((uint64_t)total<<8)|beats,memory_order_release);
 }
 return owner!=tag||record_count_in_left()!=0;
}
int record_count_in_due(unsigned tag){return owner==tag&&!record_count_in_left();}
void record_count_in_cancel(void){owner=total=0;atomic_store_explicit(&audio_owner,0,memory_order_release);atomic_store_explicit(&click_request,0,memory_order_release);}
void record_count_in_finish(unsigned tag){if(owner!=tag)return;unsigned audio=atomic_load(&audio_owner);record_count_in_cancel();if(!audio)atomic_store_explicit(&downbeat,milliseconds()+1,memory_order_release);}
int record_count_in_render(float*l,float*r,unsigned frames,unsigned rate,float gain){
 static uint64_t previous,previous_down;static unsigned last_beat,remaining;static float phase,frequency;
 if(!l||!r||!rate||!frames)return 0;
 uint64_t request=atomic_load_explicit(&click_request,memory_order_acquire),cue=atomic_load_explicit(&downbeat,memory_order_acquire),now=milliseconds();
 if(request!=previous){previous=request;last_beat=~0u;remaining=0;}
 int hit=0,accent=0;
 if(request){unsigned beat_ms=(unsigned)(request>>16)&65535,count=(unsigned)(request>>8)&255,beats=(unsigned)request&255;uint32_t elapsed=(uint32_t)now-(uint32_t)(request>>32);
  if(beat_ms&&beats){unsigned beat=elapsed/beat_ms;if(beat<count&&beat!=last_beat){last_beat=beat;hit=1;accent=beat%beats==0;}}
 }
 if(cue!=previous_down){previous_down=cue;if(cue&&now+1>=cue){hit=1;accent=1;}}
 if(hit){remaining=rate/50;phase=0;frequency=accent?1800.f:1200.f;}
 if(!isfinite(gain)||gain<0)gain=1;
 if(gain>1)gain=1;
 int produced=0;
 for(unsigned i=0;i<frames&&remaining;++i,--remaining){float envelope=(float)remaining/(rate/50),v=sinf(phase)*.12f*envelope*envelope*gain;phase+=6.28318530718f*frequency/rate;l[i]+=v;r[i]+=v;produced|=v!=0;}
 return produced;
}
