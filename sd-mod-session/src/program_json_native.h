#ifndef AM_PROGRAM_JSON_NATIVE_H
#define AM_PROGRAM_JSON_NATIVE_H
/* Pinned 1.3 ABI. Build a read-only RapidJSON value view; the real native
 * decoder owns all sound parameters, versions and compatibility defaults. */
#include "program_document.h"
#include <deque>
#include <cstring>
#include <cstdint>
#include <limits>
#include <stdexcept>
namespace am_program {
namespace native_json {
template<class T>void put(void*p,unsigned at,T value){std::memcpy(static_cast<char*>(p)+at,&value,sizeof value);}
template<class T>T get(const void*p,unsigned at){T value;std::memcpy(&value,static_cast<const char*>(p)+at,sizeof value);return value;}
struct alignas(8) Value{unsigned char bytes[24]{};};
struct Tree {
 std::deque<std::vector<Value>> storage;
 std::deque<std::string> strings;
 Value build(const Json&j){
  Value v;unsigned short flags=0;
  if(j.is_object()||j.is_array()){
   unsigned count=j.size();storage.emplace_back(count*(j.is_object()?2:1));auto&values=storage.back();
   unsigned at=0;for(auto i=j.begin();i!=j.end();++i){if(j.is_object())values[at++]=build(i.key());values[at++]=build(i.value());}
   put(v.bytes,0,count);put(v.bytes,8,values.data());flags=j.is_object()?3:4;
  }else if(j.is_string()){
   strings.push_back(j.get<std::string>());put(v.bytes,0,unsigned(strings.back().size()));put(v.bytes,8,strings.back().c_str());flags=0x405;
  }else if(j.is_boolean())flags=j.get<bool>()?10:9;
  else if(j.is_number_float()){put(v.bytes,0,j.get<double>());flags=0x216;}
  else if(j.is_number_unsigned()){
   auto n=j.get<uint64_t>();put(v.bytes,0,n);flags=n<=INT32_MAX?0x1f6:n<=UINT32_MAX?0x1d6:n<=INT64_MAX?0x196:0x116;
  }else if(j.is_number_integer()){
   auto n=j.get<int64_t>();put(v.bytes,0,n);flags=n<INT32_MIN?0x96:n<0?0xb6:n<=INT32_MAX?0x1f6:n<=UINT32_MAX?0x1d6:0x196;
  }
  put(v.bytes,22,flags);return v;
 }
};
}
/* The layer decoder uses sampleFile (not sampleName) as a SamplePool file
 * lookup key. XML loading can retain our private carrier path in Sample +0x120;
 * the original XPJ path is not the loaded sample identity. */
inline void bind_loaded_sample(Json&layer,const void*sample){
 const char*name=native_json::get<const char*>(sample,0xa8);
 const char*file=native_json::get<const char*>(sample,0x120);
 if(!name||!*name)throw std::runtime_error("Loaded sample has no name");
 if(!file||!*file)throw std::runtime_error("Loaded sample has no file identity");
 layer["sampleName"]=name;layer["sampleFile"]=file;
}
struct NativeData {
 uintptr_t image;std::vector<uint64_t> words;
 explicit NativeData(uintptr_t b):image(b),words(0x4a90/8){reinterpret_cast<void(*)(void*)>(image+0x1452980)(words.data());}
 NativeData(const NativeData&)=delete;NativeData&operator=(const NativeData&)=delete;
 ~NativeData(){reinterpret_cast<void(*)(void*)>(image+0x1450dd0)(words.data());}
 void decode(const Json&j){
  native_json::Tree tree;auto value=tree.build(j);
  alignas(16) unsigned char archive[0x200]{},frames[56*256]{};using native_json::put;using native_json::get;
  put(archive,8,static_cast<void*>(archive));
  put(archive,0x148,static_cast<void*>(frames));put(archive,0x150,static_cast<void*>(frames+56));put(archive,0x158,static_cast<void*>(frames+sizeof frames));
  auto*members=get<native_json::Value*>(value.bytes,8);unsigned count=get<unsigned>(value.bytes,0);
  put(frames,0,members);put(frames,8,members+count*2);put(frames,0x28,uint64_t(count));put(frames,0x30,unsigned(count?1:2));
  reinterpret_cast<void(*)(void*,void*)>(image+0x14821b0)(words.data(),archive);
 }
 void apply_pad(void*instrument,unsigned pad){
  using native_json::get;auto*p=reinterpret_cast<char*>(words.data());
  auto begin=get<uintptr_t>(p,0x1ca0),end=get<uintptr_t>(p,0x1ca8);
  if(end<begin||end-begin>128*0x20a8u||pad>=(end-begin)/0x20a8u)throw std::runtime_error("Native pad data unavailable");
  reinterpret_cast<void(*)(void*,const void*)>(image+0x280c5c0)(instrument,reinterpret_cast<void*>(begin+pad*0x20a8u));
 }
};
}
#endif
