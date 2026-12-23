#ifndef AM_ARRANGE_AUDIO_TRANSFORM_H
#define AM_ARRANGE_AUDIO_TRANSFORM_H
/* Control/worker only. Immutable input, bounded output; never used on audio. */
#include "third_party/signalsmith-stretch/signalsmith-stretch.h"
#include <vector>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <atomic>
namespace am_pattern {
struct AudioWarpPoint {std::uint64_t output,input;AudioWarpPoint(std::uint64_t out=0,std::uint64_t in=0):output(out),input(in){}};
struct AudioTransform {
 std::uint64_t first=0,end=0,frames=0;
 unsigned rate=44100;int pitch=0;bool reverse=false;
 std::vector<AudioWarpPoint> map;
};
struct AudioTransformInput {
 const std::vector<float>*pcm;const AudioTransform*edit;std::uint64_t offset;
 struct Channel {
  const AudioTransformInput*view;unsigned channel;
  float operator[](int at)const {
   auto index=view->offset+(unsigned)at;const auto&e=*view->edit;
   if(index>=e.end-e.first)return 0;
   auto frame=e.reverse?e.end-1-index:e.first+index;return (*view->pcm)[frame*2+channel];
  }
 };
 Channel operator[](int channel)const{return {this,(unsigned)channel};}
};
inline void arrange_audio_transform(const std::vector<float>&source,const AudioTransform&e,
 std::vector<float>&result,std::size_t max_bytes,const std::atomic<bool>*cancel=nullptr){
 if(source.size()%2||e.first>=e.end||e.end>source.size()/2||!e.frames||e.frames>max_bytes/8||e.frames>UINT32_MAX||e.rate<8000||e.rate>192000||e.pitch<-2400||e.pitch>2400)throw std::runtime_error("Invalid audio transformation or memory limit");
 for(float v:source)if(!std::isfinite(v))throw std::runtime_error("Invalid source PCM");
 if(!e.map.empty()){
  std::uint64_t in=0,out=0;for(const auto&p:e.map){if(p.input<in||p.output<=out||p.input>e.end-e.first||p.output>e.frames)throw std::runtime_error("Invalid warp map");in=p.input;out=p.output;}
  if(in!=e.end-e.first||out!=e.frames)throw std::runtime_error("Incomplete warp map");
 }
 std::vector<float> pcm((std::size_t)e.frames*2);
 if(!e.pitch&&e.frames==e.end-e.first&&e.map.empty()){
  for(std::uint64_t n=0;n<e.frames;++n){if(cancel&&!(n&4095)&&cancel->load())throw std::runtime_error("Audio preparation cancelled");auto i=e.reverse?e.end-1-n:e.first+n;pcm[n*2]=source[i*2];pcm[n*2+1]=source[i*2+1];}
  result.swap(pcm);return;
 }
 // Stable phase choices make reloading and Chop views reproduce the same PCM.
 signalsmith::stretch::SignalsmithStretch<float> stretch(0);
 stretch.presetDefault(2,(float)e.rate);stretch.setTransposeSemitones(e.pitch*.01f);
 auto input_latency=(unsigned)stretch.inputLatency(),output_latency=(unsigned)stretch.outputLatency();
 AudioTransformInput input{&source,&e,0};
 stretch.seek(input,(int)input_latency,double(e.end-e.first)/double(e.frames));
 constexpr unsigned block=512;float left[block],right[block];float*channels[2]={left,right};
 std::uint64_t processed=0,consumed=0,written=0;std::size_t segment=0;
 auto write=[&](const float*l,const float*r,unsigned count){for(unsigned n=0;n<count;++n,++written)if(written>=output_latency&&written-output_latency<e.frames){auto i=(std::size_t)(written-output_latency);if(!std::isfinite(l[n])||!std::isfinite(r[n]))throw std::runtime_error("Invalid transformed PCM");pcm[i*2]=l[n];pcm[i*2+1]=r[n];}};
 while(processed<e.frames){
  if(cancel&&cancel->load())throw std::runtime_error("Audio preparation cancelled");
  auto next=std::min<std::uint64_t>(e.frames,processed+block);std::uint64_t target=0;
  if(e.map.empty())target=(std::uint64_t)((__uint128_t)next*(e.end-e.first)/e.frames);
  else {
   while(segment+1<e.map.size()&&next>e.map[segment].output)++segment;
   auto previous=segment?e.map[segment-1]:AudioWarpPoint{};const auto&p=e.map[segment];
   target=previous.input+(std::uint64_t)((__uint128_t)(next-previous.output)*(p.input-previous.input)/(p.output-previous.output));
  }
  if(target<consumed||target-consumed>INT32_MAX)throw std::runtime_error("Warp step exceeds limits");
  input.offset=(std::uint64_t)input_latency+consumed;
  stretch.process(input,(int)(target-consumed),channels,(int)(next-processed));write(left,right,(unsigned)(next-processed));
  consumed=target;processed=next;
 }
 std::vector<float> tail_left(output_latency),tail_right(output_latency);float*tail[2]={tail_left.data(),tail_right.data()};
 // flush resets its STFT state: call it once for the entire remaining tail.
 stretch.flush(tail,(int)output_latency);write(tail_left.data(),tail_right.data(),output_latency);
 if(written<e.frames+output_latency)throw std::runtime_error("Incomplete audio transformation");
 result.swap(pcm);
}
}
#endif
