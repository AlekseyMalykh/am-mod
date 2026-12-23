#include "src/external_plugin.h"
#include "src/external_plugin_skin.h"
#include "src/third_party/mpc_vst2_abi.h"
#include <dlfcn.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){return op==audioMasterVersion?2400:op==audioMasterGetSampleRate?44100:op==audioMasterGetBlockSize?256:0;}
int main(int argc,char**argv){
 assert(argc==3);std::string error;auto p=am_external::Instance::open(argv[1],am_external::Format::Vst2,nullptr,44100,256,error);assert(p);
 void*library=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);assert(library);auto create=reinterpret_cast<AEffect*(*)(audioMasterCallback)>(dlsym(library,"VSTPluginMain"));assert(create);
 AEffect*ref=create(host);assert(ref);ref->dispatcher(ref,effOpen,0,0,nullptr,0);ref->dispatcher(ref,effSetSampleRate,0,0,nullptr,44100);ref->dispatcher(ref,effSetBlockSize,0,256,nullptr,0);
 auto before=p->parameter_values();unsigned checked=0,mismatch=0;
 for(unsigned i:{3u,8u,13u,17u,19u,21u,28u,29u})for(unsigned position=0;position<=127;++position){float v=position/127.f;
  char actual[128]{},display[128]{},unit[128]{},expected[256]{};ref->setParameter(ref,(int)i,v);ref->dispatcher(ref,effGetParamDisplay,(int)i,0,display,0);ref->dispatcher(ref,effGetParamLabel,(int)i,0,unit,0);
  char*end=nullptr;std::strtod(display,&end);while(end&&*end==' ')++end;bool bare=end&&end!=display&&!*end&&unit[0];std::snprintf(expected,sizeof expected,"%s%s%s",display,bare?" ":"",bare?unit:"");
  assert(p->value_text(i,v,actual,sizeof actual));if(std::strcmp(actual,expected)){std::fprintf(stderr,"FORMAT i=%u v=%.9g actual=%s expected=%s\n",i,(double)v,actual,expected);++mismatch;}
  ++checked;
 }
 assert(p->parameter_values()==before);ref->dispatcher(ref,effClose,0,0,nullptr,0);dlclose(library);assert(!mismatch);
 auto skin=am_external::Skin::load(argv[2],50,error);assert(skin);
 struct Draw{unsigned effect=0,on=0;}draw;am_external::SkinPainter painter;painter.user=&draw;
 painter.image=[](void*u,const char*file,float,float,float,float,unsigned,unsigned){auto&d=*static_cast<Draw*>(u);if(std::strstr(file,"row_")&&std::strstr(file,"_on.png")){static const char*const names[]={"mosaic","seq","glide","haze","tunnel","strum","blocks","interrupt","arp","pattern","warp"};char name[32];std::snprintf(name,sizeof name,"row_%s_",names[d.effect]);assert(std::strstr(file,name));++d.on;}};
 auto values=before;
 for(unsigned direction=0;direction<2;++direction)for(unsigned n=0;n<=10;++n){draw.effect=direction?10-n:n;draw.on=0;values[2]=draw.effect/10.f;
  char value[64]{};assert(skin->value_text(2,values[2],value,sizeof value));skin->draw(1,values.data(),50,painter,0,0,320,218);assert(draw.on==1);
 }
 std::printf("PASS Minicosm %u arbitrary-value displays match independent real VST dispatcher without parameter writes; all 11 Effect selections agree with author indicator images both directions\n",checked);
}
