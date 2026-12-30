#include <chrono>
#include <cassert>
#ifndef PLAYER
#define PLAYER "src/arrange_audio_player.cc"
#endif
#include PLAYER
#include <sys/resource.h>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
static int sink(void*file,unsigned source,unsigned out,const float*l,const float*r,unsigned n){
 if(file){auto f=(FILE*)file;fwrite(&source,4,1,f);fwrite(&out,4,1,f);fwrite(l,4,n,f);fwrite(r,4,n,f);}
 return 1;
}
static double cpu_us(){
 timespec t{};assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
 return t.tv_sec*1e6+t.tv_nsec*.001;
}
int main(int argc,char**argv){
 bool dump=argc>1&&!strcmp(argv[1],"pcm");
 bool control_loop=argc>1&&!strcmp(argv[1],"control");
 bool wrap=argc>1&&!strcmp(argv[1],"wrap");
 bool timings=control_loop||(argc>1&&!strcmp(argv[1],"time"));
 auto a=std::make_shared<Audio>();a->rate=44100;a->frames=44100;
 for(int i=0;i<88200;i++)a->pcm.push_back(float(i%997-500)/500);
 am_arrange_tempo_point points[]={{0,120,1},{960,145,0},{1920,98,0}};
 am_arrange_tempo_segment seg[3];am_arrange_timeline_plan p{1,0,30720,44100,1,{}};
 assert(am_arrange_tempo_prepare(points,3,seg,3,&p.tempo));
 am_arrange_timeline_span s{};s.epoch=1;s.frames=128;
 for(int count:{8,256,512}){
 Graph g{};g.epoch=g.receipt=1;g.length=p.to;g.looping=true;
 for(int i=0;i<count;i++){
 arrange_audio_window w{};w.start=(i/8%32)*960;w.length=960;w.clip=i+1;w.track=i%8+1;w.source=i%8;
 w.end=w.frames=w.edit.end=a->frames;w.edit.pitch=100-i%300;w.edit.gain=-32;w.edit.reverse=i%2;w.edit.fade_in=1100;w.edit.fade_out=3800;w.edit.curve=i%3;w.edit.span=960;
 g.clips.emplace_back(w,a,0,0);auto&c=g.clips.back();c.group=i%4;c.canonical_seconds=.5;
 if(i%3==0)c.overlaps.push_back({double(w.start),0,double(w.start+960),0,1});
 }
 auto run=[&](FILE*f){assert(render_graph(&g,live_scratch,0,1,128,0,-1,sink,f,&p,&s,1)==1);};
 if(argc>1&&!strcmp(argv[1],"edges")){
  // Force cache overflow, private export, partial tails and changing row counts.
  for(unsigned n:{1u,63u,128u,257u,512u,4097u,8192u}){
   for(unsigned i=0;i<g.clips.size();++i){
    auto &c=g.clips[i];c.window.start=(i%3)*16;c.group=(i/3)%16;
    c.render_include=i%5!=0;
   }
   for(int mode=0;mode<2;++mode){
    for(unsigned i=0;i<g.clips.size();++i)g.clips[i].group=mode?i%16:(i/3)%16;
    live_scratch.private_mix=mode;s.frames=n>3?n-3:1u;s.elapsed=.005L;
    assert(render_graph(&g,live_scratch,0,1,n,0,-1,sink,stdout,&p,&s,1)==1);

   }
  }
  continue;
 }
 if(dump){
  // Include partial blocks, multiple wraps and >2 clips in the same row.
  for(int mode=0;mode<3;mode++){
   if(mode==1)for(auto &clip:g.clips)clip.group=0;
   if(mode==2)for(auto &clip:g.clips)clip.group=32;
   for(int i=0;i<180;i++){
    s.elapsed=i*.093L;s.frames=i%5?128:59;run(stdout);
   }
   long double end;assert(am_arrange_prepared_seconds(&p.tempo,p.to,&end));
   s.elapsed=end-.001L;s.frames=128;run(stdout);
   p.to=2;s.elapsed=0;run(stdout);p.to=30720;
   assert(render_graph(&g,live_scratch,930,1,128,0,-1,sink,stdout,nullptr,nullptr,1)==1);
  }
  continue;
 }
 if(timings){
  struct Sample{double wall,cpu;long switches,faults;};
  std::vector<Sample> samples(20000);
  for(unsigned i=0;i<samples.size();++i){
   s.elapsed=(i%4000)*128.L/44100;
   rusage before{},after{};getrusage(RUSAGE_THREAD,&before);
   double cpu=cpu_us();auto t=std::chrono::steady_clock::now();
   if(control_loop){
    // CPU-only control. No graph, callbacks, memory traffic or syscalls.
    unsigned x=i;
    for(unsigned j=0;j<32000;++j)x=x*1664525u+1013904223u;
    asm volatile("" : "+r"(x));
   }else run(nullptr);
   auto stop=std::chrono::steady_clock::now();cpu=cpu_us()-cpu;
   getrusage(RUSAGE_THREAD,&after);
   samples[i]={std::chrono::duration<double,std::micro>(stop-t).count(),cpu,after.ru_nivcsw-before.ru_nivcsw,after.ru_majflt-before.ru_majflt};
  }
  for(auto &v:samples)printf("%d %.3f %.3f %ld %ld\n",count,v.wall,v.cpu,v.switches,v.faults);
  continue;
 }
 long double end=0;
 assert(am_arrange_prepared_seconds(&p.tempo,p.to,&end));
 std::vector<double> times;
 times.reserve(20000);
 for(int i=0;i<(wrap?1000:20000);++i){
  s.elapsed=wrap?end-.001L:(i%4000)*128.L/44100;
  auto t=std::chrono::steady_clock::now();run(nullptr);
  times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count());
 }
 std::sort(times.begin(),times.end());
 printf("%d clips: p50 %.1f p99 %.1f max %.1f us, over period %zu/%zu\n",count,times[times.size()/2],times[times.size()*99/100],times.back(),size_t(times.end()-std::upper_bound(times.begin(),times.end(),128e6/44100)),times.size());
 }
 if(dump||timings||(argc>1&&!strcmp(argv[1],"edges")))return 0;
 auto &c=control();
 for(unsigned cycle=1;cycle<=1000;++cycle){
  auto next=std::make_shared<Graph>();next->epoch=cycle;next->receipt=1;
  next->clips.emplace_back(arrange_audio_window{},a,0,0);c.ready=std::move(next);
  std::weak_ptr<const Graph> pending=c.ready;
  if(cycle%2){
   assert(arrange_audio_player_commit(cycle,1));readers.fetch_add(1);
   arrange_audio_player_collect(cycle+1,1);assert(!pending.expired()&&!active.load());
   readers.fetch_sub(1);
  }
  arrange_audio_player_collect(cycle+1,1);
  assert(pending.expired()&&a.use_count()==1);
 }
 puts("PASS 1000 project changes with pending and active PCM, including a busy reader");
}
