#include "src/external_plugin_ui.h"
#include <cassert>
#include <cstring>
#include <cstdio>
template<class T>T field(void*p,size_t offset){T v;std::memcpy(&v,(char*)p+offset,sizeof v);return v;}
static unsigned blits;
static void blit(void*,const void*image,const float*matrix){
 void*data=*static_cast<void*const*>(image);assert(data&&field<int>(data,16)==320&&field<int>(data,20)==218);
 assert(matrix[0]==1&&matrix[4]==1&&matrix[5]==22);assert(field<uint32_t*>(data,56)[17]==0xff22bb88);++blits;
}
extern "C" int external_image_native_probe(uintptr_t base,const char*root){
 setbuf(stdout,nullptr);
 am_external_image_init(base);std::string error;am_external::UiBitmap image;
 uintptr_t vtable[26]{};vtable[25]=(uintptr_t)blit;void*context=vtable;
 struct {void*unused;void*context;} graphics{nullptr,&context};std::vector<uint32_t>canvas(320*218,0xff22bb88);
 assert(am_external::image_draw(&graphics,canvas.data(),320,218,22));assert(am_external::image_draw(&graphics,canvas.data(),320,218,22));assert(blits==2);
 std::puts("PASS software canvas ABI");
 assert(am_external::image_load((std::string(root)+"/bg_pedal.png").c_str(),image,error));assert(image.width&&image.height&&!image.pixels.empty());
 assert(am_external::image_load((std::string(root)+"/encoder150.png").c_str(),image,error));assert(image.height>image.width&&image.pixels.size()==image.width*image.height);
 assert(!am_external::image_load("/missing-test-png",image,error)&&!error.empty());
 std::puts("PASS independent PNG decoder, actual pinned app Image factory/pixel layout, reused 320x218 canvas, bitmap notification and Graphics image-blit ABI");return 0;
}
