/* UI prepares keys; a retained native queue context owns the music callback. */
#ifdef MPC_SYNTH_NATIVE_PLAYBACK_TRIAL
extern "C" {
#include "arrange_voice_key.h"
void am_midi_native_arrange_reconcile(void*,void*,const struct am_arrange_voice_key*,unsigned) __attribute__((weak));
#include "synth_archive.h"
}
#include <algorithm>
struct ArrangeReconcileJob {std::atomic<unsigned>used{0};void*context=nullptr;void*program=nullptr;uint64_t generation=0,serial=0;unsigned count=0;am_arrange_voice_key keys[8192];};
static ArrangeReconcileJob arrange_reconcile_jobs[2];
static std::atomic<uint64_t> arrange_reconcile_serial{0};
static void run_arrange_reconcile(void*data)noexcept{
 void*reference=F(data,0,void*);auto*s=static_cast<ArrangeReconcileJob*>(F(data,8,void*));
 try{if(s->serial==arrange_reconcile_serial.load(std::memory_order_acquire)&&s->generation==am_synth_archive_generation()&&event_context_program(s->context)==s->program){
  void*input=preview_input(s->context),*engine=input?F(input,0xd8,void*):nullptr,*things=engine?F(engine,0x3c0,void*):nullptr;
  if(things&&F(things,0xb8,void*)==s->program&&am_midi_native_arrange_reconcile)am_midi_native_arrange_reconcile(engine,F(things,0x140,void*),s->keys,s->count);
 }}catch(...){std::fprintf(stderr,"ARRANGE_RECONCILE native owner failed\n");}
 s->used.store(0,std::memory_order_release);__atomic_fetch_sub((unsigned*)((char*)reference+8),1,__ATOMIC_RELEASE);
}
extern "C" int batch_arrange_reconcile(uintptr_t b,void*c,void*program,const void*events,unsigned count){
 base=b;if(!c||!program||(!events&&count)||count>8192||!F(c,0x48,void*)||event_context_program(c)!=program||!am_midi_native_arrange_reconcile)return 0;
 ArrangeReconcileJob*s=nullptr;for(auto&slot:arrange_reconcile_jobs){unsigned free=0;if(slot.used.compare_exchange_strong(free,1,std::memory_order_acq_rel)){s=&slot;break;}}if(!s)return 0;
 s->serial=arrange_reconcile_serial.fetch_add(1,std::memory_order_acq_rel)+1;s->context=c;s->program=program;s->generation=am_synth_archive_generation();s->count=0;
 const auto*notes=static_cast<const EventPreviewNote*>(events);
 for(unsigned i=0;i<count;++i){am_midi_event e{};if(!am_midi_event_copy(reinterpret_cast<const step_event*>(notes+i),(am_midi_choice_get)(base+0x27e4230),AM_MIDI_EVENT_NOTE_ON,&e)){s->used.store(0);return 0;}if(e.muted)continue;uint16_t mask;memcpy(&mask,notes[i].data+4,2);am_arrange_voice_key_make(s->keys+s->count++,&e,mask,notes[i].data+6);}
 std::sort(s->keys,s->keys+s->count,[](const am_arrange_voice_key&a,const am_arrange_voice_key&b){return memcmp(&a,&b,sizeof a)<0;});
 void*owner=F(c,0x48,void*),*reference=(char*)c+0x48;Action action={(uintptr_t)run_arrange_reconcile,base+0x1517b30,reference,s,0};
 __atomic_fetch_add((unsigned*)((char*)reference+8),1,__ATOMIC_ACQUIRE);void*mutex=(char*)owner+0x220;FN(0xf40e50,void(*)(void*))(mutex);
 int ok=FN(0x2b59300,int(*)(void*,void*,uintptr_t))((char*)owner+0x1d8,&action,(uintptr_t)reference&~(uintptr_t)3)&255;
 FN(0xf40e90,void(*)(void*))(mutex);((int(*)(int,void*,void*))action.manage)(1,&action.reference,nullptr);
 if(!ok){__atomic_fetch_sub((unsigned*)((char*)reference+8),1,__ATOMIC_RELEASE);s->used.store(0,std::memory_order_release);}return ok;
}
#else
extern "C" int batch_arrange_reconcile(uintptr_t,void*,void*,const void*,unsigned){return 0;}
#endif
