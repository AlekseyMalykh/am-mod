#include "src/arrange_audio_transform.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace am_pattern;
static double frequency(const std::vector<float>&pcm,unsigned channel){
 auto frames=pcm.size()/2;std::size_t lo=frames/4,hi=frames*3/4;unsigned count=0;
 for(auto i=lo+1;i<hi;++i)if(pcm[(i-1)*2+channel]<=0&&pcm[i*2+channel]>0)++count;
 return double(count)*44100/double(hi-lo);
}
static double rms(const std::vector<float>&pcm,std::size_t lo,std::size_t hi){double energy=0;for(auto i=lo;i<hi;++i)energy+=double(pcm[i*2])*pcm[i*2];return std::sqrt(energy/(hi-lo));}
static void check(const std::vector<float>&source,AudioTransform edit,double hz){
 std::vector<float>out;arrange_audio_transform(source,edit,out,8u*1024u*1024u);
 assert(out.size()==edit.frames*2);
 double l=frequency(out,0),r=frequency(out,1);std::printf("transform frames=%llu pitch=%d Hz=%.2f/%.2f rms=%.4f tail=%.4f\n",(unsigned long long)edit.frames,edit.pitch,l,r,rms(out,out.size()/8,out.size()*3/8),rms(out,out.size()/2-2205,out.size()/2));
 assert(std::fabs(l-hz)<8&&std::fabs(r-hz*1.5)<10);
 assert(rms(out,out.size()/8,out.size()*3/8)>.08&&rms(out,out.size()/2-2205,out.size()/2)>.025);
}
int main(){
 std::vector<float>source(44100*2);for(std::size_t n=0;n<source.size()/2;++n){double fade=std::min(1.,std::min(n/220.,(44100-n)/220.));source[n*2]=float(.4*fade*std::sin(n*220.*6.283185307179586/44100));source[n*2+1]=float(.4*fade*std::sin(n*330.*6.283185307179586/44100));}
 AudioTransform e;e.first=0;e.end=44100;e.frames=44100;
 check(source,e,220);e.frames=66150;check(source,e,220);
 e.pitch=1200;e.frames=44100;check(source,e,440);e.frames=22050;check(source,e,440);
 e.pitch=-1200;e.frames=88200;check(source,e,110);
 e.pitch=0;e.frames=44100;e.map={{11025,22050},{44100,44100}};check(source,e,220);e.map.clear();
 e.pitch=0;e.first=71;e.end=135;e.frames=64;std::vector<float>out;arrange_audio_transform(source,e,out,4096);assert(out[0]==source[142]&&out[127]==source[269]);
 e.reverse=true;arrange_audio_transform(source,e,out,4096);assert(out[0]==source[268]&&out[127]==source[143]);
 auto unchanged=out;bool failed=false;try{arrange_audio_transform(source,e,out,1);}catch(...){failed=true;}assert(failed&&out==unchanged);
 auto bad=source;bad[100]=std::numeric_limits<float>::quiet_NaN();failed=false;try{arrange_audio_transform(bad,e,out,4096);}catch(...){failed=true;}assert(failed&&out==unchanged);
 std::atomic<bool>cancel{true};failed=false;try{arrange_audio_transform(source,e,out,4096,&cancel);}catch(...){failed=true;}assert(failed&&out==unchanged);
 puts("PASS audio transform: exact duration, independent pitch/time, stereo frequencies, finite tail, source bounds/reverse, memory/NaN/cancel preserve prior output");
}
