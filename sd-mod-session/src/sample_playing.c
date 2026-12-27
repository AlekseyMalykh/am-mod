#define _GNU_SOURCE
#include "sample_playing.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define F(p,o,T) (*(T*)((char*)(p)+(o)))
#define FN(o,T) ((T)(image+(o)))
static uintptr_t image;
static int (*original)(void*,unsigned);
static _Atomic(uintptr_t) published_program;
static _Atomic uint64_t playing[2];
static _Atomic unsigned serial;
static _Atomic unsigned published_voices,voices_ready,voice_peak;
/* 221ee10 -> 221ec90 keeps rendering states 1/2/3 until 221ed4c
 * observes an invalid note or terminal state 6. State 0 is delayed,
 * 4 is held without rendering, 5 is initialization. The layer predicate
 * 221b220 is not this test: its sample loop flag can be zero during PCM.
 * Read only on the audio owner, after the native Program render. */
static int voice_rendering(const void *voice){
 unsigned state=F(voice,0x928,unsigned);
 return F(voice,0x924,int)>=0&&state>=1&&state<=3;
}
#ifndef MPC_MIXER_LIVE
static unsigned reports;
#endif
#ifndef MPC_MIXER_LIVE
static void publish(void*program,unsigned pad,int active){
 atomic_fetch_add_explicit(&serial,1,memory_order_acq_rel);
 if(atomic_load(&published_program)!=(uintptr_t)program){
  atomic_store(&playing[0],0);atomic_store(&playing[1],0);atomic_store(&published_program,(uintptr_t)program);
 }
 if(pad<128){uint64_t bit=UINT64_C(1)<<(pad%64);
  if(active)atomic_fetch_or(&playing[pad/64],bit);else atomic_fetch_and(&playing[pad/64],~bit);}
 atomic_fetch_add_explicit(&serial,1,memory_order_release);
}
#endif
void sample_playing_render(const void *program){
 if(!image)return;
 uint64_t bits[2]={0,0};unsigned count=0,valid=0;
 if(program){
  uintptr_t begin=F(program,0x2838,uintptr_t),end=F(program,0x2840,uintptr_t);
  if((!begin&&!end)||(begin&&end>=begin&&(end-begin)%8==0&&end-begin<=1024*8)){
   valid=1;
   for(uintptr_t at=begin;at<end;at+=8){
    void *voice=F((void*)at,0,void*),*instrument=voice?F(voice,0x8f8,void*):NULL;
    if(!instrument||F(instrument,0x2310,const void*)!=program)continue;
    unsigned pad=F(instrument,0x2168,unsigned);
    if(pad<128&&voice_rendering(voice)){bits[pad/64]|=UINT64_C(1)<<(pad%64);++count;}
   }
  }
 }
 /* With MPC_MIXER_LIVE this is the only publisher. The Program and voice
  * list are borrowed on the render owner, never stored for UI traversal. */
 int changed=1;
#ifdef MPC_MIXER_LIVE
 /* The live render is the sole publisher. A stable voice/pad snapshot needs
  * no repeated seqlock/cache-line writes, but peak metering still advances. */
 static struct {const void*program;uint64_t bits[2];unsigned count,valid,ready;} previous;
 changed=!previous.ready||previous.program!=program||previous.bits[0]!=bits[0]||previous.bits[1]!=bits[1]||previous.count!=count||previous.valid!=valid;
 if(changed){previous.program=program;previous.bits[0]=bits[0];previous.bits[1]=bits[1];previous.count=count;previous.valid=valid;previous.ready=1;}
#endif
 if(changed){atomic_fetch_add_explicit(&serial,1,memory_order_acq_rel);
  atomic_store(&published_program,(uintptr_t)program);
  atomic_store(&published_voices,count);atomic_store(&voices_ready,valid);}
 /* One audio publisher and one UI consumer. A UI reset may race the first
  * CAS; the second strong attempt is sufficient, with fixed RT work. */
 unsigned peak=atomic_load_explicit(&voice_peak,memory_order_relaxed);
 for(unsigned attempt=0;attempt<2&&count>peak;++attempt)
  if(atomic_compare_exchange_strong_explicit(&voice_peak,&peak,count,memory_order_relaxed,memory_order_relaxed))break;
 if(changed){atomic_store(&playing[0],bits[0]);atomic_store(&playing[1],bits[1]);
  atomic_fetch_add_explicit(&serial,1,memory_order_release);}
}
int sample_playing_voice_count(unsigned*out){
 if(!out)return 0;
 for(unsigned attempt=0;attempt<4;++attempt){unsigned before=atomic_load_explicit(&serial,memory_order_acquire);if(!before||(before&1))continue;
  uintptr_t program=atomic_load(&published_program);unsigned count=atomic_load(&published_voices),ready=atomic_load(&voices_ready);
  if(before==atomic_load_explicit(&serial,memory_order_acquire)){if(!program||!ready)return 0;*out=count;return 1;}
 }return 0;
}
int sample_playing_voice_stats(unsigned*current,unsigned*peak){
 if(!current||!peak)return 0;
 int valid=sample_playing_voice_count(current);
 *peak=atomic_exchange_explicit(&voice_peak,0,memory_order_relaxed);
 if(valid&&*current>*peak)*peak=*current;
 return valid;
}
static int refresh(void*layer,unsigned pad){
#ifdef MPC_MIXER_LIVE
 /* The live render callback owns the snapshot. Offset is deliberately
  * not tracked separately. */
 return original(layer,pad);
#else
 /* Exact model and dynamic cast used by1539610. No component or
  * mutable voice list is accessed by the UI/RGB callbacks. */
 void*things=layer?F(layer,0xc8,void*):NULL;
 void*program=things?F(things,0xb8,void*):NULL;
 void*ac50=NULL;
 if(program){void*from=F((void*)image,0x71657d8,void*),*to=F((void*)image,0x71658a8,void*);
  ac50=FN(0xb51d78,void*(*)(void*,void*,void*,intptr_t))(program,from,to,0);}
 int active=0;unsigned count=0;
 if(ac50&&pad<128){void*instrument=FN(0x286bbe0,void*(*)(void*,int))(ac50,(int)pad);
  if(instrument){
   /* Match the instrument independently of the note used by 1539610.
    * Stock 286c720 tests the voice's rendering layers with 221b220.
    * 221af00 instead tests the note's lifetime: note-off can end that
    * lifetime while a loop is still rendering. Read on the lighting owner. */
   uintptr_t begin=F(ac50,0x2838,uintptr_t),end=F(ac50,0x2840,uintptr_t);
   if(begin&&end>=begin&&(end-begin)%8==0&&end-begin<=1024*8){
    count=(unsigned)((end-begin)/8);
    for(unsigned i=0;i<count;++i){void*voice=F((void*)begin,i*8,void*);
     if(voice&&F(voice,0x8f8,void*)==instrument&&FN(0x221b220,int(*)(void*))(voice)){active=1;break;}}
   }
  }}
 int before=sample_playing_active(program,pad);
 publish(program,pad,active);
 if(reports<8||(before!=active&&reports<40)){
  ++reports;fprintf(stderr,"SAMPLE_PLAYING PAD pad=%u active=%d voices=%u model=%d\n",pad,active,count,ac50!=NULL);
 }
 return original(layer,pad);
#endif
}
int sample_playing_active(const void*program,unsigned pad){
 if(!program||pad>=128)return 0;
 for(unsigned attempt=0;attempt<3;++attempt){
  unsigned before=atomic_load_explicit(&serial,memory_order_acquire);if(before&1)continue;
  uintptr_t owner=atomic_load(&published_program);uint64_t bits=atomic_load(&playing[pad/64]);
  if(before==atomic_load_explicit(&serial,memory_order_acquire))return owner==(uintptr_t)program&&!!(bits&(UINT64_C(1)<<(pad%64)));
 }
 return 0;
}
unsigned sample_playing_links(const void *program,unsigned source,unsigned bank){
 if(!image||!program||source>=128||bank>=8)return 0;
 void *instrument=FN(0x286bbe0,void*(*)(const void*,int))(program,(int)source);
 if(!instrument||!(F(instrument,0x234d,unsigned char)&1))return 0;
 unsigned mask=0;
 for(unsigned k=0;k<4;++k){
  float value=FN(0x2806330,float(*)(void*,unsigned))(instrument,0x404+k)*128.f;
  if(!isfinite(value)||value<1||value>128||floorf(value)!=value)continue;
  unsigned target=(unsigned)value-1;
  if(target!=source&&target/16==bank)mask|=1u<<(target%16);
 }
 return mask;
}
unsigned sample_playing_group(const void *program,unsigned source,unsigned bank){
 if(!image||!program||source>=128||bank>=8)return 0;
 void *instrument=FN(0x286bbe0,void*(*)(const void*,int))(program,(int)source);
 if(!instrument)return 0;
 /* Sample Play Mute Grp uses 0x449 / field 0x1588, normalized by32.
  * Legacy 0x3fb / whichMuteGroup remains zero on the Sample UI path. */
 float group=FN(0x2806330,float(*)(void*,unsigned))(instrument,0x449)*32.f;
 if(!isfinite(group)||group<1||group>32||floorf(group)!=group)return 0;
 unsigned mask=0;
 for(unsigned i=0;i<16;++i){
  unsigned target=bank*16+i;
  void *peer=FN(0x286bbe0,void*(*)(const void*,int))(program,(int)target);
  if(target!=source&&peer&&FN(0x2806330,float(*)(void*,unsigned))(peer,0x449)*32.f==group)
   mask|=1u<<i;
 }
 return mask;
}
int sample_playing_install(uintptr_t b){
 uintptr_t*slot=(uintptr_t*)(b+0x6e10080);if(*slot!=b+0x1539610)return 0;
 image=b;original=(int(*)(void*,unsigned))*slot;
 void*page=(void*)((uintptr_t)slot&~(uintptr_t)4095);
 if(mprotect(page,4096,PROT_READ|PROT_WRITE))return 0;
 *slot=(uintptr_t)refresh;if(mprotect(page,4096,PROT_READ))_exit(121);
#ifdef MPC_MIXER_LIVE
 fprintf(stderr,"SAMPLE_PLAYING AUDIO_OWNER_SNAPSHOT_READY\n");
#else
 fprintf(stderr,"SAMPLE_PLAYING NATIVE_LIGHTING_OWNER_SNAPSHOT_INSTALLED\n");
#endif
 return 1;
}
