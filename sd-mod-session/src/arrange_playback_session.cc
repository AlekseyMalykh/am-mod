#include "arrange_playback_session.h"
#include <cstring>
#include <limits>
#include <map>
#include <tuple>
namespace am_pattern {
namespace {
unsigned long long bits(double x){unsigned long long v;std::memcpy(&v,&x,8);return v;}
double value(unsigned long long x){double v;std::memcpy(&v,&x,8);return v;}
}
void ArrangePlaybackSession::collect() noexcept {
 for(auto&s:slots_)if(s.state.load(std::memory_order_acquire)==Retired){
  s.plan.reset();s.voices.clear();s.pending.clear();s.sampler.clear();s.mapping.clear();
  s.state.store(Free,std::memory_order_release);
 }
}
std::uint64_t ArrangePlaybackSession::start(std::unique_ptr<ArrangePlaybackPlan>&p,
 std::size_t voices,std::size_t pending,std::size_t sampler) noexcept {
 if(!p||!voices||!pending||!sampler||voices>65536||pending>65536||sampler>65536||
    submitted_==UINT64_MAX||queued_.load(std::memory_order_acquire))return 0;
 collect();
 for(auto&s:slots_)if(s.state.load(std::memory_order_acquire)==Free){
  try{s.voices.resize(voices);s.pending.resize(pending);s.sampler.resize(sampler);}
  catch(...){return 0;}
  s.ticket=++submitted_;s.plan=std::move(p);s.replacement=false;
  s.state.store(Queued,std::memory_order_release);
  queued_.store(&s,std::memory_order_release);return s.ticket;
 }
 return 0;
}
std::uint64_t ArrangePlaybackSession::replace(std::unique_ptr<ArrangePlaybackPlan>&p) noexcept {
 if(!p||submitted_==UINT64_MAX||queued_.load(std::memory_order_acquire))return 0;
 collect();Slot*old=nullptr;Slot*next=nullptr;
 for(auto&s:slots_){auto state=s.state.load(std::memory_order_acquire);if(state==Active)old=&s;else if(state==Free&&!next)next=&s;}
 if(!old||!next)return 0;
 const auto&a=old->plan->timeline();const auto&b=p->timeline();
 if(a.epoch!=b.epoch||a.rate!=b.rate||a.from!=b.from||a.looping!=b.looping)return 0;
 bool tempo_changed=a.tempo.count!=b.tempo.count;
 for(unsigned i=0;!tempo_changed&&i<a.tempo.count;++i){const auto&x=a.tempo.segments[i];const auto&y=b.tempo.segments[i];
  if(x.tick!=y.tick||x.seconds!=y.seconds||x.bpm!=y.bpm||x.slope!=y.slope)tempo_changed=true;
 }
 try{
  next->voices.resize(old->voices.size());next->pending.resize(old->pending.size());next->sampler.resize(old->sampler.size());
  const auto&before=old->plan->events();const auto&after=p->events();
  /* Overdub can clone a shared pattern and renumber every event. Match the
   * audible note below, not those freshly assigned Store identities. */
  using Key=std::tuple<std::uint64_t,std::uint64_t,std::int64_t>;
  auto key=[](const IndependentEvent&e){return Key(e.note.clip,e.note.cycle,e.note.native.time);};
  std::multimap<Key,std::size_t>indices;
  for(std::size_t i=0;i<after.events.size();++i)indices.emplace(key(after.events[i]),i);
  next->mapping.assign(before.events.size(),SIZE_MAX);
  for(std::size_t i=0;i<before.events.size();++i){const auto&x=before.events[i];if(x.note.target>=before.targets.size())return 0;
   auto range=indices.equal_range(key(x));
   for(auto it=range.first;it!=range.second;++it){const auto&y=after.events[it->second];if(y.note.target>=after.targets.size())return 0;
    const auto&u=before.targets[x.note.target];const auto&v=after.targets[y.note.target];
    if(x.end_tick==y.end_tick&&x.note.native.type==y.note.native.type&&!std::memcmp(x.note.native.data,y.note.native.data,sizeof(x.note.native.data))&&
       u.program_key==v.program_key&&u.pad==v.pad&&u.source_note==v.source_note&&u.explicit_program==v.explicit_program&&u.synth_track==v.synth_track){
     next->mapping[i]=it->second;indices.erase(it);break;
    }
   }
  }
  if(tempo_changed){if(a.to!=b.to||before.events.size()!=after.events.size())return 0;for(auto i:next->mapping)if(i==SIZE_MAX)return 0;}
  next->tempo_only=tempo_changed;
  next->previous_receipt=old->plan->receipt();next->ticket=++submitted_;next->replacement=true;next->plan=std::move(p);
  next->state.store(Queued,std::memory_order_release);queued_.store(next,std::memory_order_release);return next->ticket;
 }catch(...){return 0;}
}
bool ArrangePlaybackSession::prepare_tempo(std::uint64_t epoch,unsigned rate,unsigned frames) noexcept {
 Slot*next=queued_.load(std::memory_order_acquire);if(!next||!next->replacement||!next->tempo_only||!active_||!frames||frames>8192||epoch!=executor_.epoch||rate!=executor_.rate||music_.fault||stop_request_.load(std::memory_order_acquire)>music_.stopped||active_->plan->receipt()!=next->previous_receipt)return false;
 ArrangeExecutorStorage storage;storage.voices=next->voices.data();storage.voice_capacity=next->voices.size();storage.pending=next->pending.data();storage.pending_capacity=next->pending.size();storage.sampler=next->sampler.data();storage.sampler_capacity=next->sampler.size();
 if(!arrange_executor_replace(executor_,next->plan->timeline(),next->plan->events(),storage,next->mapping.data(),next->mapping.size()))return false;
 active_->state.store(Retired,std::memory_order_release);active_=next;active_->state.store(Active,std::memory_order_release);music_.ticket=next->ticket;music_.accepted=1;music_.receipt=next->plan->receipt();queued_.store(nullptr,std::memory_order_release);publish();return true;
}
std::uint64_t ArrangePlaybackSession::stop() noexcept {
 if(submitted_==UINT64_MAX)return 0;
 const auto t=++submitted_;stop_request_.store(t,std::memory_order_release);return t;
}
void ArrangePlaybackSession::retire() noexcept {
 if(active_){active_->state.store(Retired,std::memory_order_release);active_=nullptr;}
 // The executor is no longer allowed to retain a pointer into retired storage.
 executor_=ArrangeExecutor{};
}
void ArrangePlaybackSession::publish() noexcept {
 generation_.fetch_add(1,std::memory_order_seq_cst);
 ticket_.store(music_.ticket);stopped_.store(music_.stopped);epoch_.store(music_.epoch);
 frame_.store(music_.frame);lap_.store(music_.lap);tick_.store(bits(music_.tick));bpm_.store(bits(music_.bpm));
 receipt_.store(music_.receipt);
 state_.store(music_.state);accepted_.store(music_.accepted);fault_.store(music_.fault);
 generation_.fetch_add(1,std::memory_order_seq_cst);
}
bool ArrangePlaybackSession::read(PlaybackSessionSnapshot&out) const noexcept {
 for(unsigned n=0;n<4;++n){
  auto g=generation_.load();if(g&1)continue;
  PlaybackSessionSnapshot s;
  s.ticket=ticket_.load();s.stopped=stopped_.load();s.epoch=epoch_.load();s.frame=frame_.load();
  s.lap=lap_.load();s.tick=value(tick_.load());s.bpm=value(bpm_.load());s.state=state_.load();
  s.accepted=accepted_.load();s.fault=fault_.load();
  s.receipt=receipt_.load();
  if(g==generation_.load()){out=s;return true;}
 }
 return false;
}
bool ArrangePlaybackSession::quiescent() const noexcept {
 // Control cannot inspect executor_/active_; acquire retired/free ownership.
 if(queued_.load(std::memory_order_acquire))return false;
 for(const auto&s:slots_){auto state=s.state.load(std::memory_order_acquire);if(state==Active||state==Queued)return false;}
 return true;
}
bool ArrangePlaybackSession::process(std::uint64_t epoch,unsigned rate,unsigned frames,bool admitted,
 SamplerMultiBackend backend,void*context,am_arrange_timeline_span&out) noexcept {
 out={};
 Slot*next=queued_.load(std::memory_order_acquire);
 const auto stop=stop_request_.load(std::memory_order_acquire);
 const bool cancel=next&&next->ticket<=stop;
 const bool replace=next&&!cancel&&!next->replacement;
 if(active_){
  // Never touch stale native objects, even for an emergency Off. The native
  // owner must first drain the old model BEFORE publishing a different epoch.
  if(!admitted||epoch!=executor_.epoch||rate!=executor_.rate||!frames||frames>8192){
   am_arrange_timeline_stop(&executor_.timeline);music_.fault=1;music_.state=2;publish();return false;
  }
  if(stop>music_.stopped||replace||music_.fault||executor_.state!=ArrangeExecutorState::Running){
   if(!arrange_executor_stop(executor_)){music_.state=2;publish();return false;}
   retire();music_.state=0;
  }
 }
 if(cancel){
  music_.ticket=next->ticket;music_.accepted=0;
  queued_.store(nullptr,std::memory_order_release);
  next->state.store(Retired,std::memory_order_release);
  next=nullptr;
 }
 if(!active_&&stop>music_.stopped)music_.stopped=stop;
 // Tempo changes are admitted before the Program preview, never halfway
 // through a buffer whose Pads/WAV/metronome already used the old map.
 if(next&&next->replacement&&next->tempo_only&&!cancel){
  if(!active_||music_.fault){music_.ticket=next->ticket;music_.accepted=0;queued_.store(nullptr,std::memory_order_release);next->state.store(Retired,std::memory_order_release);}
  next=nullptr;
 }
 if(next&&next->replacement&&!cancel){
  bool valid=active_&&admitted&&epoch==executor_.epoch&&rate==executor_.rate&&frames&&frames<=8192&&
      !music_.fault&&stop<=music_.stopped&&active_->plan->receipt()==next->previous_receipt;
  if(valid){
   ArrangeExecutorStorage storage;storage.voices=next->voices.data();storage.voice_capacity=next->voices.size();
   storage.pending=next->pending.data();storage.pending_capacity=next->pending.size();storage.sampler=next->sampler.data();storage.sampler_capacity=next->sampler.size();
   if(arrange_executor_replace(executor_,next->plan->timeline(),next->plan->events(),storage,next->mapping.data(),next->mapping.size())){
    active_->state.store(Retired,std::memory_order_release);active_=next;active_->state.store(Active,std::memory_order_release);
    music_.ticket=next->ticket;music_.accepted=1;music_.receipt=next->plan->receipt();queued_.store(nullptr,std::memory_order_release);next=nullptr;
   }
   // Retry cancellations after this buffer's renderer acknowledges Off.
  }else{
   music_.ticket=next->ticket;music_.accepted=0;queued_.store(nullptr,std::memory_order_release);
   next->state.store(Retired,std::memory_order_release);next=nullptr;
  }
 }
 if(next&&!active_){
  const auto&p=*next->plan;
  if(!admitted||!backend.on||!backend.off||!backend.kill||!backend.drained||
     p.timeline().epoch!=epoch||p.timeline().rate!=rate||!frames||frames>8192){
   // Refuse the queued Start without acquiring native ownership.
   music_.ticket=next->ticket;music_.accepted=0;music_.fault=1;
   queued_.store(nullptr,std::memory_order_release);next->state.store(Retired,std::memory_order_release);
   publish();return false;
  }
  ArrangeExecutorStorage storage;
  storage.voices=next->voices.data();storage.voice_capacity=next->voices.size();
  storage.pending=next->pending.data();storage.pending_capacity=next->pending.size();
  storage.sampler=next->sampler.data();storage.sampler_capacity=next->sampler.size();
  const bool ok=arrange_executor_start(executor_,p.timeline(),p.events(),storage,backend,context,p.start());
  music_.ticket=next->ticket;music_.epoch=epoch;music_.accepted=ok;music_.fault=!ok;music_.frame=0;music_.lap=0;music_.receipt=p.receipt();
  queued_.store(nullptr,std::memory_order_release);
  if(!ok){next->state.store(Retired,std::memory_order_release);publish();return false;}
  active_=next;active_->state.store(Active,std::memory_order_release);music_.state=1;
 }
 if(!active_){publish();return false;}
 if(!arrange_executor_process(executor_,epoch,rate,frames,out)){
  music_.state=2;music_.fault=executor_.faulted;publish();return false;
 }
 music_.frame=executor_.timeline.frames;music_.lap=out.next_lap;music_.tick=double(out.next_tick);music_.bpm=double(out.next_bpm);
 music_.state=out.ended?2:1;publish();return true;
}
}
