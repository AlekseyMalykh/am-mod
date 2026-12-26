#include "src/external_plugin.h"
#include <cassert>
#include <cstdio>
#include <cstring>
int main(int argc,char**argv){
 assert(argc==2);std::string error;auto p=am_external::Instance::open(argv[1],am_external::Format::Vst2,nullptr,44100,256,error);
 if(!p)std::fprintf(stderr,"%s\n",error.c_str());assert(p);auto values=p->parameter_values();
 for(unsigned i=0;i<values.size();++i){char label[128]{};assert(p->value_text(i,values[i],label,sizeof label)&&label[0]);
  std::printf("%u\t%s\t%.6f\t%s\n",i,p->descriptor().parameters[i].name.c_str(),values[i],label);
  assert(!std::strstr(label,"% %")&&!std::strstr(label,"dB dB")&&!std::strstr(label,"BPM BPM"));
  if(p->descriptor().name=="Minicosm"){
   if(i==0)assert(!std::strcmp(label,"50 %"));
   if(i==3)assert(!std::strcmp(label,"120.0 BPM"));
   if(i==13)assert(!std::strcmp(label,"+0.0 dB"));
   if(i==8)assert(!std::strcmp(label,"Open"));
  }
 }
 if(p->descriptor().name=="Braids"){
  char text[64];assert(p->value_text(1,.5f,text,sizeof text)&&!std::strcmp(text,"50 %"));
  auto changed=p->parameter_values();changed[0]=.34f;float silence[32]{};am_external::Transport transport;
  assert(p->process(silence,16,nullptr,0,transport,changed.data(),changed.size()));
  assert(p->value_text(0,changed[0],text,sizeof text)&&text[0]&&!std::strchr(text,'%')&&std::strcmp(text,"..."));
  std::printf("PASS Braids off-grid Algorithm 0.34 -> %s; declared 0..1 percent units -> 50 %%\n",text);
 }
 if(p->descriptor().name=="MONO2K"){
  auto changed=p->parameter_values();changed[0]=.34f;float silence[32]{};am_external::Transport transport;
  assert(p->process(silence,16,nullptr,0,transport,changed.data(),changed.size()));char choice[128]{};
  assert(p->value_text(0,changed[0],choice,sizeof choice)&&choice[0]&&!std::strchr(choice,'%'));
  std::printf("PASS MONO2K Machine off-grid host value 0.34 -> %s\n",choice);
 }
 // Formatting a draft never changes the live parameter or fires a switch.
 auto before=p->parameter_values();char label[64]{};assert(p->value_text(0,before[0]<.5f?.9f:.1f,label,sizeof label));
 assert(p->parameter_values()==before);std::puts("PASS VST names/current displays/units and draft formatting without parameter writes");
}
