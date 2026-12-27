#include "src/external_plugin_runtime.h"
#include "src/external_plugin_skin.h"
#include "src/mixer_model.h"
#include "src/external_plugin_ui.h"
#include "src/synth.h"
#include "src/synth_tracks.h"
#include "src/mixer_control.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>
static std::string read(const char*path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
static std::string author_header;
extern "C" void external_test_image_fail_once();
static int instance_pointer(void*user,void*instance,void*skin,const float*,unsigned count){
 assert(instance&&skin&&count==50);assert(static_cast<am_external::Skin*>(skin)->page_count()==5);*static_cast<void**>(user)=instance;return 1;
}
static int retained_policy=2;
extern "C" int pt_arr_synth_retained(uint64_t id){return retained_policy==2?-1:retained_policy==1||!id||id==8;}
static int offline_instance_pointer(void*user,void*instance,void*,const float*,unsigned){assert(instance);*static_cast<void**>(user)=instance;return 1;}
static void check_all_pages(uint64_t ref,unsigned count){
 unsigned current,total;assert(am_external_ui_page_info(ref,&current,&total)&&total>0&&current>=1&&current<=total);
 std::vector<bool>seen(count,false);unsigned first=current;
 for(unsigned page=0;page<total;++page){
  for(int shift=0;shift<2;++shift){unsigned controls[3];assert(am_external_ui_controls(ref,shift,controls));for(unsigned k:controls)if(k<count)seen[k]=true;}
  assert(am_external_ui_step(ref,1,0));
 }
 assert(am_external_ui_page_info(ref,&current,&total)&&current==first);
 for(unsigned k=0;k<count;++k)assert(seen[k]);
 assert(am_external_ui_step(ref,-1,0));unsigned reverse;assert(am_external_ui_page_info(ref,&reverse,&total));assert(reverse==(first==1?total:first-1));assert(am_external_ui_step(ref,1,0));
}
int main(int argc,char**argv){
 if(argc==8&&!std::strcmp(argv[1],"--restore-delayed")){
  auto state=read(argv[2]),model=read(argv[3]);assert(am_external_project_decode(state.data(),state.size()));
  mixer_project project{};assert(mixer_decode(model.data(),model.size(),&project)==MIXER_OK);
  am_external::CatalogOptions options;options.card_root=argv[4];options.cache_root=argv[5];options.probe={"qemu-aarch64","-L",argv[7],argv[6]};
  assert(am_external::start_catalog(options)&&am_external_scan_status()==1);
  assert(!fx_program_prepare(&project.track[0].fx,44100,nullptr)); // retry, never seed a permanent empty processor
  for(unsigned wait=0;wait<4000&&am_external_scan_status()==1;++wait){am_external_tick();std::this_thread::sleep_for(std::chrono::milliseconds(5));}
  assert(am_external_scan_status()==2&&am_external_stage_available(project.track[0].fx.stage[0].external_state));
  auto*p=fx_program_prepare(&project.track[0].fx,44100,nullptr);assert(p);void*instance=nullptr;
  assert(am_external_fx_with_ui(project.track[0].fx.stage[0].external_state,&instance,instance_pointer)&&instance);
  float pcm[512];for(float&v:pcm)v=.1f;fx_program_process(p,pcm,256);for(float v:pcm)assert(std::isfinite(v));
  fx_program_destroy(p);std::puts("PASS saved project before catalog publication: preparation retries, real processor and skin load without Chain Bypass");return 0;
 }
 if(argc==4&&!std::strcmp(argv[1],"--restore")){
  auto state=read(argv[2]),model=read(argv[3]);assert(am_external_project_decode(state.data(),state.size()));mixer_project project{};
  assert(mixer_decode(model.data(),model.size(),&project)==MIXER_OK);auto&stage=project.track[0].fx.stage[0];
  assert(stage.kind==FX_STAGE_EXTERNAL&&!am_external_stage_available(stage.external_state));
  assert(std::fabs(fx_catalog_parameter_value(&stage,49)-.77f)<1e-6);
  auto*p=fx_program_prepare(&project.track[0].fx,44100,nullptr);assert(p);float pcm[64];for(float&v:pcm)v=.125f;
  fx_program_process(p,pcm,32);for(float v:pcm)assert(v==.125f);fx_program_destroy(p);
  char*out=nullptr;size_t bytes=0;assert(am_external_project_encode(&project,&out,&bytes));assert(state==std::string(out,bytes));std::free(out);
  std::puts("PASS fresh-process Missing plugin: full metadata/parameters retained, codec restored, dry audio and lossless re-save");return 0;
 }
 assert(argc==6);am_external::CatalogOptions options;options.card_root=argv[1];options.cache_root=argv[2];
 options.probe={"qemu-aarch64","-L",argv[5],argv[3]};options.timeout_ms=10000;
 assert(am_external::start_catalog(options));assert(am_external_scan_status()==1);
 for(unsigned wait=0;wait<4000&&am_external_scan_status()==1;++wait){am_external_tick();std::this_thread::sleep_for(std::chrono::milliseconds(5));}
 if(am_external_scan_status()!=2)std::fprintf(stderr,"CATALOG %s\n",am_external_error());
 assert(am_external_scan_status()==2&&am_external_catalog_count()==1);
 const auto*entry=am_external_catalog_at(0);assert(entry&&entry->count==50&&am_external_parameter_count(entry->id)==50);
 assert(*fx_catalog_parameter_label(entry,49)&&fx_catalog_page_count(entry)==9);
 fx_stage stage{};assert(am_external_catalog_stage(0,44100,&stage));assert(stage.kind==FX_STAGE_EXTERNAL);
 auto original=stage;assert(am_external_stage_set(&stage,32,.87f)&&am_external_stage_set(&stage,49,.77f));
 auto copied=stage;assert(am_external_stage_clone(&copied)&&copied.external_state!=stage.external_state);
 assert(!am_external_snapshot_same_base(copied.external_state,stage.external_state));
 assert(am_external_stage_value(copied.external_state,49)==am_external_stage_value(stage.external_state,49));
 assert(std::fabs(fx_catalog_parameter_value(&stage,32)-.87f)<1e-6&&std::fabs(fx_catalog_parameter_value(&stage,49)-.77f)<1e-6);
 // The requested parameter remains visible before an FX processor is created.
 char waiting_label[64]{};assert(am_external_ui_value_text(stage.external_state,49,waiting_label,sizeof waiting_label)&&!std::strcmp(waiting_label,"0.770"));
 assert(!am_external_ui_value_text(stage.external_state,50,waiting_label,sizeof waiting_label));
 assert(!am_external_stage_set(&stage,50,.5f)&&!am_external_stage_set(&stage,0,NAN));
 mixer_project project{};mixer_defaults(&project);project.track[0].fx.count=1;project.track[0].fx.stage[0]=stage;
 assert(am_external_instrument_count()==1);auto instrument=am_external_instrument_state(0);assert(instrument);
 project.external_instrument_count=1;project.external_instrument[0].state=instrument;
 assert(mixer_project_valid(&project));size_t size=0;assert(mixer_encode(&project,nullptr,0,&size)==MIXER_OK);std::vector<char>model(size+1);
 assert(mixer_encode(&project,model.data(),model.size(),nullptr)==MIXER_OK);mixer_project restored{};assert(mixer_decode(model.data(),size,&restored)==MIXER_OK);
 assert(restored.track[0].fx.stage[0].external_state==stage.external_state);
 char*state=nullptr;size_t bytes=0;assert(am_external_project_encode(&project,&state,&bytes));assert(am_external_project_decode(state,bytes));
 {std::ofstream out(std::string(argv[4])+"/state.json",std::ios::binary);out.write(state,bytes);}std::free(state);
 {std::ofstream out(std::string(argv[4])+"/model.txt",std::ios::binary);out.write(model.data(),size);}
 auto*p=fx_program_prepare(&project.track[0].fx,44100,nullptr);if(!p)std::fprintf(stderr,"PREPARE %s\n",am_external_error());assert(p);
 auto*exchange=fx_exchange_create();assert(exchange&&fx_exchange_seed(exchange,p));void*before=nullptr;assert(am_external_fx_with_ui(stage.external_state,&before,instance_pointer));
 float pcm[512];double energy=0;
 for(unsigned block=0;block<32;++block){for(unsigned i=0;i<256;++i)pcm[i*2]=pcm[i*2+1]=.1f*std::sin((block*256+i)*.031f);
  fx_exchange_process(exchange,pcm,256);for(float v:pcm){assert(std::isfinite(v));energy+=v*v;}}
 assert(energy>1e-8);auto previous=project.track[0].fx;
 unsigned captures=0;resample_painter painter{};painter.user=&captures;
 painter.text=[](void*,const char*t,int,int,int,int,unsigned,uint32_t,int){if(std::strstr(t," | "))author_header=t;};
 assert(am_external_ui_step(stage.external_state,1,0));assert(am_external_ui_step(stage.external_state,1,1));
 external_test_image_fail_once();assert(am_external_ui_draw(stage.external_state,&painter,1,0));assert(*am_external_ui_error());
 assert(am_external_ui_author_mode(stage.external_state));unsigned retry_controls[3];assert(am_external_ui_controls(stage.external_state,0,retry_controls));
 assert(am_external_ui_draw(stage.external_state,&painter,300,0)&&!*am_external_ui_error());
 assert(am_external_ui_draw(stage.external_state,&painter,100,0));const auto header_before_edit=author_header;
 unsigned controls_before_edit[3];assert(am_external_ui_controls(stage.external_state,0,controls_before_edit));
 assert(am_external_stage_set(&project.track[0].fx.stage[0],48,.66f));auto next=project.track[0].fx;
 // UI sees the desired parameter snapshot before audio adopts the revision.
 // It must keep the same author screen and controls throughout that interval.
 void*pending_instance=nullptr;assert(am_external_fx_with_ui(next.stage[0].external_state,&pending_instance,instance_pointer)&&pending_instance==before);
 assert(am_external_ui_draw(next.stage[0].external_state,&painter,110,0)&&author_header==header_before_edit);
 unsigned pending_controls[3];assert(am_external_ui_controls(next.stage[0].external_state,0,pending_controls));
 assert(!std::memcmp(controls_before_edit,pending_controls,sizeof pending_controls));
 for(unsigned edit=0;edit<16;++edit){float value=.1f+edit*.01f;auto draft_stage=next.stage[0];assert(am_external_stage_set(&draft_stage,48,value));
  assert(am_external_ui_draw(draft_stage.external_state,&painter,111+edit,0)&&author_header==header_before_edit);
  assert(am_external_ui_controls(draft_stage.external_state,0,pending_controls)&&!std::memcmp(controls_before_edit,pending_controls,sizeof pending_controls));
  auto desired_value=[](void*u,void*,void*,const float*values,unsigned count)->int{assert(count==50&&std::fabs(values[48]-*static_cast<float*>(u))<1e-6);return 1;};
  assert(am_external_fx_with_ui(draft_stage.external_state,&value,desired_value));
 }
 assert(!am_external_fx_with_ui(copied.external_state,&pending_instance,instance_pointer));
 am_external_ui_toggle(next.stage[0].external_state);assert(!am_external_ui_draw(next.stage[0].external_state,&painter,120,0));am_external_ui_toggle(next.stage[0].external_state);
 auto*delta=fx_program_prepare_delta(&next,44100,nullptr,&previous);assert(delta&&fx_exchange_publish(exchange,delta)==FX_OK);
 fx_exchange_process(exchange,pcm,256);fx_exchange_collect(exchange);void*after=nullptr;
 assert(am_external_fx_with_ui(next.stage[0].external_state,&after,instance_pointer)&&before==after);
 assert(am_external_ui_draw(next.stage[0].external_state,&painter,200,0)&&author_header==header_before_edit);
 assert(am_external_ui_step(next.stage[0].external_state,-1,1));
 assert(am_external_ui_step(next.stage[0].external_state,-1,0));
 check_all_pages(next.stage[0].external_state,50);
 std::puts("PASS author skin survives rapid parameter drafts before/after audio adoption, retains page/bank and desired values, explicit Params toggle and independent instance isolation");
 unsigned controls[3];assert(am_external_ui_controls(next.stage[0].external_state,0,controls));
 assert(controls[0]==0&&controls[1]==5&&controls[2]==12);
 char label[64]{};assert(am_external_ui_value_text(next.stage[0].external_state,2,label,sizeof label)&&!std::strcmp(label,"Mosaic"));
 auto labelled=next.stage[0];assert(am_external_stage_set(&labelled,2,.9f));
 assert(am_external_ui_value_text(labelled.external_state,2,label,sizeof label)&&!std::strcmp(label,"Pattern"));
 assert(am_external_ui_value_text(next.stage[0].external_state,49,label,sizeof label)&&!std::strcmp(label,"On"));
 assert(am_external_ui_value_text(next.stage[0].external_state,32,label,sizeof label)&&!std::strcmp(label,"Trigger"));
 std::puts("PASS desired snapshot labels: Effect Mosaic/Pattern, Bend On; discrete names remain correct before audio adoption without changing live parameters");
 assert(am_external_ui_controls(next.stage[0].external_state,1,controls));assert(controls[0]==2&&controls[1]==4&&controls[2]==9);
 for(unsigned page=0;page<5;++page){assert(am_external_ui_draw(next.stage[0].external_state,&painter,page*40,0));assert(am_external_ui_step(next.stage[0].external_state,1,0));}
 assert(am_external_ui_step(next.stage[0].external_state,1,1));
 am_external_ui_toggle(next.stage[0].external_state);assert(!am_external_ui_draw(next.stage[0].external_state,&painter,0,0));assert(!am_external_ui_controls(next.stage[0].external_state,0,controls));am_external_ui_toggle(next.stage[0].external_state);
 assert(am_external_ui_step(next.stage[0].external_state,-1,1));
 mixer_project submitted{};mixer_control_ops ops{};ops.user=&submitted;
 ops.submit=[](void*u,const mixer_project*p,uint64_t old,uint64_t*revision){*static_cast<mixer_project*>(u)=*p;*revision=old+1;return 1;};
 auto*controller=mixer_control_create(&ops,44100);assert(controller&&mixer_control_confirm(controller,&project,1,10)&&mixer_control_open(controller,1,0));mixer_control_set_fx_editing(controller,1);
 auto button=[&](mixer_action action){auto ticket=mixer_control_ticket(controller);assert(mixer_control_button(controller,action,1,ticket));assert(mixer_control_button(controller,action,0,ticket));};
 button(MIXER_KNOB);button(MIXER_SELECT);mixer_view_state view{};mixer_control_view(controller,1000,&view);assert(view.fx_parameters);
 assert(mixer_control_cc(controller,0x10,0,mixer_control_ticket(controller)));assert(mixer_control_cc(controller,0x10,127,mixer_control_ticket(controller)));mixer_project draft{};int pending=0;assert(mixer_control_source_snapshot(controller,&draft,&pending));
 if(!pending)std::fprintf(stderr,"CONTROLLER master=%u selected=%u slot=%u parameters=%u catalog=%u message=%s external=%s\n",view.master,view.selected,view.fx_slot,view.fx_parameters,view.fx_catalog,mixer_control_message(controller),am_external_error());
 assert(pending);assert(draft.track[0].fx.stage[0].external_state!=stage.external_state);
 button(MIXER_B1);auto ticket=mixer_control_ticket(controller);
 mixer_control_button(controller,MIXER_SHIFT,1,ticket);button(MIXER_ERASE);button(MIXER_B3);mixer_control_button(controller,MIXER_SHIFT,0,ticket);
 assert(mixer_control_source_snapshot(controller,&draft,&pending)&&draft.track[0].fx.count==2);
 assert(draft.track[0].fx.stage[0].external_state!=draft.track[0].fx.stage[1].external_state);
 assert(!am_external_snapshot_same_base(draft.track[0].fx.stage[0].external_state,draft.track[0].fx.stage[1].external_state));
 assert(am_external_stage_value(draft.track[0].fx.stage[0].external_state,49)==am_external_stage_value(draft.track[0].fx.stage[1].external_state,49));
 auto*inserted=fx_program_prepare(&draft.track[0].fx,44100,nullptr);assert(inserted);fx_program_destroy(inserted);
 std::puts("PASS real external Paste inserts before selection, preserves full parameter vectors and creates independent DSP/state identities");
 button(MIXER_B1);assert(mixer_control_pad(controller,12,1,ticket));assert(mixer_control_pad(controller,12,0,ticket));
 mixer_control_view(controller,1000,&view);assert(view.synth_page);
 mixer_control_button(controller,MIXER_SHIFT,1,ticket);button(MIXER_SELECT);mixer_control_button(controller,MIXER_SHIFT,0,ticket);mixer_control_view(controller,1000,&view);assert(view.synth_plugin_browser);
 assert(mixer_control_cc(controller,0x64,1,ticket));button(MIXER_SELECT);mixer_control_view(controller,1000,&view);assert(!view.synth_plugin_browser&&view.synth_external);mixer_control_destroy(controller);
 std::puts("PASS real Mixer controller external FX knobs and Shift+DATA instrument browser/select");
 assert(am_external_instrument_select(0,0,instrument));assert(am_external_instrument_active(0));
 am_synth_handle note{};assert(am_synth_owned_on(48,100,&note));float left[256]{},right[256]{};double synth_energy=0;
 for(unsigned b=0;b<16;++b){std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);for(float v:left){assert(std::isfinite(v));synth_energy+=v*v;}}
 assert(synth_energy>1e-8);assert(am_external_ui_draw(instrument,&painter,1000,0));assert(am_external_ui_controls(instrument,0,controls));
 fx_stage synth_draft{};synth_draft.kind=FX_STAGE_EXTERNAL;synth_draft.external_state=instrument;
 assert(am_external_stage_set(&synth_draft,0,.25f));
 assert(am_external_ui_draw(synth_draft.external_state,&painter,1010,0));
 assert(am_external_ui_controls(synth_draft.external_state,0,controls));
 assert(am_external_ui_step(synth_draft.external_state,1,1));
 assert(!am_external_stage_feedback(&synth_draft)); // audio has not adopted it
 assert(am_external_instrument_select(0,0,synth_draft.external_state));
 std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);
 assert(!am_external_stage_feedback(&synth_draft)); // page navigation is read-only
 check_all_pages(synth_draft.external_state,am_external_instrument_at(0)->count);
 fx_stage recorded_instrument=synth_draft;assert(am_external_stage_capture_clone(&recorded_instrument));
 assert(!am_external_snapshot_same_base(recorded_instrument.external_state,synth_draft.external_state));
 for(unsigned k=0;k<am_external_instrument_at(0)->count;++k)assert(am_external_stage_value(recorded_instrument.external_state,k)==am_external_stage_value(synth_draft.external_state,k));
 mixer_project recorded_project{};mixer_defaults(&recorded_project);recorded_project.external_instrument_count=1;recorded_project.external_instrument[0].id=123;recorded_project.external_instrument[0].state=recorded_instrument.external_state;
 char*recorded_state=nullptr;size_t recorded_bytes=0;assert(am_external_project_encode(&recorded_project,&recorded_state,&recorded_bytes));assert(am_external_project_decode(recorded_state,recorded_bytes));std::free(recorded_state);
 assert(am_external_instrument_select(1,123,recorded_instrument.external_state));
 float saved=am_external_stage_value(recorded_instrument.external_state,0);assert(am_external_stage_set(&synth_draft,0,.9f));assert(am_external_stage_value(recorded_instrument.external_state,0)==saved);
 assert(am_external_instrument_select(1,0,0));
 std::puts("PASS live played instrument capture creates independent state, parameter copy, project save/load and separate instrument slot; all FX and Synth parameters reachable with DATA/Shift");
 uint64_t offline_state=0;assert(am_external_offline_capture(0,0,&offline_state)==1&&offline_state);
 void*before_offline=nullptr;assert(am_external_fx_with_ui(synth_draft.external_state,&before_offline,offline_instance_pointer));
 void*offline=am_external_offline_create(offline_state);assert(offline);
 void*after_offline=nullptr;assert(am_external_fx_with_ui(synth_draft.external_state,&after_offline,offline_instance_pointer)&&before_offline==after_offline);
 float offline_pcm[512]{};am_external_offline_event event{};event.data[0]=0x90;event.data[1]=60;event.data[2]=100;
 double offline_energy=0;for(unsigned block=0;block<16;++block){std::fill(offline_pcm,offline_pcm+512,0.f);assert(am_external_offline_process(offline,offline_pcm,256,block?nullptr:&event,block?0:1,93,block*256./44100*93/60,block*256));for(float value:offline_pcm){assert(std::isfinite(value));offline_energy+=std::fabs(value);}}
 assert(offline_energy>1e-8);event.data[0]=0x80;event.data[2]=0;assert(am_external_offline_process(offline,offline_pcm,256,&event,1,93,1,4096));am_external_fx_destroy(offline);
 assert(am_external_instrument_active(0));std::puts("PASS Freeze real external renderer: exact live state capture, separate DSP with timed MIDI, nonzero PCM and unchanged live UI instance/selection");
 assert(am_synth_owned_off(note));
 for(unsigned b=0;b<32;++b){std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);for(float v:left)assert(std::isfinite(v));}
 for(unsigned b=0;b<12000&&!am_synth_slot_sleeping(0);++b){std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);}
 assert(am_synth_slot_sleeping(0));void*sleeping_instance=nullptr;assert(am_external_fx_with_ui(synth_draft.external_state,&sleeping_instance,offline_instance_pointer)&&sleeping_instance==before_offline);
 am_synth_keys_set(1);std::fill(left,left+256,0);am_synth_render_add(left,right,256);assert(am_synth_slot_sleeping(0));am_synth_keys_set(0);
 for(unsigned b=0;b<12000&&!am_synth_slot_sleeping(0);++b){std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);}assert(am_synth_slot_sleeping(0));
 assert(am_synth_owned_on(60,100,&note));std::fill(left,left+256,0);std::fill(right,right+256,0);am_synth_render_add(left,right,256);double first_note_energy=0;for(float v:left)first_note_energy+=std::fabs(v);assert(first_note_energy>1e-8&&!am_synth_slot_sleeping(0));assert(am_synth_owned_off(note));am_synth_render_add(left,right,256);
 std::puts("PASS real MoonBass idle: sleeps after release/tail/silence; retains exact author instance; silent Keys sleep and first owned note wakes with audible PCM in the same buffer");
 mixer_project full_registry{};mixer_defaults(&full_registry);full_registry.external_instrument_count=9;for(unsigned i=0;i<9;++i){full_registry.external_instrument[i].id=i;full_registry.external_instrument[i].state=synth_draft.external_state;}
 auto*registry_control=mixer_control_create(&ops,44100);assert(registry_control&&mixer_control_confirm(registry_control,&full_registry,1,10));uint64_t cloned_ref=0;
 assert(mixer_control_instrument_snapshot(registry_control,0,&cloned_ref)&&cloned_ref);retained_policy=1;assert(!mixer_control_instrument_bind(registry_control,99,cloned_ref));mixer_project unchanged{};int registry_pending=0;assert(mixer_control_source_snapshot(registry_control,&unchanged,&registry_pending)&&unchanged.external_instrument_count==9);
 retained_policy=0;assert(mixer_control_instrument_bind(registry_control,99,cloned_ref));assert(mixer_control_source_snapshot(registry_control,&unchanged,&registry_pending)&&unchanged.external_instrument_count==3&&unchanged.external_instrument[0].id==0&&unchanged.external_instrument[1].id==8&&unchanged.external_instrument[2].id==99);
 mixer_control_destroy(registry_control);retained_policy=2;std::puts("PASS full external registry: capture needs no reserved slot; bind reclaims only unreachable states, preserves Input Synth and current/Undo references, protected full failure stays atomic");
 assert(am_external_instrument_select(0,0,0));std::fill(left,left+256,0);am_synth_render_add(left,right,256);assert(am_external_instrument_select(0,0,0));assert(!am_external_instrument_active(0));
 std::puts("PASS instrument through real owned-note queue and Synth PCM, matching Off, author MoonBass GUI/input, native TUI image composition, page/bank controls and generic parameter fallback");
 auto bad=read((std::string(argv[4])+"/state.json").c_str());auto at=bad.find("\"values\":[");assert(at!=std::string::npos);at+=10;bad[at]=bad[at]=='9'?'8':'9';assert(!am_external_project_decode(bad.data(),bad.size()));
 assert(am_external_snapshot_valid(stage.external_state)&&am_external_snapshot_valid(original.external_state));
 fx_exchange_destroy(exchange);
 std::puts("PASS real Minicosm in FX exchange: recursive SD scan, all 50 parameters (32/49), project codec + state, PCM, immutable live parameter update without instance restart, five-page author skin and corrupt-state rejection");
 return 0;
}
