#include "src/external_plugin_runtime.h"
#include "src/external_plugin_ui.h"
#include "src/mixer_control.h"
#include "src/mixer_buses.h"
#include "src/synth.h"
#include <dlfcn.h>
#include <cassert>
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <fstream>
#include <cstdlib>
#define BIND(name) auto name=reinterpret_cast<decltype(&::name)>(dlsym(library,#name));assert(name)
static unsigned blits;
static void blit(void*,const void*image,const float*){assert(image&&*static_cast<void*const*>(image));++blits;}
static void rectangle(void*,int,int,int,int,uint32_t){}
static unsigned button_headers;
static std::vector<std::string> drawn_text;
static unsigned footer_readouts;
static void text(void*,const char*value,int,int y,int,int h,unsigned size,uint32_t,int){if(y>=220&&h==12&&size==11){assert(y==225&&y+h<=237);++footer_readouts;}drawn_text.emplace_back(value);if(std::strstr(value,"Release LOOP"))++button_headers;}
extern "C" int external_full_ui_probe(void*library,const char*card,const char*sysroot,const char*probe){
 std::setbuf(stdout,nullptr);
 auto start=reinterpret_cast<bool(*)(const am_external::CatalogOptions&)>(dlsym(library,"_ZN11am_external13start_catalogERKNS_14CatalogOptionsE"));assert(start);
 BIND(am_external_error);BIND(am_external_tick);BIND(am_external_scan_status);BIND(am_external_catalog_count);BIND(am_external_catalog_at);BIND(am_external_catalog_stage);BIND(am_external_ui_error);BIND(am_external_fx_with_ui);
 BIND(mixer_defaults);BIND(mixer_view_paint);BIND(mixer_control_create);BIND(mixer_control_confirm);BIND(mixer_control_open);BIND(mixer_control_set_fx_editing);BIND(mixer_control_button);BIND(mixer_control_ticket);BIND(mixer_control_view);BIND(mixer_control_cc);BIND(mixer_control_tick);BIND(mixer_control_destroy);
 BIND(mixer_buses_prepare);BIND(mixer_buses_destroy);BIND(mixer_buses_begin);BIND(mixer_buses_finish);BIND(mixer_buses_collect);BIND(mixer_buses_update_prepare_delta);BIND(mixer_buses_publish);
 BIND(am_external_ui_button_count);BIND(am_external_ui_value_text);BIND(am_external_stage_set);
 auto values=reinterpret_cast<std::vector<float>(*)(const void*)>(dlsym(library,"_ZNK11am_external8Instance16parameter_valuesEv"));assert(values);
 am_external::CatalogOptions options;options.card_root=card;options.cache_root=std::getenv("AM_TEST_CATALOG_CACHE")?std::getenv("AM_TEST_CATALOG_CACHE"):"/tmp/am-external-full-ui";options.probe={"qemu-aarch64","-L",sysroot,probe};options.timeout_ms=15000;assert(start(options));
 for(unsigned n=0;n<10000&&am_external_scan_status()==1;++n){am_external_tick();std::this_thread::sleep_for(std::chrono::milliseconds(5));}if(am_external_scan_status()!=2)std::fprintf(stderr,"FULL_UI SCAN %d %s\n",am_external_scan_status(),am_external_error());assert(am_external_scan_status()==2);
 uintptr_t vtable[26]{};vtable[25]=(uintptr_t)blit;void*context=vtable;struct{void*unused;void*context;}graphics{nullptr,&context};resample_painter painter{&graphics,rectangle,text};
 if(const char*file=std::getenv("AM_FULL_UI_MODEL")){
  BIND(am_external_project_decode);BIND(mixer_decode);BIND(am_external_stage_available);
  auto read=[](const char*path){std::ifstream f(path);return std::string(std::istreambuf_iterator<char>(f),{});};
  auto external=read(std::getenv("AM_FULL_UI_EXTERNAL")),model=read(file);assert(am_external_project_decode(external.data(),external.size()));mixer_project saved{};assert(mixer_decode(model.data(),model.size(),&saved)==MIXER_OK);
  const mixer_channel*channels[14];for(unsigned i=0;i<8;++i)channels[i]=saved.track+i;channels[8]=&saved.master;channels[9]=&saved.input;for(unsigned i=0;i<4;++i)channels[10+i]=saved.source+i;
  for(unsigned ch=0;ch<14;++ch)for(unsigned slot=0;slot<channels[ch]->fx.count;++slot)if(channels[ch]->fx.stage[slot].kind==FX_STAGE_EXTERNAL){
   auto stage=channels[ch]->fx.stage[slot];std::printf("SAVED_UI ch=%u slot=%u chain_bypass=%u stage_bypass=%u available=%d\n",ch,slot,channels[ch]->fx_bypass,stage.bypass,am_external_stage_available(stage.external_state));
   mixer_project focused{};mixer_defaults(&focused);focused.track[0].fx.count=1;focused.track[0].fx.stage[0]=stage;focused.track[0].fx_bypass=channels[ch]->fx_bypass;
   mixer_bus_result error;auto*b=mixer_buses_prepare(&focused,0,44100,256,nullptr,&error);assert(b);
   mixer_view_state view{};view.project=&focused;view.page=MIXER_KNOB_FX;view.fx_parameters=view.fx_editing=view.selected=1;view.rate=44100;unsigned before=blits;mixer_view_paint(&view,&painter);
   std::printf("SAVED_UI drawn=%d error=%s\n",blits>before,am_external_ui_error());if(!focused.track[0].fx_bypass)assert(blits>before);mixer_buses_destroy(b);
  }
  return 0;
 }
 for(unsigned i=0;i<am_external_catalog_count();++i){
  const auto*entry=am_external_catalog_at(i);std::printf("FULL_UI OPEN %s\n",entry->name);mixer_project project{};mixer_defaults(&project);project.track[0].fx.count=1;assert(am_external_catalog_stage(i,44100,&project.track[0].fx.stage[0]));
  auto pending=project.track[0].fx.stage[0];assert(am_external_stage_set(&pending,0,.37f));char pending_label[64]{};
  assert(am_external_ui_value_text(pending.external_state,0,pending_label,sizeof pending_label)&&*pending_label&&std::strcmp(pending_label,"..."));
  std::printf("PASS %s parameter visible before processor: %s\n",entry->name,pending_label);
  mixer_bus_result error;auto*buses=mixer_buses_prepare(&project,0,44100,256,nullptr,&error);assert(buses);
  mixer_project submitted{};mixer_control_ops ops{&submitted,[](void*u,const mixer_project*p,uint64_t old,uint64_t*revision){*static_cast<mixer_project*>(u)=*p;*revision=old+1;return 1;}};
  auto*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,10)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
  auto button=[&](mixer_action action){auto ticket=mixer_control_ticket(c);assert(mixer_control_button(c,action,1,ticket));mixer_control_button(c,action,0,ticket);};button(MIXER_KNOB);button(MIXER_SELECT);
  uint64_t now=1000;auto paint=[&](){mixer_view_state view{};mixer_control_view(c,now,&view);now+=500;assert(view.fx_parameters);unsigned before=blits;mixer_view_paint(&view,&painter);if(before==blits)std::fprintf(stderr,"FULL_UI NO_IMAGE plugin=%s reason=%s\n",entry->name,am_external_ui_error());return blits>before;};
  graphics.context=nullptr;assert(!paint()&&*am_external_ui_error());graphics.context=&context;assert(paint()&&!*am_external_ui_error());
  assert(paint());button(MIXER_B3);assert(!paint());button(MIXER_B3);assert(paint());
  unsigned buttons=am_external_ui_button_count(project.track[0].fx.stage[0].external_state);
  assert(mixer_control_button(c,MIXER_LOOP,1,mixer_control_ticket(c)));mixer_view_state button_view{};mixer_control_view(c,now,&button_view);
  assert(button_view.plugin_buttons==(buttons!=0));
  if(buttons){unsigned headers=button_headers,images=blits;mixer_view_paint(&button_view,&painter);assert(button_headers==headers+1&&blits>images);}
  assert(mixer_control_button(c,MIXER_LOOP,0,mixer_control_ticket(c))&&paint());
  assert(mixer_control_cc(c,0x10,23,mixer_control_ticket(c)));drawn_text.clear();assert(paint());
  for(const auto&t:drawn_text)assert(t!="...");
  mixer_control_tick(c);
  fx_chain_config previous[9]{};previous[0]=project.track[0].fx;auto*update=mixer_buses_update_prepare_delta(&submitted,0,44100,2,nullptr,previous,&error);assert(update&&mixer_buses_publish(buses,update)==MIXER_BUS_OK);
  for(unsigned block=0;block<4;++block){assert(mixer_buses_begin(buses,256)==MIXER_BUS_OK);assert(mixer_buses_finish(buses,nullptr,10)==MIXER_BUS_OK);mixer_buses_collect(buses);}
  if(std::strstr(entry->name,"Minicosm")){
   struct Check{decltype(values)read;float actual;}check{values,-1};
   auto read=[](void*u,void*p,void*,const float*,unsigned)->int{auto&c=*static_cast<Check*>(u);c.actual=c.read(p)[0];return 1;};assert(am_external_fx_with_ui(submitted.track[0].fx.stage[0].external_state,&check,read));
   std::printf("FULL_UI DSP parameter0=%.6f expected=%.6f\n",check.actual,23/127.f);assert(std::fabs(check.actual-23/127.f)<1e-6);
  }
  assert(mixer_control_confirm(c,&submitted,2,10)&&paint());button(MIXER_B3);assert(!paint());button(MIXER_B3);assert(paint());
  mixer_control_destroy(c);mixer_buses_destroy(buses);std::printf("PASS full shared-library Mixer UI and B3 %s\n",entry->name);
 }
 {
  BIND(mixer_control_pad);BIND(am_external_ui_page_info);BIND(am_external_ui_controls);BIND(am_external_instrument_count);BIND(am_external_instrument_at);BIND(am_external_instrument_state);BIND(am_external_instrument_select);BIND(am_synth_render_add);
  auto open_synth=[&](mixer_control*c,uint64_t ticket){assert(mixer_control_pad(c,8,1,ticket)&&mixer_control_pad(c,8,0,ticket));assert(mixer_control_button(c,MIXER_B2,1,ticket)&&mixer_control_button(c,MIXER_B2,0,ticket));};
  mixer_project project{};mixer_defaults(&project);mixer_control_ops ops{nullptr,[](void*,const mixer_project*,uint64_t old,uint64_t*next){*next=old+1;return 1;}};auto*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,100)&&mixer_control_open(c,1,0));
  mixer_control_set_fx_editing(c,1);auto ticket=mixer_control_ticket(c);open_synth(c,ticket);
  for(unsigned page=0;page<MIXER_SYNTH_PAGES;++page){
   mixer_view_state view{};mixer_control_view(c,1000,&view);assert(view.synth_page&&view.synth_cursor==page);
   drawn_text.clear();mixer_view_paint(&view,&painter);char expected[24];std::snprintf(expected,sizeof expected,"%u/%u",page+1,MIXER_SYNTH_PAGES);bool found=false;for(const auto&t:drawn_text)if(t==expected)found=true;assert(found);
   assert(mixer_control_cc(c,0x64,1,ticket));
  }
  mixer_view_state view{};mixer_control_view(c,1000,&view);assert(!view.synth_cursor);mixer_control_destroy(c);
  for(unsigned i=0;i<am_external_instrument_count();++i){
   uint64_t ref=am_external_instrument_state(i);assert(am_external_instrument_select(0,0,ref));float left[256]{},right[256]{};am_synth_render_add(left,right,256);
   auto capture_instance=[](void*user,void*instance,void*,const float*,unsigned)->int{
    *static_cast<void**>(user)=instance;return 1;
   };
   void*live_instance=nullptr;void*editor_instance=nullptr;
   assert(am_external_fx_with_ui(ref,&live_instance,capture_instance)&&live_instance);
   assert(am_external_instrument_select(1,73,ref));
   assert(am_external_fx_with_ui(ref,&editor_instance,capture_instance)&&editor_instance==live_instance);
   assert(am_external_instrument_select(1,0,0));
   std::printf("PASS %s editor keeps Input Synth when Arrange prepares the same preset\n",am_external_instrument_at(i)->name);
   mixer_defaults(&project);project.external_instrument_count=1;project.external_instrument[0].state=ref;
   c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,100)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);ticket=mixer_control_ticket(c);open_synth(c,ticket);
   unsigned current,total;assert(am_external_ui_page_info(ref,&current,&total));unsigned first=current;std::vector<bool>seen(am_external_instrument_at(i)->count,false);
   for(unsigned page=0;page<total;++page){
    mixer_control_view(c,1000,&view);assert(view.synth_page&&view.synth_external==ref);drawn_text.clear();mixer_view_paint(&view,&painter);
    char expected[24];std::snprintf(expected,sizeof expected,"%u/%u",current,total);bool found=false;for(const auto&t:drawn_text)if(t.find(expected)!=std::string::npos)found=true;assert(found);
    for(int shift=0;shift<2;++shift){unsigned controls[3];assert(am_external_ui_controls(ref,shift,controls));for(unsigned k:controls)if(k<seen.size())seen[k]=true;}
    assert(mixer_control_button(c,MIXER_SELECT,1,ticket));assert(mixer_control_button(c,MIXER_SELECT,0,ticket));unsigned pushed,pages;assert(am_external_ui_page_info(ref,&pushed,&pages)&&pushed==current&&pages==total);
    assert(mixer_control_cc(c,0x64,1,ticket));assert(am_external_ui_page_info(ref,&current,&total));
   }
   assert(current==first);for(bool reached:seen)assert(reached);mixer_control_destroy(c);assert(am_external_instrument_select(0,0,0));am_synth_render_add(left,right,256);
  }
  std::puts("PASS production main Synth DATA: all builtin pages with visible counters, all external parameters and Shift bank, visible current/total, push leaves page unchanged");
 }
 std::puts("PASS complete production library, native bootstrap/Image/PNG, Mixer buses, controller, painter and Skin/Params buttons");assert(footer_readouts>0);return 0;
}
