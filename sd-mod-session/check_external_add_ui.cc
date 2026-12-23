#include "src/external_plugin_runtime.h"
#include "src/mixer_control.h"
#include "src/mixer_buses.h"
#include "src/fx_catalog.h"
#include <dlfcn.h>
#include <cassert>
#include <chrono>
#include <thread>
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <cstring>
#define BIND(name) auto name=reinterpret_cast<decltype(&::name)>(dlsym(library,#name));assert(name)
extern "C" int external_full_ui_probe(void*library,const char*card,const char*sysroot,const char*probe){
 setbuf(stdout,nullptr);
 auto start=reinterpret_cast<bool(*)(const am_external::CatalogOptions&)>(dlsym(library,"_ZN11am_external13start_catalogERKNS_14CatalogOptionsE"));assert(start);
 BIND(am_external_error);BIND(am_external_tick);BIND(am_external_scan_status);BIND(am_external_catalog_count);BIND(am_external_catalog_at);
 BIND(am_external_project_decode);BIND(mixer_defaults);BIND(mixer_decode);BIND(mixer_control_create);BIND(mixer_control_confirm);BIND(mixer_control_open);BIND(mixer_control_set_fx_editing);BIND(mixer_control_button);BIND(mixer_control_cc);BIND(mixer_control_ticket);BIND(mixer_control_view);BIND(mixer_control_tick);BIND(mixer_control_message);BIND(mixer_control_destroy);
 BIND(fx_mixer_category_count);BIND(fx_mixer_category_name);BIND(fx_mixer_filtered_count);BIND(fx_mixer_filtered_index);BIND(fx_mixer_catalog_at);
 BIND(mixer_buses_prepare);BIND(mixer_buses_destroy);
 am_external::CatalogOptions options;options.card_root=card;options.cache_root=getenv("AM_TEST_CATALOG_CACHE");options.probe={"qemu-aarch64","-L",sysroot,probe};options.timeout_ms=15000;assert(start(options));
 for(unsigned n=0;n<20000&&am_external_scan_status()==1;++n){am_external_tick();std::this_thread::sleep_for(std::chrono::milliseconds(5));}
 assert(am_external_scan_status()==2);printf("CATALOG effects=%u\n",am_external_catalog_count());
 mixer_project base{};mixer_defaults(&base);
 auto read=[](const char*path){std::ifstream f(path);return std::string(std::istreambuf_iterator<char>(f),{});};
 if(getenv("AM_FULL_UI_MODEL")){auto ext=read(getenv("AM_FULL_UI_EXTERNAL")),model=read(getenv("AM_FULL_UI_MODEL"));assert(am_external_project_decode(ext.data(),ext.size()));assert(mixer_decode(model.data(),model.size(),&base)==MIXER_OK);}
 for(unsigned filtered=0;filtered<2;++filtered)for(unsigned i=0;i<am_external_catalog_count();++i){
  const auto*entry=am_external_catalog_at(i);mixer_project project=base;project.track[0].fx={};
  mixer_project submitted{};bool did_submit=false;
  struct Submit{mixer_project*p;bool*done;}capture{&submitted,&did_submit};
  mixer_control_ops ops{&capture,[](void*u,const mixer_project*p,uint64_t old,uint64_t*revision){auto&c=*static_cast<Submit*>(u);*c.p=*p;*c.done=true;*revision=old+1;return 1;}};
  auto*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,100)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
  auto button=[&](mixer_action a){auto ticket=mixer_control_ticket(c);assert(mixer_control_button(c,a,1,ticket));mixer_control_button(c,a,0,ticket);};
  button(MIXER_KNOB);button(MIXER_SELECT);mixer_view_state view{};mixer_control_view(c,1000,&view);assert(view.fx_catalog);
  if(filtered){
   unsigned wanted=0;for(unsigned f=1;f<fx_mixer_category_count();++f)if(!std::strcmp(fx_mixer_category_name(f),entry->category)){wanted=f;break;}assert(wanted);
   unsigned raw=0;while(raw<128&&raw*fx_mixer_category_count()/128!=wanted)++raw;assert(raw<128);
   assert(mixer_control_cc(c,0x12,raw,mixer_control_ticket(c)));mixer_control_view(c,1000,&view);assert(view.catalog_filter==wanted);
  }
  printf("FILTER %s name=%s\n",fx_mixer_category_name(view.catalog_filter),entry->name);
  unsigned pos=0,total=fx_mixer_filtered_count(view.catalog_filter);
  for(;pos<total;++pos){const auto*e=fx_mixer_catalog_at(fx_mixer_filtered_index(view.catalog_filter,pos));if(e&&e->id==entry->id)break;}assert(pos<total);
  for(unsigned n=0;n<pos;++n)assert(mixer_control_cc(c,0x64,1,mixer_control_ticket(c)));
  button(MIXER_SELECT);mixer_control_tick(c);mixer_control_view(c,1000,&view);
  printf("ADD name=%s submit=%d catalog=%u msg=%s external=%s\n",entry->name,did_submit,view.fx_catalog,mixer_control_message(c),am_external_error());
  assert(did_submit&&submitted.track[0].fx.count==1&&submitted.track[0].fx.stage[0].kind==FX_STAGE_EXTERNAL&&submitted.track[0].fx.stage[0].native_id==entry->id);
  mixer_bus_result error;auto*b=mixer_buses_prepare(&submitted,0,44100,256,nullptr,&error);
  printf("PREPARE name=%s ok=%d error=%u external=%s\n",entry->name,b!=nullptr,error,am_external_error());assert(b);
  mixer_buses_destroy(b);mixer_control_destroy(c);
 }
 puts("PASS real DATA browser add for every available external FX with saved project");return 0;
}
