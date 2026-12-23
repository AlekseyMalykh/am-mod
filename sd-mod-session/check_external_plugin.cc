#include "src/external_plugin.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
using namespace am_external;
int main(int argc,char**argv){
 assert(argc==4);bool clap=std::string(argv[1]).find("clap")==0;
 bool synth=std::string(argv[1])=="clap"||std::string(argv[1])=="vst2-synth";std::string error;
 auto p=Instance::open(argv[2],clap?Format::Clap:Format::Vst2,nullptr,44100,256,error);
 if(!p){std::fprintf(stderr,"OPEN_FAILED %s\n",error.c_str());return 1;}
 const auto&d=p->descriptor();assert(d.instrument==synth&&(std::atoi(argv[3])<0||d.parameters.size()==(unsigned)std::atoi(argv[3])));
 std::vector<float>parameters;for(const auto&v:d.parameters)parameters.push_back(v.maximum==v.minimum?0:(float)((v.initial-v.minimum)/(v.maximum-v.minimum)));
 std::printf("PLUGIN name=%s id=%s parameters=%zu role=%s\n",d.name.c_str(),d.id.c_str(),d.parameters.size(),synth?"instrument":"effect");
 float pcm[512];double energy=0;Transport transport;transport.playing=true;
 for(unsigned block=0;block<128;++block){
  for(unsigned i=0;i<256;++i)pcm[i*2]=pcm[i*2+1]=synth?0.f:.1f*std::sin((block*256+i)*6.28318530718*220/44100);
  Midi on;on.data[0]=0x90;on.data[1]=36;on.data[2]=100;
  if(block==64)on.data[0]=0x80;
  transport.sample=block*256;transport.beat=transport.sample/44100.*2;
  assert(p->process(pcm,256,(block==0||block==64)?&on:nullptr,block==0||block==64?1:0,transport,parameters.data(),(unsigned)parameters.size()));
  for(float v:pcm){assert(std::isfinite(v));energy+=v*v;}
 }
 assert(energy>1e-8);
 if(synth)assert(p->has_screen());
 if(p->has_screen()){
  std::vector<uint32_t>pixels(320*218+2,0xa5a5a5a5);
  sample_screen_frame_t frame{};frame.pixels=pixels.data()+1;frame.width=frame.stride=320;frame.height=218;
  frame.area=SAMPLE_SCREEN_PAGE;frame.redraw_all=1;frame.colour=0xffa020;frame.time_ms=1000;
  for(unsigned k=0;k<3;++k)frame.pots[k]=-1;
  assert(p->screen_draw(frame));bool painted=false;for(unsigned i=1;i<pixels.size()-1;++i)painted|=pixels[i]!=0xa5a5a5a5;
  assert(painted&&pixels.front()==0xa5a5a5a5&&pixels.back()==0xa5a5a5a5);
  unsigned controls[3];p->screen_controls(controls);unsigned bound=0;
  for(unsigned k:controls){assert(k==UINT32_MAX||k<parameters.size());bound+=k!=UINT32_MAX;}assert(bound);
  if(const char*path=std::getenv("AM_PLUGIN_SCREEN_CAPTURE")){std::ofstream image(path,std::ios::binary);image<<"P6\n320 218\n255\n";
   for(unsigned i=1;i<pixels.size()-1;++i){char rgb[3]={(char)(pixels[i]>>16),(char)(pixels[i]>>8),(char)pixels[i]};image.write(rgb,3);}}
  for(unsigned page=0;page<16;++page){sample_screen_input_t input{SAMPLE_SCREEN_STEP,1,0};p->screen_input(input);frame.redraw_all=0;frame.time_ms+=40;p->screen_draw(frame);p->screen_controls(controls);
   for(unsigned k:controls)assert(k==UINT32_MAX||k<parameters.size());}
  assert(pixels.front()==0xa5a5a5a5&&pixels.back()==0xa5a5a5a5);
  frame.height=100;assert(!p->screen_draw(frame));
  std::puts("PASS real author plugin screen: guarded pixels, draw, page inputs and full parameter bindings");
 }
 auto state=p->save_state();assert(p->load_state(state.data(),state.size()));
 char text[128];assert(p->value_text(0,parameters[0],text,sizeof text));
 auto duplicate=Instance::open(argv[2],clap?Format::Clap:Format::Vst2,d.id.c_str(),44100,256,error);assert(duplicate&&duplicate.get()!=p.get());
 auto missing=Instance::open(argv[2],clap?Format::Clap:Format::Vst2,"missing-plugin-id",44100,256,error);assert(!missing&&!error.empty());
 assert(!p->process(pcm,257,nullptr,0,transport,nullptr,0));
 Midi bad;bad.offset=256;assert(!p->process(pcm,256,&bad,1,transport,nullptr,0));
 parameters[0]=NAN;assert(!p->process(pcm,256,nullptr,0,transport,parameters.data(),(unsigned)parameters.size()));
 std::printf("PASS real host PCM energy=%.9g state_bytes=%zu; all parameters, independent instances, identity and input bounds\n",energy,state.size());
}
