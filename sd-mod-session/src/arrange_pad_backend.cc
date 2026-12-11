#include "arrange_pad_backend.h"
#include <cstring>
#include <limits>
#include <climits>
using namespace am_pattern;
namespace {std::atomic<ArrangePadBackend*> observed{nullptr};thread_local ArrangePadBackend*capture=nullptr;}
extern "C" void am_arrange_pad_observer_bind(void*p){observed.store(static_cast<ArrangePadBackend*>(p),std::memory_order_release);}
extern "C" void am_arrange_pad_initialized(void*p){auto*b=observed.load(std::memory_order_acquire);if(b)b->initialized(reinterpret_cast<std::uintptr_t>(p));}
extern "C" void am_arrange_pad_retired(void*p){auto*b=observed.load(std::memory_order_acquire);if(b)b->retired(reinterpret_cast<std::uintptr_t>(p));}
extern "C" void am_arrange_pad_registered(void*owner,void*p){if(capture)capture->registered(reinterpret_cast<std::uintptr_t>(owner),reinterpret_cast<std::uintptr_t>(p));}
namespace am_pattern {
ArrangePadBackend::Slot*ArrangePadBackend::find(std::uintptr_t p,bool create,unsigned*out) noexcept {
 if(!p)return nullptr;
 unsigned at=unsigned((p>>4)*UINT64_C(11400714819323198485)>>(64-12));
 for(unsigned n=0;n<capacity;++n){unsigned i=(at+n)&(capacity-1);auto&s=slots_[i];auto key=s.key.load(std::memory_order_acquire);
  if(!key&&create){std::uintptr_t zero=0;if(s.key.compare_exchange_strong(zero,p,std::memory_order_acq_rel)){used_[count_++]=i;key=p;}else key=zero;}
  if(key==p){if(out)*out=i;return &s;}
  if(!key)return nullptr;
 }return nullptr;
}
bool ArrangePadBackend::any()const noexcept {for(unsigned n=0;n<count_;++n)if(slots_[used_[n]].live.load(std::memory_order_acquire))return true;return false;}
bool ArrangePadBackend::configure(std::uint64_t epoch,const char*key,am_midi_choice_get get) noexcept {
 if(!epoch||!key||std::strlen(key)>=sizeof key_||view_.identity||capturing_||any())return false;
 epoch_=epoch;std::strcpy(key_,key);get_=get;fault_=false;return true;
}
bool ArrangePadBackend::supports(const IndependentEventPlan&p)const noexcept {
 if(p.project_epoch!=epoch_)return false;
 for(const auto&t:p.targets)if(!t.synth_track&&(t.program_key!=key_||t.pad>=128||t.source_note>=128))return false;
 for(const auto&e:p.events){am_midi_event v{};if(e.note.target>=p.targets.size()||!am_midi_event_copy(&e.note.native,get_,AM_MIDI_EVENT_NOTE_ON,&v))return false;}
 return true;
}
bool ArrangePadBackend::enter(const ArrangePadView&v) noexcept {
 if(view_.identity||capture||!v.identity||!v.key||!v.frames||v.frames>8192||!v.mapping||!v.contains||!v.on||!v.release)return false;
 view_=v;return true;
}
void ArrangePadBackend::leave() noexcept {view_={};}
void ArrangePadBackend::initialized(std::uintptr_t key) noexcept {if(auto*s=find(key,false))s->live.store(0,std::memory_order_release);}
void ArrangePadBackend::retired(std::uintptr_t key) noexcept {initialized(key);}
void ArrangePadBackend::registered(std::uintptr_t owner,std::uintptr_t key) noexcept {
 if(!capturing_||capture!=this||owner!=view_.identity)return;
 unsigned index=0;auto*s=find(key,true,&index);
 if(!s||generation_==ULLONG_MAX){fault_=true;collected_=false;return;}
 s->program=view_.identity;s->killing=false;auto gen=++generation_;s->live.store(gen,std::memory_order_release);
 SamplerVoiceToken t;t.owner=reinterpret_cast<std::uintptr_t>(this);t.voice=index+1;t.generation=gen;
 if(!collect_(collector_,t)){collected_=false;fault_=true;}
}
ArrangePadBackend::Slot*ArrangePadBackend::token(const SamplerVoiceToken&t) noexcept {
 if(t.owner!=reinterpret_cast<std::uintptr_t>(this)||!t.voice||t.voice>capacity)return nullptr;
 auto&s=slots_[t.voice-1];return s.live.load(std::memory_order_acquire)==t.generation?&s:nullptr;
}
bool ArrangePadBackend::on(void*p,const InstrumentTarget&t,const IndependentEvent&e,std::uint64_t id,unsigned offset,SamplerVoiceCollector collect,void*ctx){
 if(!p)return false;
 auto&s=*static_cast<ArrangePadBackend*>(p);
 if(s.count_>capacity-512){s.fault_=true;return false;}
 if(s.fault_||capture||!id||!collect||!s.view_.identity||offset>=s.view_.frames||t.synth_track||t.program_key!=s.key_||std::strcmp(s.view_.key,s.key_))return false;
 am_midi_event source{};unsigned note=0;
 if(!am_midi_event_copy(&e.note.native,s.get_,AM_MIDI_EVENT_NOTE_ON,&source)||source.off||source.muted||source.source_note!=t.source_note||!s.view_.mapping(s.view_.context,t.pad,&note)||note>=128){s.fault_=true;return false;}
 alignas(8) unsigned char command[44]={};command[0]=(unsigned char)note;
 unsigned channel=(e.note.native.type>>12)&15;std::memcpy(command+4,&channel,4);
 std::memcpy(command+8,e.note.native.data,4);std::memcpy(command+12,e.note.native.data+4,18);
 const float neutral=.5f;std::memcpy(command+32,&neutral,4);std::memcpy(command+36,&neutral,4);command[40]=e.note.native.data[35];
 s.collect_=collect;s.collector_=ctx;s.collected_=true;s.capturing_=true;capture=&s;
 bool ok=false;try{ok=s.view_.on(s.view_.context,offset,command);}catch(...){ok=false;}
 capture=nullptr;s.capturing_=false;s.collect_=nullptr;s.collector_=nullptr;
 if(!ok||!s.collected_)s.fault_=true;
 return ok&&s.collected_;
}
SamplerOffResult ArrangePadBackend::finish(void*p,const SamplerVoiceToken&t,unsigned offset,bool force){
 if(!p)return SamplerOffResult::Retry;
 auto&s=*static_cast<ArrangePadBackend*>(p);auto*v=s.token(t);
 if(!v)return SamplerOffResult::Retired;
 if(!s.view_.identity||v->program!=s.view_.identity||offset>=s.view_.frames)return SamplerOffResult::Retry;
 auto key=v->key.load(std::memory_order_acquire);
 if(!s.view_.contains(s.view_.context,key)){s.fault_=true;return SamplerOffResult::Retry;}
 // Only after membership and the latest generation are confirmed, while still
 // inside the host-owned Program render call. The pointer never escapes it.
 if(!s.token(t))return SamplerOffResult::Retired;
 if(force&&v->killing)return SamplerOffResult::Releasing;
 bool released=false;
 try{released=s.view_.release(s.view_.context,key,offset,force);}catch(...){s.fault_=true;}
 if(!released)return SamplerOffResult::Retry;
 if(force)v->killing=true;
 return SamplerOffResult::Releasing;
}
SamplerOffResult ArrangePadBackend::off(void*p,const SamplerVoiceToken&t,unsigned o){return finish(p,t,o,false);}
SamplerOffResult ArrangePadBackend::kill(void*p,const SamplerVoiceToken&t,unsigned o){return finish(p,t,o,true);}
bool ArrangePadBackend::reconcile(void*p,ArrangeSamplerAdapter&a){
 if(!p)return false;
 auto&s=*static_cast<ArrangePadBackend*>(p);
 for(std::size_t n=0;n<a.count;){auto v=a.storage[n];if(v.token.owner!=reinterpret_cast<std::uintptr_t>(&s)||s.token(v.token)){++n;continue;}if(!arrange_sampler_retire(a,v.epoch,v.token))return false;}return true;
}
bool ArrangePadBackend::drained(void*p){
 if(!p)return false;
 auto&s=*static_cast<ArrangePadBackend*>(p);
 // Recovery also covers a collector failure: release every OWN surviving
 // captured voice, never an unowned/manual voice or an entire sound.
 bool empty=true;
 for(unsigned n=0;n<s.count_;++n){unsigned i=s.used_[n];auto&v=s.slots_[i];auto gen=v.live.load(std::memory_order_acquire);if(!gen)continue;empty=false;
  if(s.fault_){SamplerVoiceToken t;t.owner=reinterpret_cast<std::uintptr_t>(&s);t.voice=i+1;t.generation=gen;(void)finish(&s,t,0,true);}
 }return empty;
}
SamplerMultiBackend ArrangePadBackend::backend()const noexcept {SamplerMultiBackend b;b.on=on;b.off=off;b.kill=kill;b.reconcile=reconcile;b.drained=drained;return b;}
}
