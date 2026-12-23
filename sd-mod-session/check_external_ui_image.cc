/* Test display adapter: real authored PNGs decoded offline to premultiplied
 * ARGB, independent of the pinned native app. Never linked into the mod. */
#include "src/external_plugin_ui.h"
#include <fstream>
#include <cstdlib>
#include <cstring>
static bool fail_once;
extern "C" void external_test_image_fail_once(){fail_once=true;}
namespace am_external {
const char*image_error(){return "Injected image renderer failure";}
bool image_load(const char*path,UiBitmap&out,std::string&error){
 const char*dir=std::getenv("AM_TEST_PIXELS");if(!dir){error="Missing test pixels";return false;}
 const char*name=std::strrchr(path,'/');std::ifstream f(std::string(dir)+"/"+(name?name+1:path)+".argb",std::ios::binary);
 f.read(reinterpret_cast<char*>(&out.width),4);f.read(reinterpret_cast<char*>(&out.height),4);
 if(!f||!out.width||!out.height||uint64_t(out.width)*out.height>16u*1024u*1024u){error="Invalid test PNG";return false;}
 out.pixels.resize((size_t)out.width*out.height);f.read(reinterpret_cast<char*>(out.pixels.data()),out.pixels.size()*4);
 if(!f){error="Truncated test PNG";return false;}return true;
}
bool image_draw(void*user,const uint32_t*p,unsigned w,unsigned h,int y){
 if(fail_once){fail_once=false;return false;}
 if(!user||w!=320||h!=218||y!=22)return false;
 auto*index=static_cast<unsigned*>(user);const char*dir=std::getenv("AM_TEST_CAPTURES");
 if(dir){std::ofstream f(std::string(dir)+"/author-"+std::to_string((*index)++)+".ppm",std::ios::binary);f<<"P6\n"<<w<<' '<<h<<"\n255\n";
  for(unsigned i=0;i<w*h;++i){char rgb[]={(char)(p[i]>>16),(char)(p[i]>>8),(char)p[i]};f.write(rgb,3);}return (bool)f;}
 return true;
}
}
