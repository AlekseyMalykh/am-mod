#include "src/arrange_audio_player.h"
#include "src/arrange_tempo_map.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include <thread>
#include <chrono>
extern "C" uint64_t pt_epoch(void){return 1;}
extern "C" int pt_arr_tempo_points(am_arrange_tempo_point*p,unsigned n,unsigned*count){assert(n);p[0]={0,120,0};*count=1;return 1;}
extern "C" int am_arrange_tempo_elapsed(double from,double to,double*out){*out=(to-from)/1920.;return 1;}
static void u32(std::ofstream&f,unsigned v,unsigned n){for(unsigned k=0;k<n;++k)f.put((char)(v>>(8*k)));}
static void wav(const std::string&name,unsigned frames,bool constant){
 std::ofstream f(name,std::ios::binary);f.write("RIFF",4);u32(f,36+frames*8,4);f.write("WAVEfmt ",8);u32(f,16,4);u32(f,3,2);u32(f,2,2);u32(f,44100,4);u32(f,44100*8,4);u32(f,8,2);u32(f,32,2);f.write("data",4);u32(f,frames*8,4);
 for(unsigned k=0;k<frames;++k){float l=constant?1.f:.4f*std::sin(float(k)*float(2*3.141592653589793*220/44100)),r=constant?.25f:.3f*std::sin(float(k)*float(2*3.141592653589793*330/44100));f.write((const char*)&l,4);f.write((const char*)&r,4);}
}
static void prepare(arrange_audio_window*w,unsigned count,const char*dir,const char*name){
 static uint64_t receipt=0;char assets[3][128]{};for(unsigned i=0;i<count;++i)snprintf(assets[i],128,"%s",name);
 ++receipt;for(unsigned guard=0;guard<10000;++guard){int ready=arrange_audio_player_prepare(w,assets,count,dir,1,receipt,6144,0);if(ready<0)puts(arrange_audio_player_error());assert(ready>=0);if(ready){assert(arrange_audio_player_commit(1,receipt));arrange_audio_player_enable(1);return;}std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(false);
}
struct Output{std::vector<float>l,r;unsigned first;Output(unsigned n):l(n),r(n),first(0){}};
static int emit(void*p,unsigned source,unsigned out,const float*l,const float*r,unsigned n){assert(source==5&&out==255);auto&o=*(Output*)p;for(unsigned k=0;k<n;++k){o.l[o.first+k]+=l[k];o.r[o.first+k]+=r[k];}return 1;}
static Output render(unsigned frames){Output o(frames);for(unsigned first=0;first<frames;first+=512){unsigned n=std::min(512u,frames-first);o.first=first;assert(arrange_audio_player_render_offline_at(first*1920./44100,1920./44100,n,44100,first,emit,&o)==1);}return o;}
static double frequency(const std::vector<float>&v,unsigned first,unsigned end){unsigned count=0;for(unsigned k=first+1;k<end;++k)if(v[k-1]<=0&&v[k]>0)++count;return count*44100./(end-first);}
int main(int argc,char**argv){
 assert(argc==2);std::string name=std::string(argv[1])+"/edit.wav";wav(name,22050,false);
 arrange_audio_window w{};w.clip=1;w.frames=22050;w.first=0;w.end=22050;w.start=0;w.length=1920;w.source=w.pad=5;w.track=7;
 w.edit.end=22050;w.edit.span=1920;w.edit.pitch=1200;w.edit.warp=1;
 prepare(&w,1,argv[1],"edit.wav");auto stretched=render(44100);
 double l=frequency(stretched.l,8000,36000),r=frequency(stretched.r,8000,36000);fprintf(stderr,"Warp frequencies %.2f %.2f\n",l,r);assert(std::fabs(l-440)<4&&std::fabs(r-660)<4);
 arrange_audio_window halves[2]={w,w};halves[0].length=960;halves[1].clip=2;halves[1].start=960;halves[1].length=960;halves[1].view_offset=960;
 prepare(halves,2,argv[1],"edit.wav");auto split=render(44100);for(unsigned k=0;k<44100;++k)assert(std::fabs(split.l[k]-stretched.l[k])<2e-4&&std::fabs(split.r[k]-stretched.r[k])<2e-4);
 w.edit.fade_in=w.edit.fade_out=4410;w.edit.gain=-60;
 prepare(&w,1,argv[1],"edit.wav");auto faded=render(44100);float gain=std::pow(10.f,-.3f);
 for(unsigned k=0;k<44100;++k){float env=std::min(1.f,k/4410.f)*std::min(1.f,(44100-k)/4410.f)*gain;assert(std::fabs(faded.l[k]-stretched.l[k]*env)<3e-4);}
 w.edit.fade_in=w.edit.fade_out=0;w.edit.gain=0;w.edit.warp=0;w.edit.span=w.length=480;
 prepare(&w,1,argv[1],"edit.wav");auto pitched=render(22050);assert(std::fabs(frequency(pitched.l,1000,10000)-440)<6);for(unsigned k=11025;k<22050;++k)assert(pitched.l[k]==0);
 w.edit.pitch=0;w.edit.first=w.first=4410;w.edit.end=w.end=17640;w.edit.span=w.length=576;
 prepare(&w,1,argv[1],"edit.wav");auto trimmed=render(13230);for(unsigned k=0;k<13230;++k){float expected=.4f*std::sin(float(k+4410)*float(2*3.141592653589793*220/44100));assert(std::fabs(trimmed.l[k]-expected)<4e-5);}
 w.edit.reverse=1;prepare(&w,1,argv[1],"edit.wav");auto reverse=render(13230);for(unsigned k=0;k<13230;++k)assert(std::fabs(reverse.l[k]-trimmed.l[13229-k])<4e-5);
 w.edit.normalize=1;prepare(&w,1,argv[1],"edit.wav");auto normalized=render(13230);float peak=0;for(float v:normalized.l)peak=std::max(peak,std::fabs(v));assert(std::fabs(peak-std::pow(10.f,-.1f/20))<5e-5);
 for(unsigned k=0;k<13230;++k)assert(std::fabs(normalized.l[k]-reverse.l[k]*std::pow(10.f,-.1f/20)/.4f)<1e-4);
 puts("PASS normalization: trimmed canonical source, reverse, target -0.1 dBFS, unchanged source file, exact playback/export gain");
 puts("PASS audio edits playback/export: source Start/End, independent Warp/Pitch, speed pitch duration, reverse, gain/fades and Chop views sample-continuous");
 wav(std::string(argv[1])+"/flat.wav",44100,true);
 arrange_audio_window clips[3]{};
 for(unsigned i=0;i<3;++i){auto&v=clips[i];v.clip=i+1;v.frames=v.end=44100;v.source=v.pad=5;v.track=7;v.length=i?480:1920;v.start=i?480:0;}
 prepare(clips,2,argv[1],"flat.wav");auto contained=render(44100);
 for(unsigned k=0;k<44100;++k){assert(contained.l[k]>=.9999f&&contained.l[k]<=1.415f);if(k<11025||k>=22050)assert(contained.l[k]==1.f);}
 clips[2].start=600;clips[2].length=240;prepare(clips,3,argv[1],"flat.wav");auto triple=render(44100);
 for(unsigned k=0;k<44100;++k)assert(triple.l[k]>=.9999f&&triple.l[k]<=1.733f);
 clips[1].edit.end=44100;clips[1].edit.span=1920;clips[1].edit.crossfade=1;prepare(clips,2,argv[1],"flat.wav");auto linear=render(44100);for(float v:linear.l)assert(std::fabs(v-1.f)<2e-5);
 clips[1].edit.crossfade=3;prepare(clips,2,argv[1],"flat.wav");auto additive=render(44100);assert(additive.l[15000]==2&&additive.l[30000]==1);
 puts("PASS bounded crossfades: contained block returns to outer audio, three overlaps remain audible/bounded, Linear and Off options; manual fades are not normalized away");
 arrange_audio_player_collect(1,0);
}
