#include "src/mixer_archive.h"
#include "src/external_plugin_runtime.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>
#include <string>
namespace {
template<class T>void put(void*p,unsigned off,T v){std::memcpy((char*)p+off,&v,sizeof v);}
struct Input {
 alignas(8) char wrappers[4][16]{},archive[0x158]{},frame[0x38]{},members[96]{};
 std::string keys[2],values[2];unsigned count=0;
 Input(){for(unsigned i=0;i<4;++i)put<void*>(wrappers[i],8,i==3?archive:wrappers[i+1]);put<uintptr_t>(archive,0x150,(uintptr_t)frame+0x38);put<unsigned>(frame,0x30,1);}
 void append(const char*key,const std::string&value){assert(count<2);keys[count]=key;values[count]=value;
  for(unsigned j=0;j<2;++j){const auto&s=j?values[count]:keys[count];void*p=members+count*48+j*24;put<uint32_t>(p,0,(uint32_t)s.size());put<const char*>(p,8,s.data());put<unsigned short>(p,22,1u<<10);}
  ++count;put<uintptr_t>(frame,0,(uintptr_t)members);put<uintptr_t>(frame,8,(uintptr_t)members+count*48);
 }
};
Input*input;
decltype(&mixer_archive_load)load;
void native_load(void*,void*){}
int native_read(void*,void*){load(nullptr,input->wrappers,native_load);return 1;}
std::string read(const char*p){std::ifstream f(p);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
}
extern "C" int external_full_ui_probe(void*library,const char*,const char*,const char*){
#define BIND(name) auto name=reinterpret_cast<decltype(&::name)>(dlsym(library,#name));assert(name)
 BIND(mixer_archive_read);BIND(mixer_archive_snapshot);BIND(am_external_project_encode);BIND(am_external_project_decode);
 load=reinterpret_cast<decltype(load)>(dlsym(library,"mixer_archive_load"));assert(load);
 auto model=read(std::getenv("AM_RECOVERY_MODEL")),external=read(std::getenv("AM_RECOVERY_EXTERNAL"));
 mixer_project project{};uint64_t revision;unsigned mode;
 Input missing;missing.append("amMixerV1",model);input=&missing;assert(mixer_archive_read(nullptr,nullptr,native_read));assert(mixer_archive_snapshot(&project,&revision,&mode)&&mode==MIXER_ARCHIVE_OPAQUE);
 int decoded=am_external_project_decode(external.data(),external.size());auto error=reinterpret_cast<const char*(*)()>(dlsym(library,"am_external_error"));std::fprintf(stderr,"RECOVERY decode=%d error=%s\n",decoded,error?error():"?");
 Input repaired;repaired.append("amMixerV1",model);repaired.append("amExternalPluginsV1",external);input=&repaired;assert(mixer_archive_read(nullptr,nullptr,native_read));assert(mixer_archive_snapshot(&project,&revision,&mode)&&mode==MIXER_ARCHIVE_KNOWN);
 char*encoded=nullptr;size_t bytes=0;assert(am_external_project_encode(&project,&encoded,&bytes)&&bytes);assert(am_external_project_decode(encoded,bytes));std::free(encoded);
 auto fx_mode=reinterpret_cast<unsigned(*)()>(dlsym(library,"music_fx_mode_active"));auto usb=reinterpret_cast<unsigned(*)()>(dlsym(library,"music_usb_audio"));assert(fx_mode&&usb&&fx_mode()==1&&usb()==0);
 puts("PASS exact saved project: missing plugin extension reproduces opaque Mixer; exact recovered state restores KNOWN editable archive; complete plugin encode/decode; Stereo keeps mixer backend enabled");return 0;
}
