#include "src/external_plugin_skin.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
using namespace am_external;
struct Counts {unsigned images=0,text=0,rects=0;std::ofstream trace;};
int main(int argc,char**argv){
 assert(argc==3);std::string error;auto skin=Skin::load(argv[1],50,error);
 if(!skin)std::fprintf(stderr,"SKIN %s\n",error.c_str());assert(skin&&error.empty());
 assert(skin->page_count()==5&&std::string(skin->page_name(0))=="PEDAL");
 Counts c;c.trace.open(argv[2]);std::vector<float>values(50,.5f);
 SkinPainter painter;painter.user=&c;
 painter.image=[](void*u,const char*path,float x,float y,float w,float h,unsigned frame,unsigned frames){auto&c=*static_cast<Counts*>(u);assert(path&&frames&&frame<frames&&std::isfinite(x)&&std::isfinite(y)&&w>=0&&h>=0);++c.images;
  c.trace<<"I\t"<<path<<'\t'<<x<<'\t'<<y<<'\t'<<w<<'\t'<<h<<'\t'<<frame<<'\t'<<frames<<'\n';};
 painter.text=[](void*u,const char*text,float x,float y,float w,float h,float font,uint32_t colour,bool center){auto&c=*static_cast<Counts*>(u);assert(text&&font>0);++c.text;c.trace<<"T\t"<<text<<'\t'<<x<<'\t'<<y<<'\t'<<w<<'\t'<<h<<'\t'<<font<<'\t'<<colour<<'\t'<<center<<'\n';};
 painter.rect=[](void*u,float,float,float,float,uint32_t){++static_cast<Counts*>(u)->rects;};
 painter.value_text=[](void*,unsigned,float,char*out,unsigned size){std::snprintf(out,size,"50%%");return true;};
 for(unsigned page=0;page<skin->page_count();++page){
  c.trace<<"P\t"<<skin->page_name(page)<<'\n';skin->draw(page,values.data(),50,painter,0,0,320,218);
  for(unsigned bank=0;bank<skin->control_banks(page);++bank)for(unsigned shift=0;shift<2;++shift){unsigned controls[3];skin->controls(page,bank,shift,controls);for(auto control:controls)assert(control==UINT32_MAX||control<50);}
 }
 assert(c.images>40&&c.text>10&&!skin->images().empty());
 auto invalid=Skin::load(argv[1],2,error);assert(!invalid&&!error.empty());
 std::puts("PASS real Minicosm author TUI: five pages, recursive templates, parameter handles, filmstrips/images, labels, Q-Links and explicit parameter mismatch rejection");
}
