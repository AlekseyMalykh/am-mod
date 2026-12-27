#ifndef HOST_AUDIO_SOURCE
#define HOST_AUDIO_SOURCE "src/arrange_audio_player.cc"
#endif
#include HOST_AUDIO_SOURCE
#include <cassert>
#include <chrono>
#include <cstdio>

static uint64_t digest=1469598103934665603ull;
static int checksum(void*,unsigned,unsigned,const float*l,const float*r,unsigned n){
 for(unsigned i=0;i<n;++i)for(unsigned ch=0;ch<2;++ch){uint32_t bits;float x=ch?r[i]:l[i];assert(std::isfinite(x));std::memcpy(&bits,&x,4);digest^=bits;digest*=1099511628211ull;}
 return 1;
}
int main(int argc,char**){
 Graph graph{};graph.epoch=graph.receipt=1;graph.length=8192;graph.looping=false;
 auto audio=std::make_shared<Audio>();audio->epoch=1;audio->frames=8192;audio->rate=44100;audio->pcm.resize(16384);
 for(unsigned i=0;i<audio->pcm.size();++i)audio->pcm[i]=float(int(i%31)-15)/64;
 for(unsigned j=0;j<3;++j){arrange_audio_window w{};w.clip=j+1;w.track=5;w.source=w.pad=5;w.frames=w.end=w.length=8192;graph.clips.emplace_back(w,audio,0,0);graph.clips.back().group=31;}
 std::unique_ptr<RenderScratch>scratch(new RenderScratch);scratch->private_mix=true;
 // Large/small alternating callbacks exercise row stride and stale tail data.
 for(unsigned n:{1u,256u,17u,4096u,3u,1024u,256u})assert(render_graph(&graph,*scratch,0,1,n,0,-1,checksum,nullptr,nullptr,nullptr,0)==1);
 std::printf("PCM %016llx\n",(unsigned long long)digest);
 if(argc>1){
  const unsigned rounds=5000;auto begin=std::chrono::steady_clock::now();
  for(unsigned i=0;i<rounds;++i)assert(render_graph(&graph,*scratch,0,1,256,0,-1,checksum,nullptr,nullptr,nullptr,0)==1);
  auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-begin).count();
  std::printf("BENCH %lld %u\n",(long long)ns,rounds);
 }
 puts("PASS real Arrange normalization on row 31: varied callback sizes, three overlapping regions, finite PCM");
}
