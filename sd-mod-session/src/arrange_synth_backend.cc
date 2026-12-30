#include "arrange_synth_backend.h"
#include <algorithm>
#include <cstring>
namespace am_pattern {
bool ArrangeSynthBackend::valid(unsigned n)const noexcept {
 if(n>=count_||!validate_)return false;
 try{return validate_(context_,epoch_,bindings_[n]);}catch(...){return false;}
}
bool ArrangeSynthBackend::configure(std::uint64_t epoch,const ArrangeSynthBinding*b,unsigned count,Validate validate,void*context,am_midi_choice_get get) noexcept {
 if(!epoch||!b||count>8||!validate||live_||pending_)return false;
 for(unsigned i=0;i<count;++i){
  if(!b[i].id||!b[i].revision||b[i].slot>=AM_SYNTH_INSTANCES||b[i].transpose< -127||b[i].transpose>127)return false;
  for(unsigned j=0;j<i;++j)if(b[i].id==b[j].id||(b[i].slot&&b[i].slot==b[j].slot))return false;
 }
 std::copy(b,b+count,bindings_.begin());epoch_=epoch;count_=count;validate_=validate;context_=context;get_=get;
 frames_=used_=rendered_=0;fault_=building_=false;return true;
}
void ArrangeSynthBackend::forget(unsigned index) noexcept {
 auto&v=voices_[index];if(v.state==Free)return;
 v.state=Free;v.off_queued=0;v.handle={};--live_;
}
ArrangeSynthBackend::Voice*ArrangeSynthBackend::find(const SamplerVoiceToken&t) noexcept {
 if(t.owner!=reinterpret_cast<std::uintptr_t>(this)||!t.voice||t.voice>voice_capacity)return nullptr;
 auto&v=voices_[t.voice-1];return v.state!=Free&&v.generation==t.generation?&v:nullptr;
}
bool ArrangeSynthBackend::supports(const IndependentEventPlan&p,bool mixed)const noexcept {
 if(!epoch_||p.project_epoch!=epoch_)return false;
 for(const auto&t:p.targets){if(mixed&&!t.synth_track)continue;unsigned n=0;while(n<count_&&bindings_[n].id!=t.synth_track)++n;if(n==count_||!valid(n))return false;}
 for(const auto&e:p.events){am_midi_event v{};if(e.note.target>=p.targets.size()||!am_midi_event_copy(&e.note.native,get_,AM_MIDI_EVENT_NOTE_ON,&v))return false;}
 return true;
}
bool ArrangeSynthBackend::begin(std::uint64_t epoch,unsigned frames,unsigned rate) noexcept {
 if(!epoch_||epoch!=epoch_||!frames||frames>8192||rate!=44100)return false;
 if(pending_){
  // Expire only value commands. A sounding handle remains owned for Stop.
  fault_=true;
  for(unsigned i=0;i<used_;++i)if(commands_[i].pending){auto&v=voices_[commands_[i].voice];
   if(v.generation==commands_[i].generation){if(v.state==Queued)forget(commands_[i].voice);else v.off_queued=0;}
  }
 }
 used_=pending_=rendered_=0;frames_=frames;building_=true;return true;
}
bool ArrangeSynthBackend::cancel() noexcept {
 fault_=true;
 for(unsigned i=0;i<used_;++i)commands_[i].pending=0;
 pending_=0;
 for(unsigned i=0;i<voice_capacity;++i){auto&v=voices_[i];
  if(v.state==Queued)forget(i);
  else if(v.state==Sounding){v.off_queued=0;if(am_synth_instance_owned_off(bindings_[v.binding].slot,v.handle))forget(i);}
 }
 return !live_;
}
bool ArrangeSynthBackend::append(unsigned index,unsigned offset,unsigned on,unsigned pitch,unsigned velocity) noexcept {
 if(!building_||offset>=frames_||used_>=command_capacity||(on&&used_>=command_capacity-voice_capacity))return false;
 Command c;c.voice=index;c.offset=offset;c.on=on;c.pitch=pitch;c.velocity=velocity;c.generation=voices_[index].generation;c.pending=1;
 unsigned at=used_++;while(at&&commands_[at-1].offset>offset){commands_[at]=commands_[at-1];--at;}commands_[at]=c;++pending_;return true;
}
bool ArrangeSynthBackend::on(void*p,const InstrumentTarget&t,const IndependentEvent&e,std::uint64_t id,unsigned offset,SamplerVoiceCollector collect,void*ctx){
 if(!p||!id||!collect)return false;
 auto&s=*static_cast<ArrangeSynthBackend*>(p);
 if(s.fault_||!s.building_||offset>=s.frames_||s.generation_==UINT64_MAX)return false;
 unsigned binding=0;while(binding<s.count_&&s.bindings_[binding].id!=t.synth_track)++binding;
 if(binding==s.count_&&s.resolve_&&s.count_<s.bindings_.size()){
  ArrangeSynthBinding next;if(!s.resolve_(s.resolve_context_,s.epoch_,t.synth_track,next)||next.id!=t.synth_track)return false;
  for(unsigned i=0;i<s.count_;++i)if(next.slot&&s.bindings_[i].slot==next.slot)return false;
  s.bindings_[s.count_++]=next;
 }
 if(binding==s.count_||!s.valid(binding))return false;
 am_midi_event event{};if(!am_midi_event_copy(&e.note.native,s.get_,AM_MIDI_EVENT_NOTE_ON,&event))return false;
 const int pitch=60+event.tune+s.bindings_[binding].transpose;
 if(event.muted||!event.velocity||event.slice||pitch<0||pitch>127)return true;
 unsigned index=0;while(index<voice_capacity&&s.voices_[index].state!=Free)++index;if(index==voice_capacity)return false;
 auto&v=s.voices_[index];v.generation=++s.generation_;v.clip=e.note.clip;v.binding=binding;v.state=Queued;v.off_queued=0;v.handle={};++s.live_;
 if(!s.append(index,offset,1,unsigned(pitch),event.velocity)){s.forget(index);return false;}
 SamplerVoiceToken token;token.owner=reinterpret_cast<std::uintptr_t>(&s);token.voice=index+1;token.generation=v.generation;
 if(!collect(ctx,token)){for(unsigned i=0;i<s.used_;++i)if(s.commands_[i].voice==index&&s.commands_[i].generation==v.generation&&s.commands_[i].pending){s.commands_[i].pending=0;--s.pending_;}s.forget(index);return false;}
 return true;
}
SamplerOffResult ArrangeSynthBackend::off(void*p,const SamplerVoiceToken&t,unsigned offset){
 if(!p)return SamplerOffResult::Retry;
 auto&s=*static_cast<ArrangeSynthBackend*>(p);auto*v=s.find(t);if(!v)return SamplerOffResult::Retired;
 if(v->off_queued)return SamplerOffResult::Releasing;
 if(!s.append(unsigned(t.voice-1),offset,0))return SamplerOffResult::Retry;
 v->off_queued=1;return SamplerOffResult::Releasing;
}
SamplerOffResult ArrangeSynthBackend::kill(void*p,const SamplerVoiceToken&t,unsigned offset){
 if(!p)return SamplerOffResult::Retry;
 auto&s=*static_cast<ArrangeSynthBackend*>(p);auto*v=s.find(t);if(!v)return SamplerOffResult::Retired;
 if(v->state==Queued){
  for(unsigned i=0;i<s.used_;++i)if(s.commands_[i].pending&&s.commands_[i].voice==t.voice-1&&s.commands_[i].generation==t.generation){s.commands_[i].pending=0;--s.pending_;}
  s.forget(unsigned(t.voice-1));return SamplerOffResult::Retired;
 }
 if(v->off_queued){for(unsigned i=0;i<s.used_;++i)if(s.commands_[i].pending&&!s.commands_[i].on&&s.commands_[i].voice==t.voice-1&&s.commands_[i].generation==t.generation)s.commands_[i].offset=std::min(s.commands_[i].offset,offset);return SamplerOffResult::Retry;}
 return off(p,t,offset)==SamplerOffResult::Retry?SamplerOffResult::Retry:SamplerOffResult::Releasing;
}
bool ArrangeSynthBackend::reconcile(void*p,ArrangeSamplerAdapter&a){
 if(!p)return false;
 auto&s=*static_cast<ArrangeSynthBackend*>(p);
 for(unsigned i=0;i<a.count;){auto owned=a.storage[i];if(owned.token.owner!=reinterpret_cast<std::uintptr_t>(&s)||s.find(owned.token)){++i;continue;}if(!arrange_sampler_retire(a,owned.epoch,owned.token))return false;}
 return true;
}
bool ArrangeSynthBackend::drained(void*p){if(!p)return false;auto&s=*static_cast<ArrangeSynthBackend*>(p);return !s.live_&&!s.pending_;}
SamplerMultiBackend ArrangeSynthBackend::backend()const noexcept {
 SamplerMultiBackend b;b.on=on;b.off=off;b.kill=kill;b.reconcile=reconcile;b.drained=drained;return b;
}
bool ArrangeSynthBackend::render(unsigned slot,float*l,float*r,unsigned frames) noexcept {
 if(!l||!r||frames!=frames_||!frames||slot>=AM_SYNTH_INSTANCES||(rendered_&(1u<<slot)))return false;
 unsigned binding=0;while(binding<count_&&bindings_[binding].slot!=slot)++binding;if(binding==count_)return false;
 building_=false;rendered_|=1u<<slot;unsigned at=0;
 // Stop may promote an already queued Off to offset zero.
 for(unsigned i=1;i<used_;++i){Command c=commands_[i];unsigned j=i;while(j&&commands_[j-1].offset>c.offset){commands_[j]=commands_[j-1];--j;}commands_[j]=c;}
 for(unsigned i=0;i<used_;++i){auto&c=commands_[i];if(!c.pending)continue;auto&v=voices_[c.voice];
  if(v.generation!=c.generation||v.state==Free){c.pending=0;--pending_;continue;}
  if(bindings_[v.binding].slot!=slot)continue;
  if(c.offset>at){am_synth_instance_render(slot,l+at,r+at,c.offset-at);at=c.offset;}
  c.pending=0;--pending_;
  if(c.on){
   if(!valid(v.binding)){fault_=true;forget(c.voice);continue;}
   am_synth_handle h{};
   auto old=am_synth_arrange_clip_scope(v.clip);
   int accepted=am_synth_instance_owned_on(slot,c.pitch,c.velocity,&h);
   am_synth_arrange_clip_scope(old);
   if(!accepted){fault_=true;forget(c.voice);continue;}
   v.handle=h;v.state=Sounding;
  }else if(am_synth_instance_owned_off(slot,v.handle)){forget(c.voice);}
  else{fault_=true;v.off_queued=0;}
 }
 if(at<frames)am_synth_instance_render(slot,l+at,r+at,frames-at);
 for(unsigned b=0;b<count_;++b)if(bindings_[b].slot==slot&&!valid(b)){
  fault_=true;
  if(slot){std::memset(l,0,frames*sizeof(float));std::memset(r,0,frames*sizeof(float));}
  for(unsigned i=0;i<voice_capacity;++i)if(voices_[i].state==Sounding&&voices_[i].binding==b&&am_synth_instance_owned_off(slot,voices_[i].handle))forget(i);
 }
 return true;
}
}
