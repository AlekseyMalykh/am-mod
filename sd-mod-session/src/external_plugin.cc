#include "external_plugin.h"
#include "third_party/mpc_vst2_abi.h"
#include "third_party/clap/include/clap.h"
#include "third_party/sample-plugin-sdk/melodee_screen.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <stdexcept>
#include <thread>
#include <fstream>
#include <map>
#include "third_party/nlohmann/json.hpp"
namespace am_external {
namespace {
constexpr unsigned max_parameters=4096,max_midi=256;
constexpr std::size_t max_state=4u*1024u*1024u;
void need(bool ok,const char*error){if(!ok)throw std::runtime_error(error);}
double normalized(double v){return std::max(0.,std::min(1.,v));}
}
struct Instance::Impl {
 Descriptor desc;void*library=nullptr;double rate=44100;unsigned capacity=0;
 AEffect*vst=nullptr;const clap_plugin_entry_t*entry=nullptr;const clap_plugin_t*clap=nullptr;
 const clap_plugin_params_t*params=nullptr;const clap_plugin_state_t*state=nullptr;
 clap_host_t host{};bool entry_ready=false,activated=false,started=false;
 const std::thread::id main_thread=std::this_thread::get_id();
 int64_t steady_time=0;
 bool sleeping=false;
 Transport previous_transport{};
 unsigned previous_frames=0;
 const sample_screen_t*screen=nullptr;const melodee_screen_t*legacy_screen=nullptr;
 std::atomic<unsigned>redraw{1};
 std::atomic<bool> suppress_feedback{false};
 std::unique_ptr<std::atomic<float>[]>feedback,applied;
 unsigned dialect=CLAP_NOTE_DIALECT_MIDI;
 std::atomic<unsigned>requests{0};
 std::string directory;
 VstTimeInfo time{};
 std::vector<float> input,output,last;
 std::vector<unsigned char>switches,module_percent;
 std::vector<clap_event_param_value_t> values;
 std::vector<const clap_event_header_t*> events;
 clap_event_midi_t midi[max_midi]{};clap_event_note_t notes[max_midi]{};
 VstMidiEvent vst_midi[max_midi]{};
 struct {VstInt32 numEvents=0;VstIntPtr reserved=0;VstEvent*events[max_midi]{};} vst_events;
 unsigned event_count=0;
 static thread_local Impl*opening;
 static thread_local Impl*processing;
 struct AudioScope {Impl*old;explicit AudioScope(Impl*s):old(processing){processing=s;}~AudioScope(){processing=old;}};
 void changed_parameter(unsigned index,double value){
  if(!suppress_feedback.load(std::memory_order_relaxed)&&feedback&&index<desc.parameters.size()&&std::isfinite(value))feedback[index].store((float)normalized(value),std::memory_order_release);
 }
 static VstIntPtr vst_host(AEffect*p,VstInt32 op,VstInt32 index,VstIntPtr value,void*data,float opt){
  auto*s=p?static_cast<Impl*>(p->user):opening;
  switch(op){
  case audioMasterVersion:return 2400;
  case audioMasterGetSampleRate:return s?(VstIntPtr)s->rate:44100;
  case audioMasterGetBlockSize:return s?s->capacity:256;
  case audioMasterGetTime:return s?(VstIntPtr)&s->time:0;
  case audioMasterGetDirectory:return s?(VstIntPtr)s->directory.c_str():0;
  case audioMasterGetCurrentProcessLevel:return s&&processing==s?2:1;
  case audioMasterAutomate:if(s&&index>=0)s->changed_parameter((unsigned)index,opt);return 1;
  case audioMasterVendorSpecific:
   if(s&&(index==SAMPLE_SCREEN_VST2||index==MELODEE_SCREEN_VST2)){s->redraw.fetch_or(1);if(value&1)s->requests.fetch_or(2);return 1;}return 0;
  case audioMasterGetVendorString:case audioMasterGetProductString:if(data)std::strcpy((char*)data,"AM Mod");return 1;
  case audioMasterGetVendorVersion:return 1;
  case audioMasterCanDo:return data&&(!std::strcmp((char*)data,"sendVstEvents")||!std::strcmp((char*)data,"sendVstMidiEvent")||!std::strcmp((char*)data,"sendVstTimeInfo")||!std::strcmp((char*)data,SAMPLE_SCREEN_VST2_CANDO)||!std::strcmp((char*)data,MELODEE_SCREEN_VST2_CANDO));
  case audioMasterIOChanged:if(s)s->requests.fetch_or(1);return 0;
  default:return 0;
  }
 }
 static Impl*self(const clap_host_t*h){return static_cast<Impl*>(h->host_data);}
 static bool is_main(const clap_host_t*h){auto*s=self(h);return processing!=s&&std::this_thread::get_id()==s->main_thread;}
 static bool is_audio(const clap_host_t*h){return processing==self(h);}
 static void request_restart(const clap_host_t*h){self(h)->requests.fetch_or(1);}
 static void request_process(const clap_host_t*h){self(h)->requests.fetch_or(2);}
 static void request_callback(const clap_host_t*h){self(h)->requests.fetch_or(4);}
 static void redraw_screen(const void*host,uint32_t flags){auto*s=self(static_cast<const clap_host_t*>(host));s->redraw.fetch_or(1);if(flags&1)s->requests.fetch_or(2);}
 static const void*extension(const clap_host_t*,const char*id){
  static const clap_host_thread_check_t check={is_main,is_audio};
  static const sample_screen_host_t screen_host={redraw_screen,nullptr};
  static const melodee_screen_host_t legacy_host={redraw_screen};
  if(!std::strcmp(id,SAMPLE_SCREEN_CLAP_HOST))return &screen_host;
  if(!std::strcmp(id,MELODEE_SCREEN_CLAP_HOST))return &legacy_host;
  return !std::strcmp(id,CLAP_EXT_THREAD_CHECK)?&check:nullptr;
 }
 static uint32_t count(const clap_input_events_t*e){return static_cast<const Impl*>(e->ctx)->event_count;}
 static const clap_event_header_t*get(const clap_input_events_t*e,uint32_t i){auto*s=static_cast<const Impl*>(e->ctx);return i<s->event_count?s->events[i]:nullptr;}
 static bool push(const clap_output_events_t*events,const clap_event_header_t*event){
  auto*s=static_cast<Impl*>(events->ctx);
  if(!event||event->space_id!=CLAP_CORE_EVENT_SPACE_ID||event->type!=CLAP_EVENT_PARAM_VALUE||event->size<sizeof(clap_event_param_value_t))return false;
  auto*v=reinterpret_cast<const clap_event_param_value_t*>(event);
  if(v->note_id!=-1||v->port_index!=-1||v->channel!=-1||v->key!=-1)return false;
  for(unsigned i=0;i<s->desc.parameters.size();++i){auto&p=s->desc.parameters[i];if(p.id==v->param_id){s->changed_parameter(i,p.maximum==p.minimum?0:(v->value-p.minimum)/(p.maximum-p.minimum));return true;}}
  return false;
 }
 ~Impl(){
  if(clap){if(started&&clap->stop_processing){AudioScope scope(this);clap->stop_processing(clap);}if(activated&&clap->deactivate)clap->deactivate(clap);if(clap->destroy)clap->destroy(clap);}
  if(entry_ready)entry->deinit();
  if(vst&&vst->magic==kEffectMagic&&vst->dispatcher){if(activated){vst->dispatcher(vst,effStopProcess,0,0,nullptr,0);vst->dispatcher(vst,effMainsChanged,0,0,nullptr,0);}vst->dispatcher(vst,effClose,0,0,nullptr,0);}
  if(library)dlclose(library);
 }
 void init_vst(const char*plugin_id){
  using Entry=AEffect*(*)(audioMasterCallback);
  auto fn=reinterpret_cast<Entry>(dlsym(library,"VSTPluginMain"));
  if(!fn)fn=reinterpret_cast<Entry>(dlsym(library,"main"));
  need(fn,"VST2 entry missing");opening=this;
  try{vst=fn(vst_host);}catch(...){opening=nullptr;throw;}opening=nullptr;
  need(vst&&vst->magic==kEffectMagic&&vst->dispatcher&&vst->processReplacing,"Invalid VST2 interface");
  vst->user=this;vst->dispatcher(vst,effOpen,0,0,nullptr,0);
  if(vst->numPrograms>0)vst->dispatcher(vst,effSetProgram,0,0,nullptr,0);
  if(vst->dispatcher(vst,effCanDo,0,0,(void*)SAMPLE_SCREEN_VST2_CANDO,0)==1)
   screen=reinterpret_cast<const sample_screen_t*>(vst->dispatcher(vst,effVendorSpecific,SAMPLE_SCREEN_VST2,0,nullptr,0));
  if(!screen&&vst->dispatcher(vst,effCanDo,0,0,(void*)MELODEE_SCREEN_VST2_CANDO,0)==1)
   legacy_screen=reinterpret_cast<const melodee_screen_t*>(vst->dispatcher(vst,effVendorSpecific,MELODEE_SCREEN_VST2,0,nullptr,0));
  need(vst->numParams>=0&&(unsigned)vst->numParams<=max_parameters,"Unsupported VST2 parameter count");
  need(vst->numInputs>=0&&vst->numInputs<=2&&vst->numOutputs>0&&vst->numOutputs<=2,"Unsupported VST2 audio buses");
  char text[256]{};vst->dispatcher(vst,effGetEffectName,0,0,text,0);text[255]=0;desc.name=text;
  std::memset(text,0,sizeof text);vst->dispatcher(vst,effGetVendorString,0,0,text,0);text[255]=0;desc.vendor=text;
  std::snprintf(text,sizeof text,"vst2:%08x",(unsigned)vst->uniqueID);desc.id=text;
  desc.factory_ids.push_back(desc.id);
  need(!plugin_id||!*plugin_id||desc.id==plugin_id,"VST2 identity changed");
  desc.instrument=(vst->flags&effFlagsIsSynth)!=0;desc.inputs=(unsigned)vst->numInputs;desc.outputs=(unsigned)vst->numOutputs;
  desc.latency=vst->initialDelay>0?(unsigned)vst->initialDelay:0;
  need(!vst->numParams||(vst->getParameter&&vst->setParameter),"VST2 parameter callbacks missing");
  for(int i=0;i<vst->numParams;++i){
   Parameter p;p.id=(unsigned)i;std::memset(text,0,sizeof text);vst->dispatcher(vst,effGetParamName,i,0,text,0);text[255]=0;p.name=text;
   p.initial=normalized(vst->getParameter(vst,i));desc.parameters.push_back(p);
   VstParameterProperties properties{};
   switches.push_back(vst->dispatcher(vst,effGetParameterProperties,i,0,&properties,0)==1&&(properties.flags&kVstParameterIsSwitch));
  }
  vst->dispatcher(vst,effSetSampleRate,0,0,nullptr,(float)rate);vst->dispatcher(vst,effSetBlockSize,0,capacity,nullptr,0);
  vst->dispatcher(vst,effMainsChanged,0,1,nullptr,0);activated=true;vst->dispatcher(vst,effStartProcess,0,0,nullptr,0);
 }
 /* Optional module metadata supplies explicit units for wrapped engines.
  * Bind by unique parameter label, never by order: module UI pages and the
  * VST parameter array can have different orders (Braids FM/filter/envelopes). */
 void init_module_units(){
  module_percent.assign(desc.parameters.size(),0);
  try{
   std::ifstream file(directory+"/module/module.json",std::ios::binary|std::ios::ate);
   if(!file)return;auto length=file.tellg();if(length<=0||length>1048576)return;file.seekg(0);
   auto data=nlohmann::json::parse(file);if(data.value("name",std::string())!=desc.name)return;
   const auto&levels=data.at("capabilities").at("ui_hierarchy").at("levels");if(!levels.is_object()||levels.size()>256)return;
   std::map<std::string,std::pair<unsigned,bool>>labels;unsigned total=0;
   for(const auto&level:levels.items())for(const auto&param:level.value().value("params",nlohmann::json::array())){
    if(++total>max_parameters)return;auto name=param.value("label",std::string());if(name.empty()||name.size()>256)continue;
    bool percent=param.value("type",std::string())=="float"&&param.value("unit",std::string())=="%"&&param.value("min",-1.)==0.&&param.value("max",-1.)==1.;
    auto&entry=labels[name];++entry.first;entry.second=percent;
   }
   for(unsigned i=0;i<desc.parameters.size();++i){auto it=labels.find(desc.parameters[i].name);if(it!=labels.end()&&it->second.first==1&&it->second.second)module_percent[i]=1;}
  }catch(...){/* Malformed optional metadata cannot prevent plugin loading. */}
 }
 void init_clap(const char*plugin_id){
  entry=static_cast<const clap_plugin_entry_t*>(dlsym(library,"clap_entry"));
  need(entry&&clap_version_is_compatible(entry->clap_version)&&entry->init&&entry->deinit&&entry->get_factory,"Invalid CLAP entry");
  need(entry->init(desc.path.c_str()),"CLAP entry init refused");entry_ready=true;
  auto*f=static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));need(f&&f->get_plugin_count&&f->get_plugin_descriptor&&f->create_plugin,"CLAP factory missing");
  const clap_plugin_descriptor_t*d=nullptr;
  unsigned n=f->get_plugin_count(f);need(n&&n<=1024,"Invalid CLAP factory count");
  for(unsigned i=0;i<n;++i){auto*c=f->get_plugin_descriptor(f,i);need(c&&c->id&&*c->id,"Invalid CLAP factory descriptor");
   need(std::find(desc.factory_ids.begin(),desc.factory_ids.end(),c->id)==desc.factory_ids.end(),"Duplicate CLAP factory identity");
   desc.factory_ids.emplace_back(c->id);
   if(!d&&(!plugin_id||!*plugin_id||std::string(plugin_id)==c->id))d=c;
  }
  need(d&&d->name,"CLAP instrument not found");desc.id=d->id;desc.name=d->name;desc.vendor=d->vendor?d->vendor:"";desc.version=d->version?d->version:"";
  if(d->features)for(unsigned i=0;i<256&&d->features[i];++i)desc.instrument|=!std::strcmp(d->features[i],CLAP_PLUGIN_FEATURE_INSTRUMENT);
  host.clap_version=CLAP_VERSION;host.host_data=this;host.name="AM Mod";host.vendor="AM Mod";host.url="https://github.com/AlekseyMalykh/am-mod";host.version="1";
  host.get_extension=extension;host.request_restart=request_restart;host.request_process=request_process;host.request_callback=request_callback;
  clap=f->create_plugin(f,&host,d->id);need(clap&&clap->init&&clap->destroy&&clap->activate&&clap->deactivate&&clap->start_processing&&clap->stop_processing&&clap->process&&clap->get_extension,"Invalid CLAP plugin interface");
  need(clap->init(clap),"CLAP plugin init refused");
  screen=static_cast<const sample_screen_t*>(clap->get_extension(clap,SAMPLE_SCREEN_CLAP));
  if(!screen)legacy_screen=static_cast<const melodee_screen_t*>(clap->get_extension(clap,MELODEE_SCREEN_CLAP));
  auto*ports=static_cast<const clap_plugin_audio_ports_t*>(clap->get_extension(clap,CLAP_EXT_AUDIO_PORTS));need(ports&&ports->count&&ports->get,"CLAP audio ports missing");
  unsigned ins=ports->count(clap,true),outs=ports->count(clap,false);need(ins<=1&&outs==1,"Unsupported CLAP audio buses");
  clap_audio_port_info_t pi{};need(ports->get(clap,0,false,&pi)&&pi.channel_count&&pi.channel_count<=2,"Unsupported CLAP output channels");desc.outputs=pi.channel_count;
  if(ins){need(ports->get(clap,0,true,&pi)&&pi.channel_count&&pi.channel_count<=2,"Unsupported CLAP input channels");desc.inputs=pi.channel_count;}
  auto*note_ports=static_cast<const clap_plugin_note_ports_t*>(clap->get_extension(clap,CLAP_EXT_NOTE_PORTS));
  if(note_ports&&note_ports->count&&note_ports->get&&note_ports->count(clap,true)){
   clap_note_port_info_t port{};need(note_ports->get(clap,0,true,&port),"Invalid CLAP note port");
   need(port.supported_dialects&(CLAP_NOTE_DIALECT_MIDI|CLAP_NOTE_DIALECT_CLAP),"Unsupported CLAP note dialect");
   dialect=port.supported_dialects&CLAP_NOTE_DIALECT_MIDI?CLAP_NOTE_DIALECT_MIDI:CLAP_NOTE_DIALECT_CLAP;
  }else need(!desc.instrument,"CLAP instrument has no note input");
  params=static_cast<const clap_plugin_params_t*>(clap->get_extension(clap,CLAP_EXT_PARAMS));
  if(params){need(params->count&&params->get_info,"Invalid CLAP parameter extension");unsigned total=params->count(clap);need(total<=max_parameters,"Unsupported CLAP parameter count");
   for(unsigned i=0;i<total;++i){clap_param_info_t info{};need(params->get_info(clap,i,&info)&&info.id!=CLAP_INVALID_ID&&std::isfinite(info.min_value)&&std::isfinite(info.max_value)&&info.max_value>=info.min_value&&std::isfinite(info.default_value),"Invalid CLAP parameter");
    info.name[CLAP_NAME_SIZE-1]=0;info.module[CLAP_PATH_SIZE-1]=0;Parameter p;p.id=info.id;p.name=info.name;p.module=info.module;p.minimum=info.min_value;p.maximum=info.max_value;p.initial=std::max(p.minimum,std::min(p.maximum,info.default_value));p.stepped=info.flags&CLAP_PARAM_IS_STEPPED;p.readonly=info.flags&CLAP_PARAM_IS_READONLY;desc.parameters.push_back(p);
   }
  }
  state=static_cast<const clap_plugin_state_t*>(clap->get_extension(clap,CLAP_EXT_STATE));
  need(clap->activate(clap,rate,1,capacity),"CLAP activation refused");activated=true;
 }
};
thread_local Instance::Impl*Instance::Impl::opening=nullptr;
thread_local Instance::Impl*Instance::Impl::processing=nullptr;
Instance::Instance(std::unique_ptr<Impl>p):p_(std::move(p)){}
Instance::~Instance()=default;
const Descriptor&Instance::descriptor()const{return p_->desc;}
std::unique_ptr<Instance>Instance::open(const char*path,Format format,const char*id,double rate,unsigned frames,std::string&error) noexcept {
 try{
  need(path&&*path&&std::isfinite(rate)&&rate>=8000&&rate<=192000&&frames&&frames<=8192,"Invalid plugin configuration");
  std::unique_ptr<Impl>p(new Impl);p->desc.path=path;p->desc.format=format;p->rate=rate;p->capacity=frames;
  auto slash=p->desc.path.find_last_of('/');p->directory=slash==std::string::npos?".":p->desc.path.substr(0,slash);
  /* Some upstream MPC SDK builds register process atexit callbacks without
   * a DSO-local handle (Sinewz 0.2.0). Their code must outlive all instances
   * and those callbacks. effClose/destroy still release each DSP instance. */
  p->library=dlopen(path,RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);need(p->library,dlerror()?"Plugin dependencies unavailable":"Plugin library unavailable");
  if(format==Format::Vst2)p->init_vst(id);else p->init_clap(id);
  if(format==Format::Vst2)p->init_module_units();
  p->input.resize(frames*2);p->output.resize(frames*2);p->last.resize(p->desc.parameters.size());
  p->values.resize(p->desc.parameters.size());p->events.resize(p->desc.parameters.size()+max_midi);
  p->feedback.reset(new std::atomic<float>[p->desc.parameters.size()]);
  p->applied.reset(new std::atomic<float>[p->desc.parameters.size()]);
  for(unsigned i=0;i<p->desc.parameters.size();++i)p->feedback[i].store(std::numeric_limits<float>::quiet_NaN());
  for(unsigned i=0;i<p->last.size();++i){auto&v=p->desc.parameters[i];p->last[i]=(float)(v.maximum==v.minimum?0:normalized((v.initial-v.minimum)/(v.maximum-v.minimum)));p->applied[i].store(p->last[i]);}
  error.clear();return std::unique_ptr<Instance>(new Instance(std::move(p)));
 }catch(const std::exception&e){error=e.what();return nullptr;}catch(...){error="Plugin creation failed";return nullptr;}
}
bool Instance::process(float*pcm,unsigned frames,const Midi*midi,unsigned count,const Transport&t,const float*parameters,unsigned n,
                       bool suppress_feedback) noexcept {
 struct FeedbackScope {
  std::atomic<bool> &flag;
  ~FeedbackScope(){flag.store(false,std::memory_order_release);}
 } feedback{p_->suppress_feedback};
 p_->suppress_feedback.store(suppress_feedback,std::memory_order_release);
 auto&s=*p_;if(!pcm||!frames||frames>s.capacity||count>max_midi||(count&&!midi)||n>s.last.size()||(n&&!parameters)||!std::isfinite(t.bpm)||t.bpm<20||t.bpm>999||!std::isfinite(t.beat))return false;
 for(unsigned i=0;i<count;++i)if(midi[i].offset>=frames||(i&&midi[i].offset<midi[i-1].offset)||midi[i].data[1]>127||midi[i].data[2]>127)return false;
 for(unsigned i=0;i<n;++i)if(!std::isfinite(parameters[i])||parameters[i]<0||parameters[i]>1)return false;
 try{
  Impl::AudioScope scope(&s);s.event_count=0;
  for(unsigned i=0;i<frames;++i){s.input[i]=pcm[2*i];s.input[s.capacity+i]=pcm[2*i+1];}
  // VST2 below processes in place; only CLAP consumes the separate output.
  if(!s.vst){std::fill_n(s.output.data(),frames,0.f);std::fill_n(s.output.data()+s.capacity,frames,0.f);}
  float*in[2]={s.input.data(),s.input.data()+s.capacity},*out[2]={s.output.data(),s.output.data()+s.capacity};
  if(s.vst){
   out[0]=in[0];out[1]=in[1]; // inMusic MPC contract: in-place planar float32
   for(unsigned i=0;i<n;++i)if(parameters[i]!=s.last[i]){s.vst->setParameter(s.vst,(int)i,parameters[i]);s.last[i]=parameters[i];s.applied[i].store(parameters[i],std::memory_order_release);}
   s.time.samplePos=(double)t.sample;s.time.sampleRate=s.rate;s.time.ppqPos=t.beat;s.time.tempo=t.bpm;s.time.timeSigNumerator=t.numerator;s.time.timeSigDenominator=t.denominator;
   s.time.flags=kVstPpqPosValid|kVstTempoValid|kVstTimeSigValid|(t.playing?kVstTransportPlaying:0);
   s.vst_events.numEvents=(int)count;
   for(unsigned i=0;i<count;++i){auto&e=s.vst_midi[i];e={};e.type=kVstMidiType;e.byteSize=sizeof(e);e.deltaFrames=(int)midi[i].offset;std::memcpy(e.midiData,midi[i].data,3);s.vst_events.events[i]=reinterpret_cast<VstEvent*>(&e);}
   if(count||s.desc.instrument)s.vst->dispatcher(s.vst,effProcessEvents,0,0,&s.vst_events,0);
   s.vst->processReplacing(s.vst,in,out,(int)frames);
  }else{
   if(!s.started){if(!s.clap->start_processing(s.clap))return false;s.started=true;}
   for(unsigned i=0;i<n;++i)if(parameters[i]!=s.last[i]&&!s.desc.parameters[i].readonly){auto&v=s.values[i];v={};v.header.size=sizeof(v);v.header.type=CLAP_EVENT_PARAM_VALUE;v.param_id=s.desc.parameters[i].id;v.note_id=v.port_index=v.channel=v.key=-1;
    auto&p=s.desc.parameters[i];v.value=p.minimum+parameters[i]*(p.maximum-p.minimum);if(p.stepped)v.value=std::round(v.value);
    s.events[s.event_count++]=&v.header;s.last[i]=parameters[i];
   }
   for(unsigned i=0;i<count;++i){unsigned status=midi[i].data[0]&0xf0u;
    if(s.dialect==CLAP_NOTE_DIALECT_CLAP&&(status==0x90||status==0x80)){auto&e=s.notes[i];e={};e.header.size=sizeof(e);e.header.time=midi[i].offset;e.header.type=status==0x90&&midi[i].data[2]?CLAP_EVENT_NOTE_ON:CLAP_EVENT_NOTE_OFF;e.note_id=-1;e.port_index=0;e.channel=midi[i].data[0]&15;e.key=midi[i].data[1];e.velocity=midi[i].data[2]/127.;s.events[s.event_count++]=&e.header;}
    else if(s.dialect==CLAP_NOTE_DIALECT_MIDI){auto&e=s.midi[i];e={};e.header.size=sizeof(e);e.header.time=midi[i].offset;e.header.type=CLAP_EVENT_MIDI;std::memcpy(e.data,midi[i].data,3);s.events[s.event_count++]=&e.header;}
   }
   clap_input_events_t inputs{&s,Impl::count,Impl::get};clap_output_events_t outputs{&s,Impl::push};
   clap_audio_buffer_t ib{},ob{};ib.data32=in;ib.channel_count=s.desc.inputs;ob.data32=out;ob.channel_count=s.desc.outputs;
   clap_event_transport_t transport{};transport.header.size=sizeof(transport);transport.header.type=CLAP_EVENT_TRANSPORT;transport.flags=CLAP_TRANSPORT_HAS_TEMPO|CLAP_TRANSPORT_HAS_BEATS_TIMELINE|CLAP_TRANSPORT_HAS_TIME_SIGNATURE|(t.playing?CLAP_TRANSPORT_IS_PLAYING:0);transport.tempo=t.bpm;transport.song_pos_beats=(clap_beattime)std::llround(t.beat*CLAP_BEATTIME_FACTOR);transport.tsig_num=(uint16_t)t.numerator;transport.tsig_denom=(uint16_t)t.denominator;
   // Processing time is independent of song seeks, loops and stopped transport.
   clap_process_t process{};process.steady_time=s.steady_time;process.frames_count=frames;process.transport=&transport;process.audio_inputs=s.desc.inputs?&ib:nullptr;process.audio_inputs_count=s.desc.inputs?1:0;process.audio_outputs=&ob;process.audio_outputs_count=1;process.in_events=&inputs;process.out_events=&outputs;
   if(s.steady_time>=0)s.steady_time=s.steady_time<=INT64_MAX-frames?s.steady_time+frames:-1;
   // The plugin, not an amplitude threshold, authorizes sleep. Preserve
   // requests posted during process() until the next audio callback.
   bool wake=(s.requests.fetch_and(~2u,std::memory_order_acq_rel)&2u)!=0;
   bool zero=!s.desc.instrument&&s.desc.inputs==2;
   for(unsigned j=0;zero&&j<frames;++j)zero=in[0][j]==0.f&&in[1][j]==0.f;
   const auto&prev=s.previous_transport;
   bool unchanged=t.playing==prev.playing&&t.bpm==prev.bpm&&t.numerator==prev.numerator&&
       t.denominator==prev.denominator&&frames==s.previous_frames&&
       (t.playing?(prev.sample<=INT64_MAX-frames&&t.sample==prev.sample+frames&&
                    std::fabs(t.beat-prev.beat-frames*t.bpm/(60.*s.rate))<1e-8):
                   (t.sample==prev.sample&&t.beat==prev.beat));
   s.previous_transport=t;s.previous_frames=frames;
   if(s.sleeping&&zero&&!wake&&!count&&!s.event_count&&unchanged)return true;
   s.sleeping=false;
   auto status=s.clap->process(s.clap,&process);
   if(status==CLAP_PROCESS_ERROR)return false;
   if(status==CLAP_PROCESS_SLEEP&&zero){
    s.sleeping=true;
    for(unsigned j=0;j<frames;++j)if(out[0][j]!=0.f||out[1][j]!=0.f){s.sleeping=false;break;}
   }
  }
  // Validate both private planes before committing any output. This
  // removes the unconditional dry backup in the live FX path.
  const float *left=out[0],*right=s.desc.outputs==1?left:out[1];
  unsigned i=0;
#if defined(__aarch64__) || defined(__SSE2__)
  using Bits=std::uint32_t __attribute__((vector_size(16)));
  Bits invalid{};
  for(;i+4<=frames;i+=4){
   Bits a,b;
   std::memcpy(&a,left+i,sizeof a);std::memcpy(&b,right+i,sizeof b);
   invalid|=(Bits)((a&0x7f800000u)==0x7f800000u);
   invalid|=(Bits)((b&0x7f800000u)==0x7f800000u);
  }
  if(invalid[0]|invalid[1]|invalid[2]|invalid[3])return false;
#endif
  for(;i<frames;++i)if(!std::isfinite(left[i])||!std::isfinite(right[i]))return false;
  for(i=0;i<frames;++i){pcm[2*i]=left[i];pcm[2*i+1]=right[i];}
  return true;
 }catch(...){return false;}
}
std::vector<unsigned char>Instance::save_state(){
 auto&s=*p_;std::vector<unsigned char>out;
 if(s.vst){if(!(s.vst->flags&effFlagsProgramChunks))return out;void*data=nullptr;auto n=s.vst->dispatcher(s.vst,effGetChunk,0,0,&data,0);need(n>=0&&(std::size_t)n<=max_state&&(!n||data),"Invalid VST2 state");if(n)out.assign((unsigned char*)data,(unsigned char*)data+n);return out;}
 if(!s.state||!s.state->save)return out;
 clap_ostream_t stream{};stream.ctx=&out;stream.write=[](const clap_ostream_t*stream,const void*data,uint64_t n)->int64_t{auto&v=*static_cast<std::vector<unsigned char>*>(stream->ctx);if(n>max_state-v.size())return -1;try{auto*p=(const unsigned char*)data;v.insert(v.end(),p,p+n);return (int64_t)n;}catch(...){return -1;}};
 need(s.state->save(s.clap,&stream),"CLAP state save failed");return out;
}
bool Instance::load_state(const unsigned char*data,std::size_t size){
 auto&s=*p_;s.sleeping=false;if(size>max_state||(!data&&size))return false;
 try{
  if(s.vst){if(!(s.vst->flags&effFlagsProgramChunks))return !size;s.vst->dispatcher(s.vst,effSetChunk,0,(VstIntPtr)size,const_cast<unsigned char*>(data),0);for(unsigned i=0;i<s.last.size();++i){s.last[i]=(float)normalized(s.vst->getParameter(s.vst,(int)i));s.applied[i].store(s.last[i],std::memory_order_release);}return true;}
  if(!s.state||!s.state->load)return !size;
  struct Reader{const unsigned char*data;std::size_t size,at;};Reader r{data,size,0};
  clap_istream_t stream{};stream.ctx=&r;stream.read=[](const clap_istream_t*stream,void*out,uint64_t n)->int64_t{auto&r=*static_cast<Reader*>(stream->ctx);n=std::min<uint64_t>(n,r.size-r.at);if(n)std::memcpy(out,r.data+r.at,(std::size_t)n);r.at+=(std::size_t)n;return (int64_t)n;};
  if(!s.state->load(s.clap,&stream))return false;
  for(unsigned i=0;i<s.last.size();++i){double value;auto&p=s.desc.parameters[i];if(s.params->get_value&&s.params->get_value(s.clap,p.id,&value)&&std::isfinite(value))s.last[i]=(float)(p.maximum==p.minimum?0:normalized((value-p.minimum)/(p.maximum-p.minimum)));}
  return true;
 }catch(...){return false;}
}
bool Instance::button_parameter(unsigned index)const noexcept{
 if(index>=p_->desc.parameters.size()||p_->desc.parameters[index].readonly)return false;
 const auto&p=p_->desc.parameters[index];return p_->vst?index<p_->switches.size()&&p_->switches[index]:p.stepped&&p.maximum-p.minimum==1;
}
bool parameter_numeric_text(const Parameter&p,float v,char*out,unsigned capacity) noexcept {
 if(!out||!capacity||!std::isfinite(v))return false;
 double value=p.minimum+normalized(v)*(p.maximum-p.minimum);
 if(p.stepped)value=std::round(value);
 std::snprintf(out,capacity,p.stepped?"%.0f":"%.3f",value);return true;
}
bool Instance::value_text(unsigned i,float v,char*out,unsigned capacity)const{
 if(!out||!capacity||i>=p_->desc.parameters.size()||!std::isfinite(v))return false;
 out[0]=0;
 auto&p=p_->desc.parameters[i];double value=p.minimum+normalized(v)*(p.maximum-p.minimum);
 if(p_->vst){
  if(i<p_->module_percent.size()&&p_->module_percent[i]){std::snprintf(out,capacity,"%.0f %%",normalized(v)*100);return true;}
  /* Minicosm 1.2.1 normalized transfer curves, verified against its real ARM
   * dispatcher. Draft formatting must not temporarily write a live parameter. */
  if(p_->desc.id=="vst2:47634d63"){
   double x=normalized(v);
   if(i==3){std::snprintf(out,capacity,"%.1f BPM",30.+270.*x*x);return true;}
   if(i==8){if(x==0)std::snprintf(out,capacity,"Closed");else if(x>.99)std::snprintf(out,capacity,"Open");else{double hz=20.*std::pow(1000.,x);if(hz>=1000)std::snprintf(out,capacity,"%.1f kHz",hz/1000.);else std::snprintf(out,capacity,"%.0f Hz",hz);}return true;}
   if(i==13||i==28){if(x==0)std::snprintf(out,capacity,"-inf dB");else{double db=x<=.75?40.*std::log10(x/.75):i==28?36.*(x-.75):40.*std::log10(x/.75);std::snprintf(out,capacity,"%+.1f dB",db);}return true;}
   if(i==17){double speed=std::pow(2.,4*x-2);if(speed<.3)std::snprintf(out,capacity,"1/4 x");else if(speed>.45&&speed<.6)std::snprintf(out,capacity,"1/2 x");else std::snprintf(out,capacity,"%.2f x",speed);return true;}
   if(i==19){double db=36*x-24;std::snprintf(out,capacity,db>.05?"+%.1f dB":"%.1f dB",std::fabs(db)<.05?0.:db);return true;}
   if(i==21){if(x==0)std::snprintf(out,capacity,"Off");else std::snprintf(out,capacity,"+-%.0f ct",70*x*x);return true;}
   if(i==29){double seconds=10*std::pow(x,2.5);if(seconds<.01)std::snprintf(out,capacity,"Instant");else std::snprintf(out,capacity,"%.2f s",seconds);return true;}
  }
  // VST2 formats its current value only. Never set a live parameter just to
  // obtain a label: that would also fire trigger parameters such as Tap.
  // getParameter may return a quantized choice (e.g. 1/3) after the host
  // sent 0.34. Its display still belongs to that applied host request.
  const bool applied=std::fabs(p_->applied[i].load(std::memory_order_acquire)-v)<1e-6f;
  const bool current=std::fabs(p_->vst->getParameter(p_->vst,(int)i)-v)<1e-6f;
  if(applied||current){
   char display[256]{},unit[256]{};
   p_->vst->dispatcher(p_->vst,effGetParamDisplay,(int)i,0,display,0);
   p_->vst->dispatcher(p_->vst,effGetParamLabel,(int)i,0,unit,0);display[255]=unit[255]=0;
   if(display[0]){
    // Many MPC VSTs already include units, or return words such as Open.
    // Append the separate unit only to a bare numeric display.
    char*end=nullptr;std::strtod(display,&end);while(end&&*end==' ')++end;
    bool bare=end&&end!=display&&!*end&&unit[0];
    std::snprintf(out,capacity,"%s%s%s",display,bare?" ":"",bare?unit:"");return true;
   }
  }
  // An unapplied VST2 value has no portable author text. Show its numeric
  // position immediately; an applied value uses the plugin's label above.
  // Formatting does not send parameter or trigger commands to the DSP.
  if(i<p_->switches.size()&&p_->switches[i]){std::snprintf(out,capacity,normalized(v)>=.5?"On":"Off");return true;}
  return parameter_numeric_text(p,v,out,capacity);
 }
 if(p.stepped)value=std::round(value);
 if(p_->params&&p_->params->value_to_text&&p_->params->value_to_text(p_->clap,p.id,value,out,capacity)){out[capacity-1]=0;return true;}
 return parameter_numeric_text(p,v,out,capacity);
}
unsigned Instance::service_control(){
 auto&s=*p_;unsigned requested=s.requests.fetch_and(s.clap?2u:0u);
 if((requested&4)&&s.clap&&s.clap->on_main_thread)s.clap->on_main_thread(s.clap);
 return requested&1u;
}
// Audio consumes CLAP request_process independently. This
// needs no UI/DSP ownership handoff; only restart and main callbacks do.
bool Instance::control_pending()const noexcept{return (p_->requests.load(std::memory_order_acquire)&5u)!=0;}
std::vector<float> Instance::parameter_values()const{
 auto&s=*p_;std::vector<float> result=s.last;
 for(unsigned i=0;i<result.size();++i){auto&p=s.desc.parameters[i];double value=0;
  if(s.vst)value=s.vst->getParameter(s.vst,(int)i);
  else if(!s.params||!s.params->get_value||!s.params->get_value(s.clap,p.id,&value))continue;
  else value=p.maximum==p.minimum?0:(value-p.minimum)/(p.maximum-p.minimum);
  if(std::isfinite(value))result[i]=(float)normalized(value);
 }
 return result;
}
bool Instance::has_screen()const noexcept{
 return (p_->screen&&p_->screen->draw&&p_->screen->input&&p_->screen->controls)||
        (p_->legacy_screen&&p_->legacy_screen->draw&&p_->legacy_screen->input&&p_->legacy_screen->controls);
}
bool Instance::screen_draw(const sample_screen_frame_t&frame) noexcept{
 if(!has_screen()||!frame.pixels||frame.width<240||frame.width>320||frame.height>240||frame.stride<frame.width||
    frame.area>1||frame.height<(frame.area?96u:160u))return false;
 try{
  const void*plugin=p_->clap?static_cast<const void*>(p_->clap):static_cast<const void*>(p_->vst);
  if(p_->screen)return p_->screen->draw(plugin,&frame);
  // The earlier ABI promises fixed sizes, unlike the resizable Sample ABI.
  if(frame.width!=320||frame.height!=(frame.area?144u:218u))return false;
  melodee_screen_frame_t legacy{};
  static_assert(sizeof(legacy)==sizeof(frame),"legacy screen frame layout");
  std::memcpy(&legacy,&frame,sizeof(legacy));legacy.reserved=0;
  return p_->legacy_screen->draw(plugin,&legacy);
 }catch(...){return false;}
}
bool Instance::screen_input(const sample_screen_input_t&input) noexcept{
 if(!has_screen()||input.kind>SAMPLE_SCREEN_ERASE)return false;
 try{
  const void*plugin=p_->clap?static_cast<const void*>(p_->clap):static_cast<const void*>(p_->vst);
  p_->redraw.fetch_or(1);
  if(p_->screen)return p_->screen->input(plugin,&input);
  if(input.kind>MELODEE_SCREEN_STEP)return false;
  melodee_screen_input_t legacy{input.kind,input.value,input.shift};
  return p_->legacy_screen->input(plugin,&legacy);
 }catch(...){return false;}
}
void Instance::screen_controls(unsigned indices[3])const noexcept{
 if(!indices)return;
 for(unsigned i=0;i<3;++i)indices[i]=UINT32_MAX;
 if(!has_screen())return;
 try{
  uint32_t ids[3]={UINT32_MAX,UINT32_MAX,UINT32_MAX};
  const void*plugin=p_->clap?static_cast<const void*>(p_->clap):static_cast<const void*>(p_->vst);
  if(p_->screen)p_->screen->controls(plugin,ids);else p_->legacy_screen->controls(plugin,ids);
  for(unsigned k=0;k<3;++k)for(unsigned i=0;i<p_->desc.parameters.size();++i)
   if(p_->desc.parameters[i].id==ids[k]&&!p_->desc.parameters[i].readonly)indices[k]=i;
 }catch(...){}
}
unsigned Instance::screen_redraw() noexcept{return p_->redraw.exchange(0,std::memory_order_acq_rel);}
bool Instance::parameter_feedback(float*out,unsigned count) noexcept{
 if(!out||count!=p_->desc.parameters.size())return false;
 bool changed=false;
 for(unsigned i=0;i<count;++i){float value=p_->feedback[i].exchange(std::numeric_limits<float>::quiet_NaN(),std::memory_order_acq_rel);
  if(std::isfinite(value)){out[i]=value;changed=true;}}
 return changed;
}
}
