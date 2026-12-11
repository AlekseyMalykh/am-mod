#define main unused_fx_main
#include "check_fx_native.c"
#undef main
#include "src/arrange_tempo_runtime.h"
#include <math.h>
#include <pthread.h>
static _Alignas(8) unsigned char owner[0x70],project[0xad0],sequence[0x200];
extern float check_tempo_get(void*,void*,void**);
#include "check_arrange_tempo_clock.inc"
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);
 void*p=project,*s=sequence;memcpy(owner+0x68,&p,8);memcpy(project+0x1c8,&s,8);
 float bpm=160;memcpy(project+0xac0,&bpm,4);bpm=87.5f;memcpy(sequence+0x188,&bpm,4);
 void*original=(void*)(base+0x21481e0),*replacement=(void*)am_arrange_tempo_native,*a,*b;
 for(unsigned master=0;master<2;++master){project[0xa68]=(unsigned char)master;
  am_arrange_tempo_position(-1);
  float stock=check_tempo_get(original,owner,&a),mod=check_tempo_get(replacement,owner,&b);
  assert(stock==mod&&a==b&&a==(master?(void*)(project+0xa70):(void*)(sequence+0x138)));
  struct am_arrange_tempo_point points[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
  assert(am_arrange_tempo_publish(points,3,0));am_arrange_tempo_position(480);
  assert(check_tempo_get(replacement,owner,&b)==150.f&&b==a);
  am_arrange_tempo_position(1920);assert(check_tempo_get(replacement,owner,&b)==90.f&&b==a);
  am_arrange_tempo_position(-1);assert(check_tempo_get(replacement,owner,&b)==stock&&a==b);
  double elapsed;assert(am_arrange_tempo_elapsed(0,960,&elapsed)&&fabs(elapsed-log(1.5))<1e-10);
  unsigned char native[88]={0},position[88];assert(am_arrange_tempo_export_position(position,native,48000,48000));double ppq;
  memcpy(&ppq,position+40,8);long double tick;assert(am_arrange_seconds_to_tick(points,3,1,&tick)&&fabs(ppq*960-(double)tick)<1e-9);
 }
 /* The real tick/sample converter consumes a cached tempo property. A UI
  * getter override alone cannot drive that clock. This is a regression of
  * the previous acceptance gap, not an assertion that hardware is fixed. */
 _Alignas(8) unsigned char rate_property[88]={0},tempo_property[88]={0};
 float rate=44100;double cached=87.5/60.;memcpy(rate_property+80,&rate,4);memcpy(tempo_property+80,&cached,8);
 void*clock[3]={rate_property,tempo_property,NULL};
 typedef int64_t(*convert_fn)(void*,int64_t,uint64_t,uint64_t,uint64_t,uint64_t);
 convert_fn convert=FN(0x2159ab0,convert_fn);
 assert(convert(clock,960,0,0,0,0)==30240);
 struct am_arrange_tempo_point active[]={{0,150,AM_TEMPO_STEP}};assert(am_arrange_tempo_publish(active,1,0));am_arrange_tempo_position(0);
 assert(check_tempo_get(replacement,owner,&b)==150.f);
 assert(convert(clock,960,0,0,0,0)==30240); /* cached clock is still 87.5 */
 am_arrange_tempo_position(-1);
 puts("PASS native clock evidence: overriding UI getter to 150 leaves real sample conversion at cached 87.5; standalone getter test does not prove a working tempo curve");
 _Alignas(8) unsigned char property[88]={0};
 FN(0x236f0d0,void(*)(void*))(property);assert(!pthread_mutex_init((pthread_mutex_t*)(property+32),NULL));
 FN(0x13bb930,void(*)(void*,float))(property,123.45f);float value;memcpy(&value,property+80,4);assert(value==123.45f);
 FN(0x13bb930,void(*)(void*,float))(property,87.5f);memcpy(&value,property+80,4);assert(value==87.5f);
 assert(!pthread_mutex_destroy((pthread_mutex_t*)(property+32)));
 puts("PASS real native tempo property setter: BPM must be passed explicitly in s0, not as a void-only notification");
 check_real_tempo_clock();
 puts("PASS pinned native tempo getter: stock master/sequence branches, exact returned property pointer, Arrange linear/step override, Stop restoration, analytic elapsed time and export frame clock");
}
