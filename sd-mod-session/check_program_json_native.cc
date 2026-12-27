/* Research fixture: decode a value-only user program using the pinned native
 * JSON reader. No live project, services, audio, UI or command dispatch. */
#include "src/third_party/nlohmann/json.hpp"
#include "src/program_json_native.h"
#include <array>
#include <deque>
#include <vector>
#include <string>
#include <cstring>
#include <fstream>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <sys/mman.h>
#include <memory>
#include <pthread.h>
extern "C" void __register_frame(const void*);
namespace {
using Json=nlohmann::json;
struct alignas(8) Value{unsigned char bytes[24]{};};
template<class T>void put(void*p,unsigned offset,T value){std::memcpy(static_cast<char*>(p)+offset,&value,sizeof value);}
template<class T>T get(void*p,unsigned offset){T v;std::memcpy(&v,static_cast<char*>(p)+offset,sizeof v);return v;}
struct Tree {
 std::deque<std::vector<Value>> storage;
 std::deque<std::string> strings;
 Value build(const Json&j){
  Value v;
  unsigned short flags=0;
  if(j.is_object()||j.is_array()){
   unsigned count=j.size();storage.emplace_back(count*(j.is_object()?2:1));auto&values=storage.back();
   unsigned at=0;for(auto i=j.begin();i!=j.end();++i){if(j.is_object())values[at++]=build(i.key());values[at++]=build(i.value());}
   put(v.bytes,0,count);put(v.bytes,8,values.data());flags=j.is_object()?3:4;
  }else if(j.is_string()){
   strings.push_back(j.get<std::string>());put(v.bytes,0,unsigned(strings.back().size()));put(v.bytes,8,strings.back().c_str());flags=0x405;
  }else if(j.is_boolean())flags=j.get<bool>()?10:9;
  else if(j.is_number_float()){put(v.bytes,0,j.get<double>());flags=0x216;}
  else if(j.is_number_unsigned()){put(v.bytes,0,j.get<uint64_t>());flags=0x1f6;}
  else if(j.is_number_integer()){auto n=j.get<int64_t>();put(v.bytes,0,n);flags=n<0?0xb6:0x1f6;}
  put(v.bytes,22,flags);return v;
 }
};
static void(*lookup)(void*);
static void trace_lookup(void*root){
 const char*key=get<const char*>(root,0xf0);
 if(key)std::fprintf(stderr,"LOOKUP %s\n",key);
 lookup(root);
}
static void jump(void*at,void*to){unsigned code[]={0x58000050,0xd61f0200};std::memcpy(at,code,8);put(at,8,to);__builtin___clear_cache(static_cast<char*>(at),static_cast<char*>(at)+16);}
}
extern "C" int program_json_probe(uintptr_t base,const char*file){
 __register_frame(reinterpret_cast<const void*>(base+0x6275af0));
 reinterpret_cast<void(*)(void*)>(base+0xf1c620)(reinterpret_cast<void*>(base+0x71ea740));
 std::ifstream f(file);Json j;f>>j;Tree tree;auto value=tree.build(j);
 alignas(16) unsigned char archive[0x200]{};
 alignas(16) unsigned char frames[56*256]{};
 void*root=archive;put(archive,8,root);
 put(archive,0x148,static_cast<void*>(frames));put(archive,0x150,static_cast<void*>(frames+56));put(archive,0x158,static_cast<void*>(frames+sizeof frames));
 auto*members=get<Value*>(value.bytes,8);unsigned count=get<unsigned>(value.bytes,0);
 put(frames,0,members);put(frames,8,members+count*2);put(frames,0x28,uint64_t(count));put(frames,0x30,unsigned(count?1:2));
 std::vector<uint64_t> data((0x4a90+7)/8);
 auto ctor=reinterpret_cast<void(*)(void*)>(base+0x1452980);
 auto dtor=reinterpret_cast<void(*)(void*)>(base+0x1450dd0);
 auto decode=reinterpret_cast<void(*)(void*,void*)>(base+0x14821b0);
 ctor(data.data());
 void*trampoline=mmap(nullptr,4096,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(trampoline!=MAP_FAILED);
 void*entry=reinterpret_cast<void*>(base+0x14579f0);std::memcpy(trampoline,entry,16);jump(static_cast<char*>(trampoline)+16,static_cast<char*>(entry)+16);
 lookup=reinterpret_cast<void(*)(void*)>(trampoline);if(std::getenv("AM_PROGRAM_TRACE"))jump(entry,reinterpret_cast<void*>(trace_lookup));
 try{
  decode(data.data(),archive);
  auto*p=reinterpret_cast<unsigned char*>(data.data());
  std::printf("PASS native program decode: type=%u name=%s instruments_bytes=%llu frames=%llu\n",get<unsigned>(p,0x30),get<const char*>(p,0x28),
    (unsigned long long)(get<uintptr_t>(p,0x1bf0)-get<uintptr_t>(p,0x1be8)),
    (unsigned long long)((get<uintptr_t>(archive,0x150)-(uintptr_t)frames)/56));
 }catch(const std::exception&e){std::fprintf(stderr,"Native program decode: %s\n",e.what());dtor(data.data());return 1;}
 dtor(data.data());
 am_program::NativeData production(base);production.decode(j);
 auto*p=reinterpret_cast<unsigned char*>(production.words.data());
 auto begin=am_program::native_json::get<uintptr_t>(p,0x1ca0),end=am_program::native_json::get<uintptr_t>(p,0x1ca8);
 assert(end>=begin&&end-begin==j["drum"]["instruments"].size()*0x20a8u);
 std::printf("PASS production native decoder: %llu exact native instrument records, JSON source unchanged\n",(unsigned long long)((end-begin)/0x20a8u));
 // Real native SamplePool file lookup, with a private pool containing one
 // retained sample. No live project or audio engine is involved.
 alignas(16) unsigned char pool[0x100]{},sample[0x180]{};
 auto owner=std::shared_ptr<void>(sample,[](void*){});
 uintptr_t pool_entry[2];std::memcpy(pool_entry,&owner,sizeof pool_entry);
 put(pool,0x38,pool_entry);put(pool,0x40,pool_entry+2);
 assert(!pthread_mutex_init(reinterpret_cast<pthread_mutex_t*>(pool+0x50),nullptr));
 auto string_ctor=reinterpret_cast<void(*)(void*,const char*)>(base+0xf535c0);
 auto string_dtor=reinterpret_cast<void(*)(void*)>(base+0xf0a290);
 string_ctor(sample+0xa8,"Imported alias");
 string_ctor(sample+0x120,"/tmp/am-program-import-fixture/Imported alias.wav");
 struct NativePair{uintptr_t words[2]{};~NativePair(){}};
 auto find=reinterpret_cast<NativePair(*)(void*,const void*)>(base+0x292e710);
 auto release=[&](NativePair&pair){if(pair.words[1])reinterpret_cast<void(*)(void*)>(base+0x123bca0)(reinterpret_cast<void*>(pair.words[1]));};
 auto first_key=[&](am_program::NativeData&d)->const void*{
  auto pads=am_program::native_json::get<uintptr_t>(d.words.data(),0x1ca0);
  auto layers=am_program::native_json::get<uintptr_t>(reinterpret_cast<void*>(pads),0x1d08);
  assert(layers);return reinterpret_cast<void*>(layers+0xe0);
 };
 Json rebound=j;auto&layer=rebound["drum"]["instruments"][0]["layersv"][0];
 layer["sampleName"]="Imported alias";layer["sampleFile"]="/original/project/Imported alias.wav";
 am_program::NativeData broken(base);broken.decode(rebound);
 auto missing=find(pool,first_key(broken));assert(!missing.words[0]&&!missing.words[1]);
 auto old_layer=layer;am_program::bind_loaded_sample(layer,sample);
 assert(layer["sampleName"]=="Imported alias");
 assert(layer["sampleFile"]=="/tmp/am-program-import-fixture/Imported alias.wav");
 old_layer.erase("sampleName");old_layer.erase("sampleFile");
 auto settings=layer;settings.erase("sampleName");settings.erase("sampleFile");assert(settings==old_layer);
 am_program::NativeData fixed(base);fixed.decode(rebound);
 auto found=find(pool,first_key(fixed));assert(found.words[0]==reinterpret_cast<uintptr_t>(sample)&&found.words[1]==pool_entry[1]);release(found);
 assert(owner.use_count()==1);
 bool rejected=false;alignas(8) unsigned char empty[0x180]{};
 try{am_program::bind_loaded_sample(layer,empty);}catch(const std::exception&){rejected=true;}assert(rejected);
 string_dtor(sample+0xa8);string_dtor(sample+0x120);
 assert(!pthread_mutex_destroy(reinterpret_cast<pthread_mutex_t*>(pool+0x50)));
 puts("PASS binding regression: original XPJ path misses real native SamplePool; loaded carrier file identity resolves exact retained sample; sound settings unchanged; missing identity rejected");
 return 0;
}
