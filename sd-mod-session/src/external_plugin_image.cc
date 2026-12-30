/* Pinned app ABI, shared by the 1.3 and Legacy14 app profiles. UI owner only. */
#include <vector>
#include <string>
#include <fstream>
#include <cstring>
#include "external_plugin_ui.h"
#include "third_party/lodepng/lodepng.h"
#define F(p,o,T) (*reinterpret_cast<T*>(reinterpret_cast<char*>(p)+(o)))
namespace {
uintptr_t app_base;
const char*image_failure="";
bool image_failed(const char*why){image_failure=why;return false;}
struct Image {
 void*data=nullptr;
 Image()=default;Image(const Image&)=delete;
 Image(Image&&r):data(r.data){r.data=nullptr;}
 ~Image(){if(data&&__atomic_sub_fetch(&F(data,8,unsigned),1,__ATOMIC_ACQ_REL)==0)
  reinterpret_cast<void(*)(void*)>(F(data,0,uintptr_t*)[1])(data);}
};
Image canvas,deck_canvas;
bool software(void*p){return p&&F(p,0,uintptr_t)==app_base+0x6d79480;}
}
extern "C" void am_external_image_init(uintptr_t base){app_base=base;}
namespace am_external {
bool image_load(const char*path,UiBitmap&out,std::string&error){
 std::ifstream f(path,std::ios::binary|std::ios::ate);auto bytes=f.tellg();
 if(!f||bytes<=0||bytes>16*1024*1024){error="Invalid plugin image size";return false;}
 std::vector<char>data((size_t)bytes);f.seekg(0);if(!f.read(data.data(),bytes)){error="Cannot read plugin image";return false;}
 lodepng::State state;unsigned w=0,h=0;const auto*input=reinterpret_cast<const unsigned char*>(data.data());
 auto code=lodepng_inspect(&w,&h,&state,input,data.size());
 if(code||!w||!h||w>8192||h>32768||(uint64_t)w*h>16u*1024u*1024u){error="Unsupported plugin PNG dimensions";return false;}
 state.decoder.zlibsettings.max_output_size=160u*1024u*1024u;
 std::vector<unsigned char>rgba;code=lodepng::decode(rgba,w,h,state,input,data.size());
 if(code||rgba.size()!=(size_t)w*h*4){error="Cannot decode plugin PNG";return false;}
 out.width=w;out.height=h;out.pixels.resize((size_t)w*h);
 for(size_t i=0;i<out.pixels.size();++i){auto*s=rgba.data()+i*4;unsigned a=s[3];
  out.pixels[i]=a<<24|((s[0]*a+127)/255)<<16|((s[1]*a+127)/255)<<8|(s[2]*a+127)/255;}
 return true;
}
static bool draw_at(Image&canvas,void*g,const uint32_t*pixels,unsigned w,unsigned h,int x,int y){
 image_failure="";
 if(!app_base)return image_failed("Graphics base is not initialized");
 if(!g||!pixels)return image_failed("Invalid plugin image target");
 if(!canvas.data){
  auto*type=reinterpret_cast<uintptr_t*>(app_base+0x6d794c8);if(type[2]!=app_base+0x100dd30)return image_failed("Native image factory ABI mismatch");
  uintptr_t instance=reinterpret_cast<uintptr_t>(type);
  using Create=Image(*)(void*,int,int,int,bool);
  Image made=reinterpret_cast<Create>(type[2])(&instance,2,(int)w,(int)h,true);
  if(!software(made.data)||F(made.data,12,int)!=2||F(made.data,16,int)!=(int)w||F(made.data,20,int)!=(int)h||
     F(made.data,64,int)!=4||F(made.data,68,int)!=(int)w*4||!F(made.data,56,void*))return image_failed("Native image pixel layout mismatch");
  canvas.data=made.data;made.data=nullptr;
 }
 std::memcpy(F(canvas.data,56,void*),pixels,(size_t)w*h*4);
 alignas(8)unsigned char bitmap[64]{};
 reinterpret_cast<void(*)(void*,void*,int,int,int)>(app_base+0x10874b0)(canvas.data,bitmap,0,0,1);
 void*ctx=F(g,8,void*);if(!ctx)return image_failed("Graphics context is not ready");
 const float transform[]={1,0,(float)x,0,1,(float)y};
 reinterpret_cast<void(*)(void*,const void*,const float*)>(F(ctx,0,uintptr_t*)[25])(ctx,&canvas.data,transform);return true;
}
bool image_draw(void*g,const uint32_t*pixels,unsigned w,unsigned h,int y){
 if(w!=320||h!=218)return image_failed("Invalid plugin image target");
 return draw_at(canvas,g,pixels,w,h,0,y);
}
extern "C" int am_deck_blit(void*g,const uint32_t*pixels){
 return draw_at(deck_canvas,g,pixels,296,94,12,74);
}
const char*image_error(){return image_failure;}
}
