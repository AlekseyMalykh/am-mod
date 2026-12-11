#include "src/arrange_pad_backend.h"
#include "src/arrange_pad_native.h"
#include "src/arrange_playback_session.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cmath>
using namespace am_pattern;
extern "C" {
void check_pad_native_init(const char*,std::uintptr_t*,void**);
void check_pad_native_tick(void);
unsigned check_pad_native_count(void),check_pad_native_ons(void),check_pad_native_offs(void),check_pad_native_offset(void);
const void*check_pad_native_command(void);
}
static bool collect(void*p,const SamplerVoiceToken&t){*static_cast<SamplerVoiceToken*>(p)=t;return true;}
static InstrumentTarget target(){InstrumentTarget t;t.program_key="program";t.pad=t.source_note=60;return t;}
static IndependentEvent note(int64_t at=0){IndependentEvent e;e.note.native.type=3;e.note.native.time=at;e.note.native.data[32]=60;e.note.native.data[34]=100;float velocity=.75f;int64_t gate=240;std::memcpy(e.note.native.data,&velocity,4);std::memcpy(e.note.native.data+24,&gate,8);e.note.target=0;e.note.track=e.note.clip=e.note.pattern=e.note.event=1;return e;}
int main(int argc,char**argv){
 assert(argc==2);std::uintptr_t image;void*program;check_pad_native_init(argv[1],&image,&program);
 ArrangePadBackend pads;am_arrange_pad_observer_bind(&pads);assert(pads.configure(1,"program"));
 ArrangePadNativeView native;native.image=image;native.program=program;native.frames=128;ArrangePadView view;assert(arrange_pad_native_view(native,view));
 SamplerVoiceToken a,b;auto ops=pads.backend();assert(!ops.on(&pads,target(),note(),1,96,collect,&a)); // no borrowed render view
 assert(pads.enter(view));assert(ops.on(&pads,target(),note(),1,96,collect,&a));assert(check_pad_native_count()==1&&check_pad_native_offset()==96);
 auto*c=static_cast<const unsigned char*>(check_pad_native_command());assert(c[0]==60);float neutral;std::memcpy(&neutral,c+32,4);assert(neutral==.5f);std::memcpy(&neutral,c+36,4);assert(neutral==.5f);
 assert(ops.on(&pads,target(),note(),2,37,collect,&b));assert(check_pad_native_count()==2&&a.voice!=b.voice);
 assert(ops.off(&pads,a,37)==SamplerOffResult::Releasing);check_pad_native_tick();assert(check_pad_native_count()==1&&ops.off(&pads,a,0)==SamplerOffResult::Retired);
 assert(ops.kill(&pads,b,0)==SamplerOffResult::Releasing);assert(ops.kill(&pads,b,0)==SamplerOffResult::Releasing);check_pad_native_tick();assert(ops.drained(&pads));pads.leave();
 // Same native address is reused: a stale Off cannot release the new voice.
 assert(pads.enter(view));assert(ops.on(&pads,target(),note(),3,0,collect,&b));assert(ops.off(&pads,a,0)==SamplerOffResult::Retired&&check_pad_native_count()==1);assert(ops.kill(&pads,b,0)==SamplerOffResult::Releasing);check_pad_native_tick();pads.leave();
 // Actual Session clock/gates -> real Program MIDI mapping and native Voice
 // Release/Fade. Only allocator/sample DSP and external MIDI service are fixtures.
 PreparedArrangement source;source.project_epoch=source.arrangement_revision=source.library_revision=1;source.length=1920;source.targets.push_back(target());
 for(int64_t at:{0,960,1440})source.notes.push_back(note(at).note);
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};
 ArrangePlaybackSession session;
 for(unsigned run=0;run<6;++run){
  std::unique_ptr<ArrangePlaybackPlan>plan;assert(prepare_arrange_playback(source,tempo,2,1,960,1920,1440,44100,1,plan));assert(pads.supports(plan->events()));assert(session.start(plan,64,256,256));
  uint64_t frame=0;unsigned ons=check_pad_native_ons();uint64_t entries[3]={};unsigned captured=0;
  for(unsigned block=0;block<600;++block){unsigned n=block&1?37:128;native.frames=n;assert(arrange_pad_native_view(native,view)&&pads.enter(view));am_arrange_timeline_span span;
   unsigned before=check_pad_native_ons();assert(session.process(1,44100,n,true,ops,&pads,span));if(check_pad_native_ons()>before&&captured<3)entries[captured++]=frame+check_pad_native_offset();
   check_pad_native_tick();pads.leave();frame+=n;
  }
  assert(check_pad_native_ons()>=ons+3&&captured==3&&entries[0]==0&&entries[1]==14700&&entries[2]==29400);
  auto ticket=session.stop();for(unsigned k=0;k<8&&!session.quiescent();++k){native.frames=128;assert(arrange_pad_native_view(native,view)&&pads.enter(view));am_arrange_timeline_span span;session.process(1,44100,128,true,ops,&pads,span);check_pad_native_tick();pads.leave();}
  PlaybackSessionSnapshot snap;assert(session.read(snap)&&snap.stopped==ticket&&session.quiescent());session.collect();
 }
 am_arrange_pad_observer_bind(nullptr);
 puts("PASS render-owned Pads: real stock28701b0 mapping/command path and real221abc0/221af60 release/fade, exact offsets96/37, distinct unisons and stale Off after address reuse, six Session Stop/Play, Linear map, Continue full Loop frames0/14700/29400; no Track/Seq128/model lease; allocator/sample DSP and MIDI output service are fixtures; physical Pad PCM acceptance pending");
}
