#define main unused_engine_main
#include "check_fx_native.c"
#undef main
#include "src/voice_guard.c"
#include "src/arrange_metronome_native.h"
static unsigned custom_recording,custom_clock,hits;
int am_arrange_playback_owns_clock(void){return custom_clock;}
static unsigned last_offset;static float last_accent;
static _Atomic unsigned guard_worker_start;
static void*fake_guard_render(void*engine,void*a,void*b){
 (void)a;(void)b;assert(voice_guard_audio_owned());voice_guard_lock();voice_guard_unlock();
 assert(voice_guard_program_enter());voice_guard_program_leave();return engine;
}
static void*guard_worker(void*p){atomic_store(&guard_worker_start,1);return audio_render(p,NULL,NULL);}
int song_ui_arrange_recording(void){return custom_recording;}
static void click(void*engine,unsigned offset,unsigned tag,unsigned track,void*event){
 (void)engine;(void)tag;(void)track;assert(event);last_offset=offset;last_accent=F(event,8,float);++hits;
}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);image=base;
 unsigned char recorder[0x190]={0},state[0x9ec]={0};
 F(recorder,0x188,void*)=state;
 for(unsigned phase=0;phase<5;++phase){F(state,0x9e8,unsigned)=phase;
  assert(((unsigned(*)(void*))(base+0x2133870))(recorder)==(phase==0));}
 puts("PASS actual native recorder getter: emitter fifth argument is not-recording, not recording");
 unsigned char metro[0x340]={0},transport[0x120]={0},bar[0xf0]={0},engine[8]={0};uintptr_t vtable[80]={0};
 F(engine,0,void*)=vtable;vtable[72]=(uintptr_t)click;
 F(metro,0x4b,unsigned char)=1;F(metro,808,void*)=engine;F(metro,816,int64_t)=960;F(metro,520,unsigned)=128;
 F(transport,136,unsigned char)=1;F(bar,224,int)=4;F(bar,228,int)=960;
 for(unsigned mode=0;mode<4;++mode)for(unsigned recording=0;recording<2;++recording){
  F(metro,280,unsigned)=mode;custom_recording=recording;hits=0;
  metronome_render(metro,0,transport,bar,1);
  assert(hits==(mode==3||(mode==2&&recording)||(mode==1&&!recording)));
 }
 F(metro,280,unsigned)=2;custom_recording=0;hits=0;metronome_render(metro,0,transport,bar,0);assert(hits==1);
 custom_clock=1;
 for(unsigned mode=0;mode<4;++mode)for(unsigned stale_native_record=0;stale_native_record<2;++stale_native_record){
  F(metro,280,unsigned)=mode;hits=0;metronome_render(metro,0,transport,bar,stale_native_record);assert(hits==0);
 }
 puts("PASS independent Arrange suppresses duplicate native metronome, including stale native Record flag during play-only");
 /* The independent backend must not promote armed MIDI / waiting capture
  * into recording. Exercise the resulting flag through the real emitter. */
 for(unsigned phase=0;phase<3;++phase)for(unsigned running=0;running<2;++running){
  for(unsigned mode=0;mode<4;++mode){
   F(metro,280,unsigned)=mode;custom_recording=0;hits=0;
   unsigned rec=am_arrange_metronome_record_gate(phase,running);
   am_arrange_metronome_click(base,metro,0,0,4,960,rec);
   assert(hits==(mode==3||(mode==2&&(phase==2||running))||(mode==1&&phase!=2&&!running)));
  }
 }
 for(unsigned mode=0;mode<4;++mode){
  F(metro,280,unsigned)=mode;
  for(unsigned division=480;division<=1920;division*=2){F(metro,816,int64_t)=division;
   for(unsigned beat=0;beat<7;++beat){hits=0;am_arrange_metronome_count_click(base,metro,beat*11,beat==0,7);
    assert(hits==(mode==2||mode==3));if(hits){assert(last_offset==beat*11);assert(last_accent==(beat==0?1.f:.3f));}
   }
  }
 }
 F(metro,816,int64_t)=960;
 F(metro,0x4b,unsigned char)=0;custom_recording=1;hits=0;metronome_render(metro,0,transport,bar,1);assert(!hits);
 image=0;assert(voice_guard_install(base)); /* Install, rather than taking the already-installed shortcut. */
 assert(guard_priority_inheritance);voice_guard_lock();voice_guard_lock();voice_guard_unlock();voice_guard_unlock();
 uint64_t wait_stats[5];voice_guard_audio_wait_stats(wait_stats);assert(wait_stats[4]==1);
 void*target=(void*)(base+0x18d7630);void*page=(void*)((uintptr_t)target&~(uintptr_t)4095);
 assert(!mprotect(page,4096,7));uint32_t ops[]={0x58000050,0xd61f0200};memcpy(target,ops,8);
 void*callback=(void*)fake_guard_render;memcpy((char*)target+8,&callback,8);__builtin___clear_cache(target,(char*)target+16);assert(!mprotect(page,4096,5));
 pthread_t worker;voice_guard_lock();assert(!pthread_create(&worker,NULL,guard_worker,metro));
 while(!atomic_load(&guard_worker_start))sched_yield();
 struct timespec delay={0,5000000};nanosleep(&delay,NULL);voice_guard_unlock();void*returned=NULL;
 assert(!pthread_join(worker,&returned)&&returned==metro);voice_guard_audio_wait_stats(wait_stats);
 assert(wait_stats[0]==1&&wait_stats[1]>0&&wait_stats[2]>0&&wait_stats[4]==1);
 puts("PASS recursive PI render/Program fences and contended audio handoff; pre-DSP wait counted outside old render timer");
 puts("PASS native Arrange metronome: actual pinned native click gate, Off/Record/Play/Both, native record retained, disabled metronome silent and hook installation verified");
}
