#include "src/arrange_playback_plan.h"
#include "src/pattern_tools.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
using namespace am_pattern;
static step_event note(int64_t at){step_event e{};e.type=3;e.time=at;float v=.7f;int64_t gate=480;memcpy(e.data,&v,4);memcpy(e.data+24,&gate,8);e.data[32]=0;e.data[34]=100;return e;}
int main(){
 pt_init(0x100000); /* zero choice masks: no native getter is invoked */
 pt_reset();pt_expect_epoch(0);int map[128];for(int i=0;i<128;++i)map[i]=i;
 step_event notes[]={note(0),note(960)};uint64_t clip=0;
 if(!pt_arr_add_sequence_copy_tempo(0,0,0,notes,2,3840,"program",map,160,&clip)){fprintf(stderr,"Store fixture: %s\n",pt_error());return 1;}
 am_arrange_tempo_point curve[]={{0,120,AM_TEMPO_LINEAR},{960,180,AM_TEMPO_STEP},{1920,90,AM_TEMPO_STEP}};
 assert(pt_arr_tempo_set(curve,3,pt_epoch(),pt_serial()));
 const auto receipt=pt_serial();std::unique_ptr<ArrangePlaybackPlan> plan;
 assert(prepare_current_arrange_playback(0,0,0,44100,0,77,plan));
 assert(pt_serial()==receipt&&plan->receipt()==receipt&&plan->events().events.size()==2);
 assert(plan->events().targets[0].program_key=="program");
 long double bpm;assert(am_arrange_prepared_bpm(&plan->timeline().tempo,480,&bpm)&&bpm==150);
 auto*old=plan.get();assert(!prepare_current_arrange_playback(3840,1920,0,44100,1,77,plan)&&plan.get()==old&&pt_serial()==receipt);
 assert(!prepare_current_arrange_playback(0,3840,4000,44100,1,77,plan)&&plan.get()==old);
 assert(prepare_current_arrange_playback(960,3840,1920,44100,1,77,plan));
 assert(plan->timeline().from==960&&plan->timeline().to==3840&&plan->start()==1920);
 am_arrange_timeline_transport transport{};assert(am_arrange_timeline_start(&transport,&plan->timeline(),plan->start()));
 am_arrange_timeline_span span{};assert(am_arrange_timeline_advance(&transport,pt_epoch(),44100,128,&span)&&span.tick==1920&&span.bpm==90);
 /* The compiled snapshot owns its map and events through later Store edits. */
 assert(pt_arr_tempo_set(nullptr,0,pt_epoch(),pt_serial()));
 assert(am_arrange_prepared_bpm(&plan->timeline().tempo,480,&bpm)&&bpm==150);
 std::unique_ptr<ArrangePlaybackPlan> legacy;assert(prepare_current_arrange_playback(0,0,0,48000,0,87.5,legacy));
 assert(am_arrange_prepared_bpm(&legacy->timeline().tempo,480,&bpm)&&bpm==87.5);
 /* Long, mixed-instrument source: no Seq128/native bars are involved. */
 PreparedArrangement source{};source.project_epoch=17;source.arrangement_revision=2;source.library_revision=3;source.length=1000000;
 InstrumentTarget synth{};synth.synth_track=77;synth.source_note=60;source.targets.push_back(synth);
 ScheduledNote n{};n.native=note(999000);n.track=1;n.clip=2;n.pattern=3;n.event=4;n.target=0;source.notes.push_back(n);
 am_arrange_tempo_point constant[]={{0,120,AM_TEMPO_STEP}};
 assert(prepare_arrange_playback(source,constant,1,42,0,0,0,48000,0,plan));
 assert(plan->timeline().to==1000000&&plan->events().targets[0].synth_track==77);
 source.notes.clear();source.targets.clear();constant[0].bpm=999;
 assert(plan->events().events.size()==1&&plan->events().targets[0].synth_track==77);
 assert(am_arrange_prepared_bpm(&plan->timeline().tempo,999000,&bpm)&&bpm==120);
 puts("PASS independent playback preparation: real Pattern Store -> owned tempo/events/instrument IDs; no native Song/Sequence or Store writes; curve precedence, invalid preparation preserves previous plan, full Loop/Continue window, immutable snapshot, legacy BPM, 1000000-tick song");
}
