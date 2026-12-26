#include "src/arrange_synth_backend.h"
#include "src/arrange_playback_session.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <new>
using namespace am_pattern;
static thread_local bool realtime;
void*operator new(std::size_t n){assert(!realtime);if(void*p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{assert(!realtime);std::free(p);}
void operator delete(void*p,std::size_t)noexcept{assert(!realtime);std::free(p);}
extern "C" {
void check_synth_trace_begin(uint64_t);
void check_synth_trace_reset(void);
unsigned check_synth_ons(void),check_synth_offs(void),check_synth_failures(void);
unsigned check_synth_on_note(unsigned);
uint64_t check_synth_on_frame(unsigned),check_synth_off_frame(unsigned);
void check_synth_reset(unsigned),check_synth_fill(unsigned),check_synth_invalidate_on(void);
unsigned check_synth_sounding(unsigned,unsigned);
}
static bool binding_valid=true;
extern "C" void check_invalidate_synth_binding(void){binding_valid=false;}
static bool valid(void*,std::uint64_t epoch,const ArrangeSynthBinding&b){return binding_valid&&epoch==1&&b.revision==1&&((b.id==77&&b.slot==1)||(b.id==78&&b.slot==2));}
static ArrangeSynthBinding binding(){ArrangeSynthBinding b;b.id=77;b.revision=1;b.slot=1;b.transpose=7;return b;}
static IndependentEvent event(){IndependentEvent e;e.note.native.type=3;float velocity=.8f;std::memcpy(e.note.native.data,&velocity,4);std::int64_t gate=240;std::memcpy(e.note.native.data+24,&gate,8);e.note.native.data[32]=3;e.note.native.data[34]=100;return e;}
static InstrumentTarget target(){InstrumentTarget t;t.synth_track=77;return t;}
static bool collect(void*p,const SamplerVoiceToken&t){*static_cast<SamplerVoiceToken*>(p)=t;return true;}
static SamplerVoiceToken launch(ArrangeSynthBackend&s,unsigned offset,std::uint64_t id=77){SamplerVoiceToken t;auto b=s.backend();auto dest=target();dest.synth_track=id;realtime=true;assert(b.on(&s,dest,event(),1,offset,collect,&t));realtime=false;return t;}
static double render(ArrangeSynthBackend&s,unsigned frames=128,unsigned silent=0,unsigned slot=1){float l[128]={0},r[128]={0};assert(frames<=128);realtime=true;assert(s.render(slot,l,r,frames));realtime=false;double energy=0;for(unsigned i=0;i<frames;++i){assert(std::isfinite(l[i])&&std::isfinite(r[i]));if(i<silent)assert(l[i]==0&&r[i]==0);energy+=std::fabs(l[i])+std::fabs(r[i]);}return energy;}
static void setup(ArrangeSynthBackend&s){check_synth_reset(1);check_synth_trace_reset();binding_valid=true;auto b=binding();assert(s.configure(1,&b,1,valid,nullptr));}
static bool resolve_new(void*,std::uint64_t epoch,std::uint64_t id,ArrangeSynthBinding&out){if(epoch!=1||id!=77)return false;out=binding();return true;}
static void check_new_route(void){
 ArrangeSynthBackend s;check_synth_reset(1);check_synth_trace_reset();binding_valid=true;auto empty=binding();assert(s.configure(1,&empty,0,valid,nullptr));s.resolver(resolve_new,nullptr);assert(!s.bound(1));assert(s.begin(1,128));auto a=launch(s,37);assert(s.bound(1)&&render(s,128,37)>0&&check_synth_ons()==1);assert(s.begin(1,128));assert(s.backend().kill(&s,a,0)!=SamplerOffResult::Retired);render(s);assert(s.backend().drained(&s));
 puts("PASS first Loop Synth route: new shared binding admitted without restart, actual PCM at frame37, exact owned Stop, no real-time allocation");
}
static void check_direct(void){
 ArrangeSynthBackend s;setup(s);assert(!s.begin(1,128,48000)&&!s.begin(2,128));assert(s.begin(1,128));auto a=launch(s,96);assert(check_synth_ons()==0);assert(render(s,128,96)>0);assert(check_synth_on_frame(0)==96&&check_synth_on_note(0)==67&&check_synth_sounding(1,0)==1);
 auto ops=s.backend();assert(s.begin(1,128));check_synth_trace_begin(128);assert(ops.off(&s,a,37)==SamplerOffResult::Releasing);assert(!ops.drained(&s));render(s);assert(check_synth_off_frame(0)==165&&ops.drained(&s));
 assert(ops.off(&s,a,0)==SamplerOffResult::Retired);
 setup(s);am_synth_handle preview{};assert(am_synth_instance_preview_on(1,67,100,&preview));
 assert(s.begin(1,128));a=launch(s,16);auto b=launch(s,32);render(s);assert(check_synth_sounding(1,0)==2&&check_synth_sounding(1,1)==1);
 assert(s.begin(1,128));assert(ops.off(&s,a,41)==SamplerOffResult::Releasing);render(s);assert(check_synth_sounding(1,0)==1&&check_synth_sounding(1,1)==1);
 assert(s.begin(1,128));auto c=launch(s,12);assert(c.voice==a.voice&&c.generation!=a.generation);assert(ops.off(&s,a,24)==SamplerOffResult::Retired);render(s);assert(check_synth_sounding(1,0)==2);
 assert(s.begin(1,128));assert(ops.kill(&s,b,0)!=SamplerOffResult::Retired);assert(ops.kill(&s,c,0)!=SamplerOffResult::Retired);assert(!ops.drained(&s));render(s);assert(ops.kill(&s,b,0)==SamplerOffResult::Retired&&ops.drained(&s));assert(check_synth_sounding(1,1)==1);
 setup(s);assert(s.begin(1,128));a=launch(s,96);assert(ops.kill(&s,a,0)==SamplerOffResult::Retired);assert(render(s)==0&&check_synth_ons()==0);
 setup(s);assert(s.begin(1,128));a=launch(s,96);assert(s.begin(1,128));assert(!s.healthy()&&ops.drained(&s));assert(render(s)==0&&check_synth_ons()==0);
 setup(s);assert(s.begin(1,128));a=launch(s,0);check_synth_fill(1);assert(render(s)==0&&!s.healthy()&&ops.drained(&s)&&check_synth_failures()==1);
 setup(s);assert(s.begin(1,128));a=launch(s,0);render(s);assert(s.begin(1,128));assert(ops.off(&s,a,0)==SamplerOffResult::Releasing);check_synth_fill(1);render(s);assert(!s.healthy()&&!ops.drained(&s));
 assert(s.begin(1,128));assert(ops.kill(&s,a,0)!=SamplerOffResult::Retired);render(s);assert(ops.drained(&s));
 setup(s);assert(s.begin(1,128));a=launch(s,96);binding_valid=false;assert(render(s)==0&&!s.healthy()&&ops.drained(&s)&&check_synth_ons()==0);
 setup(s);assert(s.begin(1,128));a=launch(s,96);check_synth_invalidate_on();assert(render(s)==0&&!s.healthy()&&ops.drained(&s));
 check_synth_reset(1);check_synth_reset(2);binding_valid=true;ArrangeSynthBinding two[]={binding(),binding()};two[1].id=78;two[1].slot=2;two[1].transpose=-5;assert(s.configure(1,two,2,valid,nullptr));check_synth_trace_reset();
 assert(s.begin(1,128));a=launch(s,13);b=launch(s,97,78);assert(render(s,128,13)>0&&render(s,128,97,2)>0);assert(check_synth_on_note(0)==67&&check_synth_on_note(1)==55);assert(check_synth_sounding(1,0)==1&&check_synth_sounding(2,0)==1);
 assert(s.begin(1,128));assert(ops.kill(&s,a,0)!=SamplerOffResult::Retired);assert(ops.kill(&s,b,0)!=SamplerOffResult::Retired);render(s);render(s,128,0,2);assert(ops.drained(&s));check_synth_reset(2);
 check_synth_reset(1);
 puts("PASS timed Synth DSP: real PCM starts at frame96; Off at37; unisons and preview isolated, async Stop/drain, queued On cancellation, skipped render refusal, queue-full and route replacement rollback; no native Track or Seq128");
}
static std::unique_ptr<ArrangePlaybackPlan>plan(bool looping=false){
 PreparedArrangement p;p.project_epoch=p.arrangement_revision=p.library_revision=1;p.length=1920;p.targets.push_back(target());
 for(std::int64_t at:{0,960,1440}){ScheduledNote n=event().note;n.track=n.clip=n.pattern=n.event=1;n.native.time=at;p.notes.push_back(n);}
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};
 std::unique_ptr<ArrangePlaybackPlan>out;assert(prepare_arrange_playback(p,tempo,2,1,looping?960:0,1920,looping?1440:0,44100,looping,out));return out;
}
static void check_session(void){
 ArrangeSynthBackend synth;setup(synth);ArrangePlaybackSession session;auto p=plan();assert(synth.supports(p->events()));IndependentEventPlan unsupported=p->events();unsupported.targets[0].synth_track=0;assert(!synth.supports(unsupported));assert(session.start(p,32,32,32));
 std::uint64_t frame=0;double energy=0;
 for(unsigned block=0;block<900;++block){unsigned n=block&1?37:128;assert(synth.begin(1,n));check_synth_trace_begin(frame);am_arrange_timeline_span span;
  realtime=true;session.process(1,44100,n,true,synth.backend(),&synth,span);realtime=false;energy+=render(synth,n);frame+=n;
 }
 assert(energy>0&&check_synth_ons()==3&&check_synth_offs()==3&&session.quiescent());
 const auto second=(std::uint64_t)std::ceil(-2*std::log(.75)*44100);
 const auto first_off=(std::uint64_t)std::ceil(-2*std::log(.9375)*44100);
 assert(check_synth_on_frame(0)==0&&check_synth_on_frame(1)==second);
 assert(check_synth_off_frame(0)==first_off);
 session.collect();
 for(unsigned run=0;run<6;++run){
  setup(synth);p=plan(true);assert(session.start(p,32,32,32));frame=0;
  for(unsigned block=0;block<600;++block){unsigned n=block&1?37:128;assert(synth.begin(1,n));check_synth_trace_begin(frame);am_arrange_timeline_span span;
   realtime=true;assert(session.process(1,44100,n,true,synth.backend(),&synth,span));realtime=false;render(synth,n);frame+=n;
  }
  assert(check_synth_ons()>=3&&check_synth_on_frame(0)==0&&check_synth_on_frame(1)==14700&&check_synth_on_frame(2)==29400);
  auto ticket=session.stop();for(unsigned k=0;k<8&&!session.quiescent();++k){assert(synth.begin(1,128));check_synth_trace_begin(frame);am_arrange_timeline_span span;realtime=true;session.process(1,44100,128,true,synth.backend(),&synth,span);realtime=false;render(synth);frame+=128;}
  PlaybackSessionSnapshot v;assert(session.read(v)&&v.stopped==ticket&&session.quiescent());session.collect();
 }
 puts("PASS independent Session -> actual Synth PCM: analytic Linear onset/gate times, 37/128 buffers, six repeat starts, full Loop after Continue, exact14700/29400-frame entries, Stop acknowledgement after render; no allocations/frees on music/render owner");
}
int main(){check_new_route();check_direct();check_session();}
