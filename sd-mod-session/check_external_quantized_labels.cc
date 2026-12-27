#include "src/external_plugin.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <dlfcn.h>
int main(int argc,char**argv){
 assert(argc==2);void*lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);assert(lib);auto writes=reinterpret_cast<unsigned(*)()>(dlsym(lib,"label_fixture_writes"));assert(writes);
 std::string error;auto p=am_external::Instance::open(argv[1],am_external::Format::Vst2,nullptr,44100,256,error);if(!p)std::fprintf(stderr,"%s\n",error.c_str());assert(p);
 char text[64];auto values=p->parameter_values();unsigned before=writes();
 assert(p->value_text(0,.34f,text,sizeof text)&&!std::strcmp(text,"0.340")&&writes()==before);
 assert(p->value_text(3,.9f,text,sizeof text)&&!std::strcmp(text,"On")&&writes()==before);
 assert(p->value_text(1,.7f,text,sizeof text)&&!std::strcmp(text,"0.700")&&writes()==before);
 values[0]=.34f;values[3]=.9f;float pcm[32]{};am_external::Transport transport;
 assert(p->process(pcm,16,nullptr,0,transport,values.data(),values.size()));assert(writes()==before+2);
 assert(p->parameter_values()[0]!=values[0]);
 before=writes();assert(p->value_text(0,values[0],text,sizeof text)&&!std::strcmp(text,"Bright"));
 assert(p->value_text(1,values[1],text,sizeof text)&&!std::strcmp(text,"1.5 kHz"));
 assert(p->value_text(2,values[2],text,sizeof text)&&!std::strcmp(text,"0.500"));
 assert(p->value_text(3,values[3],text,sizeof text)&&!std::strcmp(text,"On"));
 assert(p->value_text(0,.9f,text,sizeof text)&&!std::strcmp(text,"0.900"));assert(writes()==before);
 am_external::Parameter physical;physical.minimum=-12;physical.maximum=12;physical.stepped=true;
 assert(am_external::parameter_numeric_text(physical,.75f,text,sizeof text)&&!std::strcmp(text,"6"));
 p.reset();dlclose(lib);puts("PASS effect/instrument quantized preset names, switch words, numeric units, unitless fallback, pending draft; formatting never writes parameters");
}
