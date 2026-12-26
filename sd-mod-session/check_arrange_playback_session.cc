#include "src/arrange_playback_session.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
#include <cmath>
#include <thread>
#include <chrono>
using namespace am_pattern;
static thread_local bool music_thread;
void*operator new(std::size_t n){assert(!music_thread);if(void*p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{assert(!music_thread);std::free(p);}
void operator delete(void*p,std::size_t)noexcept{assert(!music_thread);std::free(p);}
struct Backend {unsigned ons=0,offs=0,kills=0,live=0,calls=0;bool retry=false;unsigned offset=999;std::uint64_t base_frame=0,off_frame=0;};
static bool on(void*p,const InstrumentTarget&,const IndependentEvent&,std::uint64_t id,unsigned offset,SamplerVoiceCollector collect,void*c){
 auto&b=*static_cast<Backend*>(p);++b.calls;++b.ons;++b.live;b.offset=offset;return collect(c,{1,std::uintptr_t(id),id});
}
static SamplerOffResult off(void*p,const SamplerVoiceToken&,unsigned offset){auto&b=*static_cast<Backend*>(p);++b.calls;++b.offs;b.off_frame=b.base_frame+offset;--b.live;return SamplerOffResult::Retired;}
static SamplerOffResult kill(void*p,const SamplerVoiceToken&,unsigned){auto&b=*static_cast<Backend*>(p);++b.calls;++b.kills;if(b.retry)return SamplerOffResult::Retry;--b.live;return SamplerOffResult::Retired;}
static bool drained(void*p){auto&b=*static_cast<Backend*>(p);++b.calls;return !b.live;}
static SamplerMultiBackend backend(){SamplerMultiBackend b;b.on=on;b.off=off;b.kill=kill;b.drained=drained;return b;}
static std::unique_ptr<ArrangePlaybackPlan>plan(std::int64_t start=0,bool loop=false){
 PreparedArrangement p;p.project_epoch=1;p.arrangement_revision=1;p.library_revision=1;p.length=3840;
 InstrumentTarget target;target.program_key="fixture";target.pad=3;target.source_note=3;p.targets.push_back(target);
 for(std::int64_t tick:{0,960,1920,2880}){
  ScheduledNote n;n.track=n.clip=n.pattern=n.event=1;n.native.time=tick;n.native.type=3;
  float v=.8f;std::memcpy(n.native.data,&v,4);std::int64_t gate=960;std::memcpy(n.native.data+24,&gate,8);
  n.native.data[32]=3;n.native.data[34]=100;p.notes.push_back(n);
 }
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
 std::unique_ptr<ArrangePlaybackPlan>out;assert(prepare_arrange_playback(p,tempo,2,1,loop?960:0,3840,start,44100,loop,out));return out;
}
static bool process(ArrangePlaybackSession&s,Backend&b,std::uint64_t epoch=1,bool admitted=true,unsigned frames=128,unsigned rate=44100){
 am_arrange_timeline_span span;PlaybackSessionSnapshot previous;s.read(previous);b.base_frame=previous.frame;music_thread=true;bool result=s.process(epoch,rate,frames,admitted,backend(),&b,span);music_thread=false;return result;
}
static PlaybackSessionSnapshot read(ArrangePlaybackSession&s){PlaybackSessionSnapshot v;assert(s.read(v));return v;}
static std::unique_ptr<ArrangePlaybackPlan>contents(unsigned revision,bool remove=false,int length=3840,bool reindexed=false,double bpm=120){
 PreparedArrangement p;p.project_epoch=1;p.arrangement_revision=revision;p.library_revision=revision;p.length=length;
 InstrumentTarget target;target.program_key="fixture";target.pad=3;target.source_note=3;p.targets.push_back(target);
 for(std::int64_t tick:{0,960,1920,2880}){
  if(remove&&tick==0)continue;
  ScheduledNote n;n.track=1;n.clip=1;n.pattern=reindexed?42:1;n.event=(reindexed?100:1)+(unsigned)(tick/960);n.native.time=tick;n.native.type=3;
  float v=.8f;std::memcpy(n.native.data,&v,4);std::int64_t gate=960;std::memcpy(n.native.data+24,&gate,8);
  n.native.data[32]=3;n.native.data[34]=100;p.notes.push_back(n);
 }
 am_arrange_tempo_point tempo[]={{0,bpm,AM_TEMPO_STEP}};
 std::unique_ptr<ArrangePlaybackPlan>out;assert(prepare_arrange_playback(p,tempo,1,revision,0,length,0,44100,1,out));return out;
}
int main(){
 {
  ArrangePlaybackSession live;Backend b;auto p=contents(1);assert(live.start(p,32,32,32)&&process(live,b));
  p=contents(2,false,3840,false,240);assert(live.replace(p));auto before=read(live);
  // A late publication waits for next before-Program admission, rather than changing one half of a PCM buffer.
  assert(process(live,b)&&read(live).receipt==1);before=read(live);auto calls=b.calls;
  music_thread=true;assert(live.prepare_tempo(1,44100,128));music_thread=false;
  assert(b.calls==calls&&read(live).frame==before.frame&&read(live).tick==before.tick);
  assert(process(live,b));auto after=read(live);assert(after.receipt==2&&after.frame==before.frame+128&&fabs(after.tick-before.tick-128.*240.*960./(60.*44100.))<1e-7&&b.ons==1&&!b.offs&&!b.kills);
  auto expected=(std::uint64_t)ceil(before.frame+(960.-before.tick)*60.*44100./(240.*960.)-1e-7);
  for(unsigned n=0;n<200&&!b.offs;++n){assert(process(live,b));}
  assert(b.offs==1&&b.off_frame==expected&&b.ons==2);
  live.collect();p=contents(3,false,3840,false,90);assert(live.replace(p));auto stop=live.stop();music_thread=true;assert(!live.prepare_tempo(1,44100,128));music_thread=false;
  assert(!process(live,b)&&read(live).stopped==stop&&live.quiescent()&&!b.live);live.collect();
  puts("PASS live tempo: before-Program boundary, held gate retimed, tick/lap/frame preserved, future onset once, no native call/allocation on map handoff; Stop wins");
 }

 {
  ArrangePlaybackSession live;Backend b;auto p=contents(1);assert(live.start(p,32,32,32));assert(process(live,b));
  auto before=read(live);assert(b.ons==1&&b.live==1);
  p=contents(2,false,7680,true);auto ticket=live.replace(p);assert(ticket&&!p);assert(process(live,b));
  auto after=read(live);assert(after.receipt==2&&after.ticket==ticket&&after.frame==before.frame+128&&after.tick>before.tick&&b.ons==1&&!b.kills&&!b.offs&&b.live==1);
  live.collect();p=contents(3,true,7680);ticket=live.replace(p);assert(ticket);b.retry=true;
  before=read(live);assert(process(live,b));assert(read(live).receipt==2&&read(live).frame==before.frame+128&&b.live==1);
  b.retry=false;assert(process(live,b));assert(read(live).receipt==3&&!b.live&&b.ons==1);live.collect();
  p=contents(4,false,7680);assert(live.replace(p));assert(process(live,b));assert(!b.live&&b.ons==1); // no duplicate/chase of an old onset
  for(unsigned i=0;i<200;++i)assert(process(live,b));
  assert(b.ons>=2); // next new onset is audible
  live.collect();p=contents(5);assert(live.replace(p));auto stop=live.stop();assert(!process(live,b));
  assert(read(live).stopped==stop&&live.quiescent()&&!b.live);live.collect();
  puts("PASS live content replacement: current gate retained across shared-pattern clone/event renumbering, end grows, deleted voice cancelled with retry, Undo has no duplicate past onset, future events sound, frame/clock continuous, Stop wins, zero RT allocation/free");
 }
 ArrangePlaybackSession s;Backend b;
 for(unsigned run=0;run<6;++run){
  auto p=plan();auto start=s.start(p,32,32,32);assert(start&&!p);assert(process(s,b)&&b.offset==0);
  auto v=read(s);assert(v.ticket==start&&v.accepted&&v.state==1&&v.tick>0);
  auto stop=s.stop();b.retry=true;auto calls=b.calls;assert(!process(s,b));assert(b.calls>calls&&read(s).stopped<stop&&!s.quiescent());
  // Neither missing admission nor a changed project may dereference old voices.
  calls=b.calls;assert(!process(s,b,2));assert(!process(s,b,1,false));assert(b.calls==calls);
  b.retry=false;assert(!process(s,b));assert(read(s).stopped==stop&&s.quiescent()&&!b.live);s.collect();
 }
 // A newer Start cannot free an old plan while asynchronous voices are alive.
 auto p=plan();assert(s.start(p,32,32,32));assert(process(s,b));auto replacement=plan(1920,true);auto t=s.start(replacement,32,32,32);assert(t&&!replacement);
 auto retained=plan();assert(!s.start(retained)&&retained);b.retry=true;assert(!process(s,b));assert(read(s).ticket<t);s.collect();
 b.retry=false;assert(process(s,b));auto v=read(s);assert(v.ticket==t&&v.accepted&&v.bpm==90&&v.tick>=1920);
 // Continue at 1920 keeps full [960,3840) loop on following laps.
 for(unsigned n=0;n<2000;++n)assert(process(s,b,1,true,n&1?37:128));
 v=read(s);assert(v.state==1&&v.tick>=960&&v.tick<3840);
 auto stop=s.stop();assert(!process(s,b));assert(read(s).stopped==stop&&s.quiescent());s.collect();
 // Stop also cancels a queued Start, without ever entering its backend.
 p=plan();t=s.start(p);stop=s.stop();auto calls=b.calls;assert(!process(s,b));assert(b.calls==calls&&read(s).ticket==t&&!read(s).accepted&&read(s).stopped==stop);s.collect();
 // A stale Start never borrows native objects or starts the wrong project.
 p=plan();t=s.start(p);calls=b.calls;assert(!process(s,b,2));assert(b.calls==calls&&read(s).ticket==t&&!read(s).accepted&&s.quiescent());s.collect();
 // Rate changes do not authorize releases using the changed backend context.
 p=plan();assert(s.start(p));assert(process(s,b));stop=s.stop();calls=b.calls;assert(!process(s,b,1,true,128,48000));assert(b.calls==calls&&read(s).stopped<stop);
 assert(!process(s,b));assert(read(s).stopped==stop&&s.quiescent());s.collect();
 // A backend without explicit drain proof cannot accept a Start.
 p=plan();t=s.start(p);auto incomplete=backend();incomplete.drained=nullptr;
 am_arrange_timeline_span span;calls=b.calls;music_thread=true;assert(!s.process(1,44100,128,true,incomplete,&b,span));music_thread=false;
 assert(b.calls==calls&&!read(s).accepted&&s.quiescent());s.collect();
 // Actual SPSC owners race publication/reclamation, never sharing plan access.
 ArrangePlaybackSession concurrent;Backend concurrent_backend;std::atomic<bool>done{false};
 std::thread consumer([&]{while(!done.load(std::memory_order_acquire)){process(concurrent,concurrent_backend);std::this_thread::yield();}});
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
 auto wait=[&](std::uint64_t ticket,bool stopped){for(;;){PlaybackSessionSnapshot snapshot;if(concurrent.read(snapshot)&&(stopped?snapshot.stopped>=ticket:snapshot.ticket>=ticket))break;assert(std::chrono::steady_clock::now()<deadline);std::this_thread::yield();}};
 for(unsigned n=0;n<64;++n){p=plan();auto start=concurrent.start(p,32,32,32);assert(start);wait(start,false);auto stop=concurrent.stop();wait(stop,true);concurrent.collect();}
 done.store(true,std::memory_order_release);consumer.join();assert(concurrent.quiescent()&&!concurrent_backend.live);concurrent.collect();
 puts("PASS playback session: owned plans through retry/drain, six starts, exact first frame, Loop/Continue and curve, replacement after drain, priority Stop, stale epoch/rate/admission refusal, no allocation/free on music owner");
}
