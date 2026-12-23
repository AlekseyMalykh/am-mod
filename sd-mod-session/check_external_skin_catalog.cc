#include "src/external_plugin_skin.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
int main(int argc,char**argv){assert(argc==3);std::string error;auto skin=am_external::Skin::load(argv[1],(unsigned)std::atoi(argv[2]),error);
 if(!skin){std::fprintf(stderr,"SKIN %s: %s\n",argv[1],error.c_str());return 1;}
 for(unsigned p=0;p<skin->page_count();++p)for(unsigned b=0;b<skin->control_banks(p);++b){unsigned indices[3];skin->controls(p,b,false,indices);for(unsigned i:indices)assert(i==UINT32_MAX||i<(unsigned)std::atoi(argv[2]));}
 if(std::string(argv[1]).find("Sinewz")!=std::string::npos){
  struct Draw{unsigned backgrounds=0,widgets=0;const char*expected=nullptr;}draw;
  am_external::SkinPainter painter;painter.user=&draw;
  painter.image=[](void*u,const char*file,float x,float y,float w,float h,unsigned,unsigned){auto&d=*static_cast<Draw*>(u);
   assert(std::isfinite(x)&&std::isfinite(y)&&w>0&&h>0);
   if(std::strstr(file,d.expected)){assert(d.widgets==0&&w<=320.01f&&h<=218.01f);++d.backgrounds;}else{assert(d.backgrounds==1);++d.widgets;}
  };
  std::vector<float>values((unsigned)std::atoi(argv[2]),.5f);
  for(unsigned p=0;p<2;++p){draw={};draw.expected=p?"bg_bent.png":"bg_pedal.png";skin->draw(p,values.data(),(unsigned)values.size(),painter,0,0,320,218);assert(draw.backgrounds==1&&draw.widgets>4);}
  puts("PASS Sinewz PEDAL/BENT backgrounds drawn before controls with a shared viewport");
 }
 if(std::string(argv[1]).find("radio0")!=std::string::npos){
  assert(skin->button_count()==1);unsigned parameter,steps;assert(skin->button(0,&parameter,&steps)&&parameter==0&&steps==3);
  struct Radio{unsigned selected=0,on=0;}radio;am_external::SkinPainter painter;painter.user=&radio;
  painter.image=[](void*u,const char*file,float,float,float,float,unsigned,unsigned){auto&r=*static_cast<Radio*>(u);if(std::strstr(file,"_on.png")){char expected[32];std::snprintf(expected,sizeof expected,"r%u_on.png",r.selected);assert(std::strstr(file,expected));++r.on;}};
  for(unsigned i=0;i<3;++i){radio.selected=i;radio.on=0;float v=i/2.f;skin->draw(0,&v,1,painter,0,0,320,218);assert(radio.on==1);}
  puts("PASS SDK radio buttonId 0/1/2: exactly the selected image lights and one parameter maps to one pad");
 }
 std::printf("PASS author TUI %s: %u pages, %zu images\n",argv[1],skin->page_count(),skin->images().size());
}
