#include "external_plugin_runtime.h"
#include "arrange_playback_live.h"
#pragma weak pt_arr_auto_plugin_values
#include "audio_load.h"
#include "external_plugin_wire.h"
#include "external_plugin_skin.h"
#include "mixer_model.h"
#include "pattern_tools.h"
#pragma weak pt_arr_synth_external_states
#include "third_party/nlohmann/json.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
extern "C" int fx_native_external_position(const struct fx_backend*,void*,uint64_t*) __attribute__((weak));
extern "C" void am_synth_slot_quiet(unsigned,unsigned,int) __attribute__((weak));
namespace {
using namespace am_external;using Json=nlohmann::json;
constexpr std::size_t memory_limit=64u*1024u*1024u,archive_limit=32u*1024u*1024u;
std::atomic<uint64_t>audio_gaps[3]{}; // FX owner collision, instrument owner collision, DSP error
void need(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
thread_local char failure[256]{};
thread_local std::string ui_failure;
thread_local bool offline_creation=false;
void error(const char*why){std::snprintf(failure,sizeof failure,"%s",why?why:"External plugin error");}
uint64_t hash_bytes(uint64_t h,const void*p,std::size_t n){auto*b=static_cast<const unsigned char*>(p);for(std::size_t i=0;i<n;++i)h=(h^b[i])*UINT64_C(1099511628211);return h;}
uint64_t hash_text(const std::string&s){return hash_bytes(UINT64_C(14695981039346656037),s.data(),s.size());}
std::string hex(const std::vector<unsigned char>&b){static const char*d="0123456789abcdef";std::string s;s.reserve(b.size()*2);for(auto c:b){s.push_back(d[c>>4]);s.push_back(d[c&15]);}return s;}
std::vector<unsigned char>unhex(const std::string&s,std::size_t limit){
 need(s.size()%2==0&&s.size()/2<=limit,"Invalid external plugin archive size");std::vector<unsigned char>b;b.reserve(s.size()/2);
 auto digit=[](char c)->unsigned{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;throw std::runtime_error("Invalid external plugin archive hex");};
 for(std::size_t i=0;i<s.size();i+=2)b.push_back((unsigned char)((digit(s[i])<<4)|digit(s[i+1])));return b;
}
std::string package_root(std::string path){
 auto at=path.find_last_of('/');path=at==std::string::npos?".":path.substr(0,at);auto leaf=path.substr(path.find_last_of('/')+1);
 if(leaf=="VST"||leaf=="VST2"||leaf=="CLAP"||leaf=="bin")path=path.substr(0,path.find_last_of('/'));return path;
}
void relative_path(const std::string&path){
 need(!path.empty()&&path.size()<4096&&path[0]!='/'&&path.find('\\')==std::string::npos&&path.find('\0')==std::string::npos,"Invalid stored plugin path");
 std::size_t start=0;do{auto end=path.find('/',start);auto part=path.substr(start,end-start);need(!part.empty()&&part!="."&&part!="..","Stored plugin path escapes VST2 Plugins");if(end==std::string::npos)break;start=end+1;}while(true);
}
struct Entry {
 CatalogEntry source;uint32_t id=0;fx_catalog_entry catalog{};std::string display;
 explicit Entry(CatalogEntry s):source(std::move(s)){
  relative_path(source.relative_path);id=0x58000000u|(uint32_t)(hash_text(source.relative_path+"\n"+source.descriptor.id)&0xffffffu);
  display=source.descriptor.name+(source.descriptor.format==Format::Vst2?" [VST2]":" [CLAP]");
  catalog.id=id;catalog.name=display.c_str();catalog.category=source.descriptor.format==Format::Vst2?"VST2":"CLAP";
  catalog.count=(unsigned)source.descriptor.parameters.size();
  for(unsigned i=0;i<std::min(32u,catalog.count);++i){auto&p=source.descriptor.parameters[i];catalog.parameter[i]=p.name.c_str();catalog.defaults[i]=(float)(p.maximum==p.minimum?0:(p.initial-p.minimum)/(p.maximum-p.minimum));}
 }
};
struct Base {Entry*entry=nullptr;Descriptor descriptor;std::string relative,binary,bundle;std::vector<unsigned char>chunk;uint64_t key=0,identity=0;};
struct Snapshot {std::shared_ptr<const Base>base;std::vector<float>values;uint64_t key=0;};
struct Handle {
 struct ButtonEvent {unsigned parameter,kind;float value;};
 ButtonEvent buttons[64]{};std::atomic<unsigned>button_head{0},button_tail{0};
 std::vector<float>button_values,button_baseline,block_values,automation_values;
 std::atomic<bool> automation_dirty{false};
 std::vector<unsigned char>button_override,button_held;unsigned held_buttons=0;
 const Snapshot*values_snapshot=nullptr;std::atomic<unsigned>values_serial{0};unsigned values_seen=0;
 const Snapshot*snapshot=nullptr;std::unique_ptr<Instance>instance;std::unique_ptr<Skin>skin;
 std::atomic<const Snapshot*>ui_snapshot{nullptr};fx_backend backend{};
 std::atomic<int>fault{0};double rate=44100;uint64_t frame=0,block=0,offset=0;bool have_block=false;
 std::atomic<unsigned>owner{0};std::atomic<bool>capture{false};
 std::atomic<uint64_t>rendered{0},capture_after{0};
 std::atomic<const Snapshot*>processed_snapshot{nullptr};
 uint64_t instrument_id=0,note_tokens[128]{};int bend=8192,mod=0;
 std::atomic<bool> input_instrument{false};
 float dry[512]{};std::string skin_error;
};
struct Global {
 std::mutex mutex,live_mutex;std::vector<std::unique_ptr<Entry>>entries;
 std::map<uint64_t,std::shared_ptr<const Base>>bases;
 std::map<uint64_t,std::unique_ptr<Snapshot>>snapshots;
 std::vector<Handle*>live;std::size_t bytes=0;
 std::thread worker;std::atomic<int>status{0};std::atomic<bool>done{false};
 std::vector<CatalogEntry>scanned;std::string scan_error;
};
Global&global(){static auto*g=new Global;return *g;}
// Caller holds live_mutex. Prepared/applied instances take priority; a draft
// parameter vector can use the same DSP base without crossing clone identities.
Handle*ui_handle_locked(const Snapshot*desired){
 // The Mixer edits Input Synth. A matching Arrange copy may have been
 // created later, but its private DSP state is not the keyboard's state.
 if(desired->base->descriptor.instrument){
  for(auto it=global().live.rbegin();it!=global().live.rend();++it){
   auto*h=*it;
   auto*applied=h->ui_snapshot.load(std::memory_order_acquire);
   if(h->input_instrument.load(std::memory_order_acquire)&&h->instance&&applied==desired)return h;
  }
 }
 for(unsigned pass=0;pass<2;++pass)for(auto it=global().live.rbegin();it!=global().live.rend();++it){
  auto*h=*it;auto*applied=h->ui_snapshot.load(std::memory_order_acquire);
  if(!applied||!h->instance)continue;
  if(pass?applied->base->key==desired->base->key:applied->key==desired->key)return h;
 }
 return nullptr;
}
// Audio owner only. A command remains effective across coalesced parameter
// snapshots until that parameter is explicitly edited by the control owner.
const float*audio_values(Handle*h){
 const auto&values=h->snapshot->values;
 unsigned tail=h->button_tail.load(std::memory_order_relaxed),head=h->button_head.load(std::memory_order_acquire);
 unsigned serial=h->values_serial.load(std::memory_order_acquire);
 if(h->values_snapshot==h->snapshot&&h->values_seen==serial&&tail==head)return h->block_values.data();
 for(unsigned i=0;i<values.size();++i){
  if(h->button_baseline[i]!=values[i]){if(tail==head)h->button_override[i]=0;h->button_baseline[i]=values[i];}
  h->block_values[i]=h->button_override[i]?h->button_values[i]:values[i];
 }
 if(tail!=head){const auto&e=h->buttons[tail%64];unsigned i=e.parameter;
  h->button_values[i]=e.kind==1?(h->block_values[i]>=.5f?0.f:1.f):e.value;
  h->button_override[i]=(unsigned char)e.kind;h->block_values[i]=h->button_values[i];
  h->button_tail.store(tail+1,std::memory_order_release);
 }
 h->values_snapshot=h->snapshot;h->values_seen=serial;
 return h->block_values.data();
}
float normalized_value(const Parameter&p,float value){
 if(p.stepped&&p.maximum>p.minimum)
  value=(float)((std::round(p.minimum+value*(p.maximum-p.minimum))-p.minimum)/(p.maximum-p.minimum));
 return std::max(0.f,std::min(1.f,value));
}
unsigned ui_automation(const Snapshot &snapshot,am_auto_plugin_value changes[AM_AUTO_PLUGIN_LANES]){
 if(!snapshot.base->identity||!pt_arr_auto_plugin_values||!am_arrange_playback_automation_clock)return 0;
 uint64_t epoch,lap;
 const auto tick=am_arrange_playback_automation_clock(&epoch,&lap);
 return tick>=0?pt_arr_auto_plugin_values(epoch,snapshot.base->identity,tick,changes):0;
}
float ui_parameter_value(const Snapshot &snapshot,unsigned index){
 am_auto_plugin_value changes[AM_AUTO_PLUGIN_LANES];
 const unsigned count=ui_automation(snapshot,changes);
 for(unsigned i=0;i<count;++i)if(changes[i].parameter==index)
  return normalized_value(snapshot.base->descriptor.parameters[index],changes[i].value);
 return snapshot.values[index];
}
bool process_automated(Handle*h,float*pcm,unsigned frames,const Midi *midi,unsigned count,const Transport&t){
 const float *values=audio_values(h);
 const auto &base=*h->snapshot->base;
 const auto size=(unsigned)h->snapshot->values.size();
 uint64_t epoch;long double tick;
 am_auto_plugin_value changes[AM_AUTO_PLUGIN_LANES];
 const unsigned used=base.identity&&pt_arr_auto_plugin_values&&am_arrange_playback_automation_position&&
     am_arrange_playback_automation_position(&epoch,&tick)?
     pt_arr_auto_plugin_values(epoch,base.identity,tick,changes):0;
 if(used){
  std::copy(values,values+size,h->automation_values.begin());
  for(unsigned i=0;i<used;++i){
   const auto &change=changes[i];
   if(change.parameter<size&&!base.descriptor.parameters[change.parameter].readonly)
    h->automation_values[change.parameter]=normalized_value(base.descriptor.parameters[change.parameter],change.value);
  }
  values=h->automation_values.data();
 }
 // Keep host automation out of DSP echoes and any state chunk captured for the project.
 const bool restoring=h->automation_dirty.load(std::memory_order_relaxed);
 if(used)h->automation_dirty.store(true,std::memory_order_release);
 const bool ok=h->instance->process(pcm,frames,midi,count,t,values,size,used||restoring);
 if(!used&&restoring&&ok)h->automation_dirty.store(false,std::memory_order_release);
 return ok;
}
struct InstrumentSlot {
 std::atomic<Handle*>pending{nullptr},retired{nullptr};
 Handle*audio=nullptr,*control=nullptr;uint64_t target=0,id=0;
 std::atomic<int>selected{0};
};
InstrumentSlot instruments[9];
Handle*const builtin=reinterpret_cast<Handle*>(uintptr_t(1));
Entry*find_locked(uint32_t id){for(auto&e:global().entries)if(e->id==id)return e.get();return nullptr;}
Entry*install_locked(CatalogEntry s){
 auto candidate=std::unique_ptr<Entry>(new Entry(std::move(s)));auto*old=find_locked(candidate->id);
 if(old){need(old->source.relative_path==candidate->source.relative_path&&old->source.descriptor.id==candidate->source.descriptor.id,"External plugin identity hash collision");
  if(candidate->source.available){old->source.available=true;old->source.cache_path=candidate->source.cache_path;old->source.binary_sha256=candidate->source.binary_sha256;old->source.bundle_sha256=candidate->source.bundle_sha256;}return old;}
 need(global().entries.size()<256,"Too many external plugin identities");auto*result=candidate.get();global().entries.push_back(std::move(candidate));return result;
}
const Snapshot*find_snapshot_locked(uint64_t id){auto it=global().snapshots.find(id);return it==global().snapshots.end()?nullptr:it->second.get();}
const Snapshot*resolve(uint64_t id){std::lock_guard<std::mutex>lock(global().mutex);return find_snapshot_locked(id);}
uint64_t base_key(const Base&b){
 auto d=b.descriptor;d.path.clear();auto packet=encode_descriptor(d);uint64_t h=hash_bytes(hash_text(b.relative),packet.data(),packet.size());
 h=hash_bytes(h,b.binary.data(),b.binary.size());h=hash_bytes(h,b.bundle.data(),b.bundle.size());h=hash_bytes(h,b.chunk.data(),b.chunk.size());
 if(b.identity)h=hash_bytes(h,&b.identity,sizeof b.identity);return h?h:1;
}
uint64_t fresh_identity(){static std::atomic<uint64_t>serial{(uint64_t)std::chrono::steady_clock::now().time_since_epoch().count()};return serial.fetch_add(1)+1;}
std::shared_ptr<const Base>intern_base_locked(std::shared_ptr<Base>b){
 b->key=base_key(*b);auto it=global().bases.find(b->key);if(it!=global().bases.end()){
  const auto&old=*it->second;need(old.identity==b->identity&&old.relative==b->relative&&old.binary==b->binary&&old.bundle==b->bundle&&old.chunk==b->chunk&&encode_descriptor(old.descriptor)==encode_descriptor(b->descriptor),"External plugin base hash collision");return it->second;}
 auto bytes=b->chunk.size()+encode_descriptor(b->descriptor).size()+sizeof(Base);
 need(global().bases.size()<512&&global().bytes+bytes<=memory_limit,"External plugin state memory limit reached");global().bytes+=bytes;
 global().bases.emplace(b->key,b);return b;
}
const Snapshot*intern_locked(std::shared_ptr<const Base>base,std::vector<float>values){
 need(values.size()==base->descriptor.parameters.size(),"External parameter vector size mismatch");
 for(float v:values)need(std::isfinite(v)&&v>=0&&v<=1,"Invalid external parameter value");
 uint64_t key=hash_bytes(base->key,values.data(),values.size()*sizeof(float));if(!key)key=1;
 if(auto*old=find_snapshot_locked(key)){need(old->base->key==base->key&&old->values==values,"External state hash collision");return old;}
 need(global().snapshots.size()<8192&&global().bytes+values.size()*sizeof(float)+sizeof(Snapshot)<=memory_limit,"External plugin history memory limit reached");
 std::unique_ptr<Snapshot>s(new Snapshot);s->base=std::move(base);s->values=std::move(values);s->key=key;
 global().bytes+=s->values.size()*sizeof(float)+sizeof(Snapshot);auto*result=s.get();global().snapshots.emplace(key,std::move(s));return result;
}
bool available(const Base&b){auto&e=b.entry->source;return e.available&&e.binary_sha256==b.binary&&e.bundle_sha256==b.bundle;}
std::vector<Entry*>effects_locked(){std::vector<Entry*>v;for(auto&e:global().entries)if(e->source.available&&!e->source.descriptor.instrument)v.push_back(e.get());return v;}
float initial(const Parameter&p){return (float)(p.maximum==p.minimum?0:(p.initial-p.minimum)/(p.maximum-p.minimum));}
Json base_json(const Base&b){auto d=b.descriptor;d.path.clear();Json data{{"id",b.key},{"descriptor",hex(encode_descriptor(d))},{"path",b.relative},{"binary",b.binary},{"bundle",b.bundle},{"chunk",hex(b.chunk)}};if(b.identity)data["instance"]=b.identity;return data;}
}
namespace am_external {
bool start_catalog(const CatalogOptions&options)noexcept{
 try{auto&g=global();std::lock_guard<std::mutex>lock(g.mutex);if(g.worker.joinable()||g.status.load()==1)return false;g.status=1;g.done=false;
  g.worker=std::thread([options](){auto&g=global();std::string error;auto entries=scan_catalog(options,error);
   {std::lock_guard<std::mutex>lock(g.mutex);g.scanned=std::move(entries);g.scan_error=std::move(error);}g.done.store(true,std::memory_order_release);});return true;
 }catch(const std::exception&e){error(e.what());global().status=-1;return false;}catch(...){error("Cannot start plugin catalog worker");global().status=-1;return false;}
}
}
extern "C" int am_external_start(const char*card,const char*cache,const char*probe){
 CatalogOptions options;options.card_root=card?card:"";options.cache_root=cache?cache:"/tmp/am-external-plugins";
 options.probe={probe?probe:"/run/mpc-trial-app/external-plugin-probe"};return am_external::start_catalog(options);
}
extern "C" void am_external_bootstrap(){
 int fd=open("/run/mpc-trial-app/storage-meta/save-path",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return;
 char path[4096]{};auto n=read(fd,path,sizeof(path)-1);close(fd);if(n<=0)return;
 while(n&&path[n-1]=='\n')path[--n]=0;const char*suffix="/MPC-Sample";auto bytes=std::strlen(suffix);
 if(n<=(ssize_t)bytes||std::strncmp(path,"/media/",7)||std::strcmp(path+n-bytes,suffix))return;
 path[n-bytes]=0;
 am_external_start(path,"/run/mpc-trial-app/external-plugin-cache","/run/mpc-trial-app/external-plugin-probe");
}
extern "C" void am_external_tick(){
 auto&g=global();if(!g.done.exchange(false,std::memory_order_acq_rel))return;
 if(g.worker.joinable())g.worker.join();
 try{std::lock_guard<std::mutex>lock(g.mutex);need(g.scan_error.empty(),g.scan_error.c_str());
  for(auto&e:g.scanned)if(e.available)install_locked(std::move(e));g.scanned.clear();g.status=2;
 }catch(const std::exception&e){error(e.what());g.status=-1;}catch(...){error("Cannot publish external plugin catalog");g.status=-1;}
}
extern "C" int am_external_scan_status(){return global().status.load();}
extern "C" const char*am_external_error(){return failure;}
extern "C" unsigned am_external_catalog_count(){std::lock_guard<std::mutex>lock(global().mutex);unsigned n=0;for(auto&e:global().entries)n+=e->source.available&&!e->source.descriptor.instrument;return n;}
extern "C" unsigned am_external_instrument_count(){std::lock_guard<std::mutex>lock(global().mutex);unsigned n=0;for(auto&e:global().entries)n+=e->source.available&&e->source.descriptor.instrument;return n;}
extern "C" const fx_catalog_entry*am_external_instrument_at(unsigned index){std::lock_guard<std::mutex>lock(global().mutex);for(auto&e:global().entries)if(e->source.available&&e->source.descriptor.instrument&&index--==0)return &e->catalog;return nullptr;}
extern "C" uint64_t am_external_instrument_state(unsigned index){
 try{std::lock_guard<std::mutex>lock(global().mutex);Entry*entry=nullptr;for(auto&e:global().entries)if(e->source.available&&e->source.descriptor.instrument&&index--==0){entry=e.get();break;}if(!entry)return 0;
  std::shared_ptr<Base>b(new Base);b->entry=entry;b->descriptor=entry->source.descriptor;b->descriptor.path.clear();b->relative=entry->source.relative_path;b->binary=entry->source.binary_sha256;b->bundle=entry->source.bundle_sha256;
  b->identity=fresh_identity();auto base=intern_base_locked(std::move(b));std::vector<float>values;for(const auto&p:base->descriptor.parameters)values.push_back(initial(p));return intern_locked(base,std::move(values))->key;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot select external instrument");return 0;}
}
extern "C" const fx_catalog_entry*am_external_catalog_at(unsigned index){std::lock_guard<std::mutex>lock(global().mutex);for(auto&e:global().entries)if(e->source.available&&!e->source.descriptor.instrument&&index--==0)return &e->catalog;return nullptr;}
extern "C" const fx_catalog_entry*am_external_catalog_find(uint32_t id){std::lock_guard<std::mutex>lock(global().mutex);auto*e=find_locked(id);return e?&e->catalog:nullptr;}
extern "C" unsigned am_external_parameter_count(uint32_t id){auto*e=am_external_catalog_find(id);return e?e->count:0;}
extern "C" const char*am_external_parameter_name(uint32_t id,unsigned index){std::lock_guard<std::mutex>lock(global().mutex);auto*e=find_locked(id);return e&&index<e->source.descriptor.parameters.size()?e->source.descriptor.parameters[index].name.c_str():"";}
extern "C" int am_external_catalog_stage(unsigned index,double rate,fx_stage*out){
 failure[0]=0;
 if(!out||!std::isfinite(rate)||rate<8000||rate>192000){error("Invalid external plugin selection");return 0;}
 try{std::lock_guard<std::mutex>lock(global().mutex);auto effects=effects_locked();if(index>=effects.size()){error("Plugin catalog changed: select again");return 0;}auto*entry=effects[index];
  std::shared_ptr<Base>b(new Base);b->entry=entry;b->descriptor=entry->source.descriptor;b->descriptor.path.clear();b->relative=entry->source.relative_path;b->binary=entry->source.binary_sha256;b->bundle=entry->source.bundle_sha256;
  b->identity=fresh_identity();auto base=intern_base_locked(std::move(b));std::vector<float>values;for(const auto&p:base->descriptor.parameters)values.push_back(initial(p));auto*s=intern_locked(base,std::move(values));
  fx_stage stage{};stage.kind=FX_STAGE_EXTERNAL;stage.native_id=entry->id;stage.external_state=s->key;*out=stage;return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot select external plugin");return 0;}
}
extern "C" int am_external_snapshot_valid(uint64_t key){return resolve(key)!=nullptr;}
extern "C" int am_external_snapshot_is_instrument(uint64_t key){auto*s=resolve(key);return s&&s->base->descriptor.instrument;}
extern "C" uint64_t am_external_snapshot_instance(uint64_t key){
 auto*s=resolve(key);return s?(s->base->identity?s->base->identity:s->base->key):0;
}
extern "C" uint32_t am_external_snapshot_id(uint64_t key){auto*s=resolve(key);return s?s->base->entry->id:0;}
extern "C" int am_external_snapshot_same_base(uint64_t a,uint64_t b){auto*x=resolve(a);auto*y=resolve(b);return x&&y&&x->base->key==y->base->key;}
extern "C" const void*am_external_snapshot_resolve(uint64_t key){return resolve(key);}
extern "C" float am_external_stage_value(uint64_t key,unsigned i){auto*s=resolve(key);return s&&i<s->values.size()?s->values[i]:0;}
extern "C" int am_external_snapshot_value_text(uint64_t key,unsigned i,char*out,unsigned capacity){
 auto*s=resolve(key);if(!s||i>=s->values.size())return 0;
 return parameter_numeric_text(s->base->descriptor.parameters[i],ui_parameter_value(*s,i),out,capacity);
}
extern "C" float am_external_parameter_default(uint64_t key,unsigned i){auto*s=resolve(key);return s&&i<s->values.size()?initial(s->base->descriptor.parameters[i]):0;}
extern "C" int am_external_stage_set(fx_stage*stage,unsigned i,float value){
 if(!stage||stage->kind!=FX_STAGE_EXTERNAL||!std::isfinite(value)||value<0||value>1)return 0;
 try{std::lock_guard<std::mutex>lock(global().mutex);auto*s=find_snapshot_locked(stage->external_state);if(!s||i>=s->values.size()||s->base->descriptor.parameters[i].readonly)return 0;
  auto values=s->values;
  values[i]=normalized_value(s->base->descriptor.parameters[i],value);stage->external_state=intern_locked(s->base,std::move(values))->key;return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot update external plugin");return 0;}
}
extern "C" int am_external_automation_target(uint64_t key,unsigned index,float *value,float *base_value,
                                               am_auto_plugin_target *target){
 auto*s=resolve(key);
 if(!s||!s->base->identity||index>=s->values.size()||!value||!base_value||!target||
    !std::isfinite(*value)||*value<0||*value>1)return 0;
 const auto &descriptor=s->base->descriptor;
 const auto &parameter=descriptor.parameters[index];
 if(parameter.readonly||parameter.maximum<=parameter.minimum)return 0;
 *value=normalized_value(parameter,*value);
 *base_value=s->values[index];
 target->instance=s->base->identity;
 target->parameter=index;
 target->kind=AM_AUTO_EXTERNAL;
 std::snprintf(target->label,sizeof target->label,"%.23s / %.27s",descriptor.name.c_str(),parameter.name.c_str());
 // The hardware label must remain valid when a UTF-8 name is byte-truncated.
 for(char *p=target->label;*p;++p)if((unsigned char)*p>=127||(unsigned char)*p<32)*p='?';
 return 1;
}
extern "C" int am_external_stage_reset(fx_stage*s,unsigned i){return s&&am_external_stage_set(s,i,am_external_parameter_default(s->external_state,i));}
extern "C" int am_external_stage_clone(fx_stage*stage){
 if(!stage||stage->kind!=FX_STAGE_EXTERNAL)return 0;
 try{std::lock_guard<std::mutex>lock(global().mutex);auto*s=find_snapshot_locked(stage->external_state);if(!s)return 0;
  auto b=std::make_shared<Base>(*s->base);b->identity=fresh_identity();stage->external_state=intern_locked(intern_base_locked(std::move(b)),s->values)->key;return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot clone external plugin state");return 0;}
}
extern "C" int am_external_stage_available(uint64_t key){std::lock_guard<std::mutex>lock(global().mutex);auto*s=find_snapshot_locked(key);return s&&available(*s->base);}
extern "C" int am_external_stage_capture_clone(fx_stage*stage){
 if(!stage||stage->kind!=FX_STAGE_EXTERNAL)return 0;
 try{
  auto*s=resolve(stage->external_state);if(!s||!s->base->descriptor.instrument)return 0;
  std::unique_lock<std::mutex>live(global().live_mutex,std::try_to_lock);if(!live.owns_lock())return 0;
  auto*h=ui_handle_locked(s);if(!h||!h->instance||h->fault.load(std::memory_order_acquire))return 0;
  unsigned empty=0;if(!h->owner.compare_exchange_strong(empty,2,std::memory_order_acquire))return 0;
  struct Release{Handle*h;~Release(){h->owner.store(0,std::memory_order_release);}}release{h};
  if(h->automation_dirty.load(std::memory_order_acquire))return 0;
  auto next=std::make_shared<Base>(*s->base);next->chunk=h->instance->save_state();next->identity=fresh_identity();
  std::lock_guard<std::mutex>lock(global().mutex);
  stage->external_state=intern_locked(intern_base_locked(std::move(next)),s->values)->key;return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot capture played instrument");return 0;}
}
extern "C" void am_external_request_capture(uint64_t key){
 auto*desired=resolve(key);if(!desired)return;
 std::lock_guard<std::mutex>lock(global().live_mutex);if(auto*h=ui_handle_locked(desired)){
  h->capture_after.store(h->rendered.load(std::memory_order_acquire)+1,std::memory_order_release);h->capture.store(true,std::memory_order_release);}
}
extern "C" int am_external_stage_feedback(fx_stage*stage){
 if(!stage||stage->kind!=FX_STAGE_EXTERNAL)return 0;
 try{auto*desired=resolve(stage->external_state);
  std::unique_lock<std::mutex>live(global().live_mutex,std::try_to_lock);if(!live.owns_lock())return 0;
  Handle*preferred=nullptr;
  if(desired&&desired->base->descriptor.instrument)preferred=ui_handle_locked(desired);
  if(preferred&&preferred->ui_snapshot.load(std::memory_order_acquire)!=desired)preferred=nullptr;
  for(auto it=global().live.rbegin();it!=global().live.rend();++it){auto*h=*it;if(preferred&&h!=preferred)continue;auto*s=h->ui_snapshot.load(std::memory_order_acquire);if(!s||s->key!=stage->external_state||!h->instance)continue;
   auto values=s->values;bool changed=h->instance->parameter_feedback(values.data(),(unsigned)values.size());auto base=s->base;
   bool capture_ready=h->capture.load(std::memory_order_acquire)&&h->rendered.load(std::memory_order_acquire)>=h->capture_after.load(std::memory_order_acquire)&&h->processed_snapshot.load(std::memory_order_acquire)==s;
   if(capture_ready||h->instance->control_pending()){
    unsigned empty=0;if(!h->owner.compare_exchange_strong(empty,2,std::memory_order_acquire))return 0;
    struct Release{Handle*h;~Release(){h->owner.store(0,std::memory_order_release);}}release{h};
    if(h->automation_dirty.load(std::memory_order_acquire))return 0;
    bool restart=h->instance->service_control()!=0;
    if(capture_ready||restart){
     auto chunk=h->instance->save_state();values=h->instance->parameter_values();
     auto next=std::make_shared<Base>(*base);next->chunk=std::move(chunk);if(restart){next->identity=fresh_identity();h->fault.store(1,std::memory_order_release);}
     {std::lock_guard<std::mutex>lock(global().mutex);base=intern_base_locked(std::move(next));}
     h->capture.store(false,std::memory_order_release);changed=true;
    }
   }
   if(!changed)return 0;
   std::lock_guard<std::mutex>lock(global().mutex);auto*next=intern_locked(std::move(base),std::move(values));
   if(next->key==stage->external_state)return 0;stage->external_state=next->key;return 1;
  }
 }catch(const std::exception&e){error(e.what());}catch(...){error("Cannot capture plugin screen edit");}return 0;
}
extern "C" void*am_external_fx_create(uint64_t key,double rate,const fx_backend*backend){
 try{auto*s=resolve(key);need(s,"External plugin state unavailable");std::unique_ptr<Handle>h(new Handle);h->snapshot=s;h->ui_snapshot=s;h->rate=rate;if(backend)h->backend=*backend;
  h->button_values=h->button_baseline=h->block_values=s->values;h->button_override.resize(s->values.size());h->button_held.resize(s->values.size());h->automation_values.resize(s->values.size());
  {std::lock_guard<std::mutex>lock(global().mutex);
   need(available(*s->base)||global().status.load()!=1,"External plugin catalog is still scanning");
   if(available(*s->base)){
   need(s->base->descriptor.format!=Format::Vst2||std::fabs(rate-44100)<.5,"MPC VST2 requires 44100 Hz");std::string error;
   h->instance=Instance::open(s->base->entry->source.cache_path.c_str(),s->base->descriptor.format,s->base->descriptor.id.c_str(),rate,256,error);
   need((bool)h->instance,error.c_str());need(h->instance->descriptor().parameters.size()==s->values.size(),"External plugin parameters changed");
   if(!s->base->chunk.empty())need(h->instance->load_state(s->base->chunk.data(),s->base->chunk.size()),"External plugin state refused");
   auto root=package_root(s->base->entry->source.cache_path);std::ifstream tui(root+"/Plugin Skins/TUI.json");if(tui)h->skin=Skin::load(root,(unsigned)s->values.size(),h->skin_error);
  }}
  if(!offline_creation){std::lock_guard<std::mutex>lock(global().live_mutex);global().live.push_back(h.get());}return h.release();
 }catch(const std::exception&e){error(e.what());return nullptr;}catch(...){error("Cannot create external effect");return nullptr;}
}
extern "C" void am_external_fx_destroy(void*handle){auto*h=static_cast<Handle*>(handle);if(!h)return;std::lock_guard<std::mutex>lock(global().live_mutex);auto&v=global().live;v.erase(std::remove(v.begin(),v.end(),h),v.end());delete h;}
extern "C" void am_external_fx_update_audio(void*handle,const void*resolved){auto*h=static_cast<Handle*>(handle);auto*s=static_cast<const Snapshot*>(resolved);if(h&&s){h->snapshot=s;h->ui_snapshot.store(s,std::memory_order_release);}}
static int enqueue_button(uint64_t key,unsigned index,unsigned kind,float value){
 if(kind<1||kind>3||!std::isfinite(value)||value<0||value>1)return 0;
 int down=value>=.5f;auto*s=resolve(key);if(!s||index>=s->values.size()||s->base->descriptor.parameters[index].readonly)return 0;
 std::lock_guard<std::mutex>lock(global().live_mutex);auto*h=ui_handle_locked(s);if(!h||h->fault.load())return 0;
 if(kind==1&&!down)return 1;
 if(kind==2&&h->button_held[index]==(down!=0))return 1;
 unsigned head=h->button_head.load(std::memory_order_relaxed),tail=h->button_tail.load(std::memory_order_acquire),used=head-tail;
 if(used>=64||((kind!=2||down)&&used>=48)||(kind==2&&down&&h->held_buttons==16))return 0;
 h->buttons[head%64]={index,kind,value};
 if(kind==2){h->button_held[index]=down!=0;if(down)++h->held_buttons;else --h->held_buttons;}
 h->button_head.store(head+1,std::memory_order_release);return 1;
}
extern "C" int am_external_fx_button(uint64_t key,unsigned index,unsigned kind,int down){return (kind==1||kind==2)?enqueue_button(key,index,kind,down?1.f:0.f):0;}
extern "C" int am_external_fx_button_set(uint64_t key,unsigned index,float value){return enqueue_button(key,index,3,value);}
extern "C" void am_external_fx_cancel_buttons(void*handle){
 auto*h=static_cast<Handle*>(handle);if(!h)return;
 h->button_tail.store(h->button_head.load(std::memory_order_acquire),std::memory_order_release);
 for(unsigned i=0;i<h->button_override.size();++i)if(h->button_override[i]==2)h->button_values[i]=0;
 h->values_serial.fetch_add(1,std::memory_order_release);
}
extern "C" void am_external_fx_process(void*handle,float*pcm,size_t frames){
 auto*h=static_cast<Handle*>(handle);if(!h||!pcm||!h->instance||h->fault.load(std::memory_order_relaxed))return;
 unsigned empty=0;if(!h->owner.compare_exchange_strong(empty,1,std::memory_order_acquire)){audio_gaps[0].fetch_add(1,std::memory_order_relaxed);return;}
 struct Release{Handle*h;~Release(){h->owner.store(0,std::memory_order_release);}}release{h};
 while(frames){unsigned n=(unsigned)std::min<std::size_t>(frames,256);std::memcpy(h->dry,pcm,n*2*sizeof(float));Transport t;t.sample=(int64_t)h->frame;t.beat=h->frame/h->rate*2;
  if(fx_native_external_position){alignas(8)unsigned char position[88]{};uint64_t block=0;
   if(fx_native_external_position(&h->backend,position,&block)){
    if(!h->have_block||h->block!=block){h->have_block=true;h->block=block;h->offset=0;}
    std::memcpy(&t.bpm,position,8);std::memcpy(&t.numerator,position+8,4);std::memcpy(&t.denominator,position+12,4);std::memcpy(&t.sample,position+16,8);std::memcpy(&t.beat,position+40,8);t.playing=position[60]!=0;
    t.sample+=(int64_t)h->offset;t.beat+=h->offset/h->rate*t.bpm/60;
   }}
  if(!process_automated(h,pcm,n,nullptr,0,t)){
   audio_gaps[2].fetch_add(1,std::memory_order_relaxed);std::memcpy(pcm,h->dry,n*2*sizeof(float));h->fault.store(1,std::memory_order_release);return;}
  h->frame+=n;h->offset+=n;pcm+=n*2;frames-=n;h->processed_snapshot.store(h->snapshot,std::memory_order_release);h->rendered.fetch_add(1,std::memory_order_release);
 }
}
extern "C" int am_external_fx_with_ui(uint64_t key,void*user,int(*callback)(void*,void*,void*,const float*,unsigned)){
 ui_failure.clear();if(!callback){ui_failure="Skin callback unavailable";return 0;}
 // Resolve before taking the lifetime lock: snapshots are immutable and stay
 // alive in the registry. Never hold the registry lock across author code.
 auto*desired=resolve(key);if(!desired){ui_failure="Plugin state unavailable";return 0;}
 std::unique_lock<std::mutex>lock(global().live_mutex,std::try_to_lock);if(!lock.owns_lock()){ui_failure="Plugin editor busy";return 0;}
 // Prefer an exact applied/prepared state. A parameter-only draft can reuse
 // the same DSP before the audio owner adopts it; keep its skin and bindings
 // and paint the desired values rather than falling back to generic Params.
 if(auto*h=ui_handle_locked(desired)){
  if(!h->skin&&!h->instance->has_screen())ui_failure=h->skin_error.empty()?"Plugin has no author screen":h->skin_error;
  am_auto_plugin_value changes[AM_AUTO_PLUGIN_LANES];
  const unsigned count=ui_automation(*desired,changes);
  if(!count)return callback(user,h->instance.get(),h->skin.get(),desired->values.data(),(unsigned)desired->values.size());
  float values[AM_AUTO_PLUGIN_PARAMETERS];
  const auto size=(unsigned)desired->values.size();
  if(size>AM_AUTO_PLUGIN_PARAMETERS)return 0;
  std::copy(desired->values.begin(),desired->values.end(),values);
  for(unsigned i=0;i<count;++i){
   const auto &change=changes[i];
   if(change.parameter<size&&!desired->base->descriptor.parameters[change.parameter].readonly)
    values[change.parameter]=normalized_value(desired->base->descriptor.parameters[change.parameter],change.value);
  }
  return callback(user,h->instance.get(),h->skin.get(),values,size);
 }
 ui_failure="Plugin processor unavailable (check chain bypass)";
 return 0;
}
extern "C" const char*am_external_fx_ui_error(){return ui_failure.c_str();}
extern "C" int am_external_instrument_select(unsigned slot,uint64_t id,uint64_t key){
 if(slot>=9||(!slot&&id)||(slot&&!id&&key))return 0;auto&s=instruments[slot];
 if(auto*old=s.retired.exchange(nullptr,std::memory_order_acq_rel))am_external_fx_destroy(old);
 if(s.target==key&&s.id==id&&(!s.control||s.control->instance||!am_external_stage_available(key)))return 1;
 auto*next=key?resolve(key):nullptr;if(key&&(!next||!next->base->descriptor.instrument))return 0;
  if(s.control&&s.control->instance&&key&&s.id==id&&s.control->ui_snapshot.load()->base->key==next->base->key){
  s.control->ui_snapshot.store(next,std::memory_order_release);s.target=key;return 1;
 }
 auto*handle=key?static_cast<Handle*>(am_external_fx_create(key,44100,nullptr)):nullptr;
 if(key&&!handle)return 0;
 if(handle){
  handle->instrument_id=id;
  handle->input_instrument.store(slot==0,std::memory_order_release);
 }
 s.control=handle;s.id=id;s.target=key;s.selected.store(key?1:0,std::memory_order_release);
 auto*previous=s.pending.exchange(handle?handle:builtin,std::memory_order_acq_rel);
 if(previous&&previous!=builtin)am_external_fx_destroy(previous);return 1;
}
extern "C" int am_external_instrument_active(unsigned slot){return slot<9&&instruments[slot].selected.load(std::memory_order_acquire);}
extern "C" int am_external_instrument_pending(unsigned slot){
 if(slot>=9)return 0;auto&s=instruments[slot];
 if(s.pending.load(std::memory_order_acquire))return 1;
 auto*h=s.audio;return h&&(h->ui_snapshot.load(std::memory_order_acquire)!=h->processed_snapshot.load(std::memory_order_acquire)||h->button_head.load(std::memory_order_acquire)!=h->button_tail.load(std::memory_order_acquire));
}
extern "C" int am_external_instrument_render(unsigned slot,uint64_t id,float*l,float*r,unsigned frames,
 const unsigned*notes,const unsigned*velocities,const uint64_t*tokens,unsigned count,float bend,float mod){
 if(slot>=9||!l||count>8||(!notes&&count)||(!velocities&&count)||(!tokens&&count))return 0;
 auto&s=instruments[slot];
 if(!s.retired.load(std::memory_order_acquire))if(auto*next=s.pending.exchange(nullptr,std::memory_order_acq_rel)){
  auto*old=s.audio;s.audio=next==builtin?nullptr:next;if(old)s.retired.store(old,std::memory_order_release);
 }
 auto*h=s.audio;if(!h)return s.selected.load(std::memory_order_acquire)!=0;
 if(h->instrument_id!=id||!h->instance||h->fault.load())return 1;
 unsigned empty=0;if(!h->owner.compare_exchange_strong(empty,1,std::memory_order_acquire)){audio_gaps[1].fetch_add(1,std::memory_order_relaxed);return 1;}
 struct Release{Handle*h;~Release(){h->owner.store(0,std::memory_order_release);}}release{h};
 h->snapshot=h->ui_snapshot.load(std::memory_order_acquire);
 struct LoadScope{
  unsigned slot,frames,idle;uint64_t key,wall,cpu;
  ~LoadScope(){if(!wall)return;
   uint64_t c=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID),w=am_audio_load_clock(CLOCK_MONOTONIC);
   if(wall&&w>=wall)am_audio_load_add(AM_LOAD_SYNTH0+slot,w-wall,
    cpu&&c>=cpu?c-cpu:UINT64_MAX,frames,44100,idle,key);
  }
 }load{slot,frames,count==0,h->snapshot->key,
  am_audio_load_add&&am_audio_load_is_live&&am_audio_load_is_live()?am_audio_load_clock(CLOCK_MONOTONIC):0,0};
 if(load.wall)load.cpu=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID);
 uint64_t desired[128]{};unsigned velocity[128]{};
 for(unsigned i=0;i<count;++i)if(notes[i]<128&&tokens[i]>=desired[notes[i]]){desired[notes[i]]=tokens[i];velocity[notes[i]]=std::min(127u,velocities[i]);}
 Midi events[260];unsigned used=0;
 for(unsigned note=0;note<128;++note)if(desired[note]!=h->note_tokens[note]){
  // Releasing the most recent overlapping note must keep an older held note
  // sounding. A genuinely new onset still retriggers the MIDI pitch.
  if(h->note_tokens[note]&&desired[note]&&desired[note]<h->note_tokens[note]){
   h->note_tokens[note]=desired[note];continue;
  }
  if(h->note_tokens[note]){Midi e;e.data[0]=0x80;e.data[1]=(unsigned char)note;events[used++]=e;}
  if(desired[note]){Midi e;e.data[0]=0x90;e.data[1]=(unsigned char)note;e.data[2]=(unsigned char)velocity[note];events[used++]=e;}
  h->note_tokens[note]=desired[note];
 }
 int wheel=(int)std::round(8192+std::max(-2.f,std::min(2.f,bend))*4096);wheel=std::max(0,std::min(16383,wheel));
 if(wheel!=h->bend){Midi e;e.data[0]=0xe0;e.data[1]=wheel&127;e.data[2]=(wheel>>7)&127;events[used++]=e;h->bend=wheel;}
 int m=(int)std::round(std::max(0.f,std::min(1.f,mod))*127);
 if(m!=h->mod){Midi e;e.data[0]=0xb0;e.data[1]=1;e.data[2]=(unsigned char)m;events[used++]=e;h->mod=m;}
 float pcm[512];unsigned at=0;bool silent=true;
 while(at<frames){unsigned n=std::min(256u,frames-at);std::fill(pcm,pcm+n*2,0.f);Transport t;t.playing=count!=0;t.sample=h->frame;t.beat=h->frame/44100.*2;
  if(!process_automated(h,pcm,n,events,used,t)){audio_gaps[2].fetch_add(1,std::memory_order_relaxed);h->fault.store(1);return 1;}
  for(unsigned i=0;i<n;++i){if(!std::isfinite(pcm[i*2])||!std::isfinite(pcm[i*2+1])||std::fabs(pcm[i*2])>=1e-5f||std::fabs(pcm[i*2+1])>=1e-5f)silent=false;l[at+i]+=pcm[i*2];if(r)r[at+i]+=pcm[i*2+1];}
  at+=n;h->frame+=n;h->processed_snapshot.store(h->snapshot,std::memory_order_release);h->rendered.fetch_add(1,std::memory_order_release);used=0;
 }if(!slot&&am_synth_slot_quiet)am_synth_slot_quiet(slot,frames,silent);return 1;
}
extern "C" void am_external_audio_diag(uint64_t out[3]){if(out)for(unsigned i=0;i<3;++i)out[i]=audio_gaps[i].load(std::memory_order_relaxed);}
extern "C" int am_external_project_encode(const mixer_project*project,char**output,size_t*size){
 if(!project||!output||!size)return 0;
 try{
  /* Do not take Store's mutex while holding the external-state mutex. */
  uint64_t synth_refs[AM_SYNTH_CHANNELS*FX_CHAIN_MAX];
  int synth_count=pt_arr_synth_external_states?pt_arr_synth_external_states(synth_refs,AM_SYNTH_CHANNELS*FX_CHAIN_MAX):0;
  need(synth_count>=0,"Cannot snapshot Synth FX state");
  std::lock_guard<std::mutex>lock(global().mutex);std::set<uint64_t>refs(synth_refs,synth_refs+synth_count);
  auto channel=[&](const mixer_channel&c){for(unsigned i=0;i<c.fx.count;++i)if(c.fx.stage[i].kind==FX_STAGE_EXTERNAL)refs.insert(c.fx.stage[i].external_state);};
  for(const auto&c:project->track)channel(c);channel(project->master);channel(project->input);for(const auto&c:project->source)channel(c);
  for(unsigned i=0;i<project->external_instrument_count;++i)refs.insert(project->external_instrument[i].state);
  Json bases=Json::array(),states=Json::array();std::set<uint64_t>saved;
  for(auto key:refs){auto*s=find_snapshot_locked(key);need(s,"External project state is missing");if(saved.insert(s->base->key).second)bases.push_back(base_json(*s->base));states.push_back(Json{{"id",key},{"base",s->base->key},{"values",s->values}});}
  auto text=Json{{"version",1},{"bases",std::move(bases)},{"states",std::move(states)}}.dump();need(text.size()<=archive_limit,"External project state exceeds limit");
  auto*p=static_cast<char*>(std::malloc(text.size()+1));need(p,"Cannot allocate external project state");std::memcpy(p,text.c_str(),text.size()+1);*output=p;*size=text.size();return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot serialize external project state");return 0;}
}
extern "C" int am_external_project_decode(const char*text,size_t size){
 if(!text||size>archive_limit)return 0;
 try{auto data=Json::parse(text,text+size);need(data.at("version")==1&&data.at("bases").size()<=512&&data.at("states").size()<=8192,"Unsupported external project extension");
  std::vector<std::shared_ptr<Base>>bases;std::set<uint64_t>base_ids,state_ids;
  for(const auto&item:data.at("bases")){std::shared_ptr<Base>b(new Base);auto packet=unhex(item.at("descriptor").get<std::string>(),4u*1024u*1024u);need(decode_descriptor(packet.data(),packet.size(),b->descriptor),"Invalid external plugin descriptor");
   b->descriptor.path.clear();b->relative=item.at("path").get<std::string>();relative_path(b->relative);b->binary=item.at("binary").get<std::string>();b->bundle=item.at("bundle").get<std::string>();
   need(b->binary.size()==64&&b->bundle.size()==64,"Invalid external plugin fingerprint");b->chunk=unhex(item.at("chunk").get<std::string>(),4u*1024u*1024u);b->identity=item.value("instance",uint64_t(0));b->key=base_key(*b);
   need(b->key==item.at("id").get<uint64_t>()&&base_ids.insert(b->key).second,"External plugin base identity mismatch");bases.push_back(std::move(b));}
  struct Pending {uint64_t key,base;std::vector<float>values;};std::vector<Pending>states;
  for(const auto&item:data.at("states")){Pending p{item.at("id").get<uint64_t>(),item.at("base").get<uint64_t>(),item.at("values").get<std::vector<float>>()};need(state_ids.insert(p.key).second&&base_ids.count(p.base),"External plugin state identity mismatch");
   auto b=*std::find_if(bases.begin(),bases.end(),[&](const std::shared_ptr<Base>&b){return b->key==p.base;});need(p.values.size()==b->descriptor.parameters.size(),"External parameter count mismatch");for(float v:p.values)need(std::isfinite(v)&&v>=0&&v<=1,"Invalid external plugin parameter");
   uint64_t key=hash_bytes(b->key,p.values.data(),p.values.size()*sizeof(float));need((key?key:1)==p.key,"External plugin state checksum mismatch");states.push_back(std::move(p));}
  std::lock_guard<std::mutex>lock(global().mutex);std::map<uint64_t,std::shared_ptr<const Base>>loaded;
  for(auto&b:bases){CatalogEntry c;c.descriptor=b->descriptor;c.relative_path=b->relative;c.binary_sha256=b->binary;c.bundle_sha256=b->bundle;b->entry=install_locked(std::move(c));auto key=b->key;loaded[key]=intern_base_locked(std::move(b));}
  for(auto&p:states)intern_locked(loaded.at(p.base),std::move(p.values));return 1;
 }catch(const std::exception&e){error(e.what());return 0;}catch(...){error("Cannot restore external plugin state");return 0;}
}

extern "C" int am_external_offline_capture(unsigned slot,uint64_t id,uint64_t*state){
 if(slot>=9||!state)return 0;
 auto&s=instruments[slot];if(s.id!=id)return 0;
 if(!s.target){*state=0;return 2;}
 try{
  std::unique_lock<std::mutex>live(global().live_mutex,std::try_to_lock);if(!live.owns_lock())return 0;
  auto*h=s.control;if(!h||!h->instance||h->fault.load())return 0;
  unsigned empty=0;if(!h->owner.compare_exchange_strong(empty,2,std::memory_order_acquire))return 0;
  struct Release{Handle*h;~Release(){h->owner.store(0,std::memory_order_release);}}release{h};
  auto*snapshot=h->ui_snapshot.load(std::memory_order_acquire);if(!snapshot)return 0;
  if(h->automation_dirty.load(std::memory_order_acquire)){*state=snapshot->key;return 1;}
  auto b=std::make_shared<Base>(*snapshot->base);b->chunk=h->instance->save_state();b->identity=fresh_identity();
  std::lock_guard<std::mutex>lock(global().mutex);
  *state=intern_locked(intern_base_locked(std::move(b)),snapshot->values)->key;return 1;
 }catch(...){return 0;}
}
extern "C" void*am_external_offline_create(uint64_t key){
 struct Scope{bool old;Scope():old(offline_creation){offline_creation=true;}~Scope(){offline_creation=old;}}scope;
 auto*h=static_cast<Handle*>(am_external_fx_create(key,44100,nullptr));if(!h)return nullptr;
 if(!h->instance){am_external_fx_destroy(h);return nullptr;}
 // Never published in the live Skin/parameter registry.
 return h;
}
extern "C" int am_external_offline_process(void*context,float*stereo,unsigned frames,
 const am_external_offline_event*events,unsigned count,double bpm,double beat,int64_t sample){
 auto*h=static_cast<Handle*>(context);if(!h||!h->instance||!stereo||!frames||frames>256||count>512||(count&&!events))return 0;
 Midi midi[512];for(unsigned i=0;i<count;++i){if(events[i].offset>=frames)return 0;midi[i].offset=events[i].offset;std::memcpy(midi[i].data,events[i].data,3);}
 Transport transport;transport.bpm=bpm;transport.beat=beat;transport.sample=sample;transport.playing=true;
 return h->instance->process(stereo,frames,midi,count,transport,h->snapshot->values.data(),(unsigned)h->snapshot->values.size());
}
