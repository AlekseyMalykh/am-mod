#include "clap.h"
#include <cstring>
#include <cstdint>
static const clap_host_t*host;
static int64_t previous=-1,observed[8];static uint32_t previous_frames,calls,violations;
static const char*features[]={CLAP_PLUGIN_FEATURE_AUDIO_EFFECT,nullptr};
static const clap_plugin_descriptor_t descriptor={CLAP_VERSION,"am.sdk.clock-probe","SDK clock probe","AM MOD","","","","1","contract probe",features};
static bool init(const clap_plugin_t*){return true;}
static void destroy(const clap_plugin_t*){}
static bool activate(const clap_plugin_t*,double,uint32_t,uint32_t){return true;}
static void deactivate(const clap_plugin_t*){}
static bool start(const clap_plugin_t*){return true;}
static void stop(const clap_plugin_t*){}
static void reset(const clap_plugin_t*){previous=-1;}
static clap_process_status process(const clap_plugin_t*,const clap_process_t*p){
#ifndef TEST_SLEEP
 host->request_process(host);
#endif
 if(calls<8)observed[calls]=p->steady_time;
 if(previous>=0&&p->steady_time>=0&&p->steady_time<previous+previous_frames)++violations;
 previous=p->steady_time;previous_frames=p->frames_count;++calls;
 for(uint32_t c=0;c<2;++c)for(uint32_t f=0;f<p->frames_count;++f)p->audio_outputs[0].data32[c][f]=p->audio_inputs[0].data32[c][f];
 return CLAP_PROCESS_SLEEP;
}
static uint32_t port_count(const clap_plugin_t*,bool){return 1;}
static bool port_get(const clap_plugin_t*,uint32_t i,bool,clap_audio_port_info_t*out){if(i)return false;*out={};out->id=0;out->flags=CLAP_AUDIO_PORT_IS_MAIN;out->channel_count=2;out->port_type=CLAP_PORT_STEREO;out->in_place_pair=0;return true;}
static const clap_plugin_audio_ports_t ports={port_count,port_get};
static const void*extension(const clap_plugin_t*,const char*id){return !std::strcmp(id,CLAP_EXT_AUDIO_PORTS)?&ports:nullptr;}
static void on_main(const clap_plugin_t*){}
static const clap_plugin_t plugin={&descriptor,nullptr,init,destroy,activate,deactivate,start,stop,reset,process,extension,on_main};
static uint32_t count(const clap_plugin_factory_t*){return 1;}
static const clap_plugin_descriptor_t*describe(const clap_plugin_factory_t*,uint32_t i){return i?nullptr:&descriptor;}
static const clap_plugin_t*create(const clap_plugin_factory_t*,const clap_host_t*h,const char*id){host=h;return !std::strcmp(id,descriptor.id)?&plugin:nullptr;}
static const clap_plugin_factory_t factory={count,describe,create};
static bool entry_init(const char*){return true;}
static void entry_deinit(){}
static const void*get_factory(const char*id){return !std::strcmp(id,CLAP_PLUGIN_FACTORY_ID)?&factory:nullptr;}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,entry_init,entry_deinit,get_factory};
extern "C" unsigned sdk_violations(){return violations;}
extern "C" int64_t sdk_observed(unsigned i){return observed[i];}
extern "C" unsigned sdk_is_main(){auto*c=static_cast<const clap_host_thread_check_t*>(host->get_extension(host,CLAP_EXT_THREAD_CHECK));return c?c->is_main_thread(host):2;}

extern "C" unsigned sdk_calls(){return calls;}
extern "C" void sdk_wake(){host->request_process(host);}
