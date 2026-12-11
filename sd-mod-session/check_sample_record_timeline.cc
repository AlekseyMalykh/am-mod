#include "src/sample_record.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <chrono>
#include <new>
#include <unistd.h>
static thread_local bool realtime=false;
void*operator new(size_t n){assert(!realtime);if(void*p=malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{assert(!realtime);free(p);}
void operator delete(void*p,size_t)noexcept{assert(!realtime);free(p);}
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int f,const void*p,size_t n){assert(!realtime);return __real_write(f,p,n);}
extern "C" int __wrap_fsync(int f){assert(!realtime);return __real_fsync(f);}
static am_arrange_tempo_segment linear[]={{0,0,120,-.03125L},{1920,0,60,0}};
static am_arrange_tempo_segment step[]={{0,0,120,0},{960,.5L,90,0}};
static long double seconds(int kind,long double tick){return kind?(tick<=960?tick/1920:.5L+(tick-960)/1440):-2*logl(1-tick/3840);}
static long double tick_at(int kind,long double sec){return kind?(sec<=.5L?sec*1920:960+(sec-.5L)*1440):3840*(1-expl(-sec/2));}
static am_arrange_capture_span span(int kind,bool loop,uint64_t frame,unsigned frames){
 am_arrange_capture_span s{};s.epoch=77;s.frame=frame;s.frames=frames;s.rate=44100;s.looping=loop;s.from=480;s.to=1440;
 s.begin_seconds=seconds(kind,480);s.end_seconds=seconds(kind,1440);s.tempo={kind?step:linear,2};return s;
}
static uint64_t edge(int kind,unsigned lap){return (uint64_t)ceill((seconds(kind,1440)-seconds(kind,480))*44100*lap-1e-8L);}
static float pcm(uint64_t frame,unsigned channel){return .15f+float(frame%1000)*.0001f+channel*.2f;}
static void wait(unsigned state){for(unsigned n=0;n<3000;++n){if(sample_record_state()==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}fprintf(stderr,"state=%u expected=%u: %s\n",sample_record_state(),state,sample_record_error());assert(false);}
static sample_record_config config(unsigned loops){sample_record_config c{};c.rate=44100;c.to_seq=c.to_arrange=1;c.tap=SAMPLE_RECORD_SOURCE_FX;c.loop_count=loops;c.loop_ticks=960;c.loop_bpm=175;c.row[1]={1,2,1,32};for(unsigned i=0;i<loops;++i)c.loop_pads[i][0]=32+i;return c;}
static void drive(int kind,bool loop,uint64_t first,unsigned count,unsigned silent=0){
 static float l[8192],r[8192];unsigned turn=0;
 for(uint64_t at=first;at<first+count;){unsigned frames=turn++%3==0?37:turn%3==1?500:128;if(frames>first+count-at)frames=(unsigned)(first+count-at);
  for(unsigned n=0;n<frames;++n){l[n]=at+n<silent?0:pcm(at+n,0);r[n]=at+n<silent?0:pcm(at+n,1);}
  realtime=true;if(sample_record_audio_begin(frames,44100)){
   sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);auto s=span(kind,loop,at,frames);
   if(!loop){uint64_t end=edge(kind,1);s.frames=at>=end?0:(unsigned)std::min<uint64_t>(frames,end-at);s.ended=at+s.frames==end;}
   sample_record_audio_timeline(&s);sample_record_audio_commit(1,0,-1); // native transport deliberately stopped
  }realtime=false;at+=frames;std::this_thread::sleep_for(std::chrono::microseconds(20));
 }
}
static void inspect(const char*path,uint64_t frames,uint64_t source){FILE*f=fopen(path,"rb");assert(f);fseek(f,0,SEEK_END);assert(ftell(f)==44+(long)frames*6);rewind(f);unsigned char h[44];assert(fread(h,1,44,f)==44&&!memcmp(h,"RIFF",4)&&h[34]==24);
 for(uint64_t i=0;i<frames;++i)for(unsigned ch=0;ch<2;++ch){unsigned char b[3];assert(fread(b,1,3,f)==3);int value=b[0]|b[1]<<8|b[2]<<16;if(value&0x800000)value-=0x1000000;assert(fabs(value/8388607.f-pcm(source+i,ch))<3e-7);}
 fclose(f);
}
static sample_record_segment take(unsigned pass,uint64_t frames,int64_t ticks,uint64_t source){sample_record_segment s{};for(unsigned i=0;i<3000;++i){if(sample_record_loop_take(&s)){assert(s.pass==pass&&s.frames==frames&&s.ticks==ticks);inspect(s.paths[0],frames,source);sample_record_loop_ack();return s;}std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(false);return s;}
int main(int argc,char**argv){assert(argc==2);linear[1].seconds=2*logl(2);
 for(int kind=0;kind<2;++kind){auto c=config(3);assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);
  am_arrange_capture_span silent{};silent.rate=44100;assert(sample_record_audio_begin(128,44100));sample_record_audio_timeline(&silent);sample_record_audio_commit(1,0,-1);assert(!sample_record_frames());
  unsigned count=(unsigned)edge(kind,2)+137;drive(kind,true,0,count);sample_record_stop();wait(SAMPLE_RECORD_READY);
  take(0,edge(kind,1),960,0);take(1,edge(kind,2)-edge(kind,1),960,edge(kind,1));
  long double sec=seconds(kind,480)+(long double)count/44100-2*(seconds(kind,1440)-seconds(kind,480));
  take(2,137,(int64_t)llroundl(tick_at(kind,sec)-480),edge(kind,2));assert(sample_record_frames()==count);sample_record_release(0);
  c=config(1);assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(kind,true,0,(unsigned)edge(kind,1)+8192);wait(SAMPLE_RECORD_READY);take(0,edge(kind,1),960,0);assert(sample_record_frames()==edge(kind,1));sample_record_release(0);
 }
 auto c=config(1);c.loop_wait_wrap=1;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,true,1234,(unsigned)(edge(0,2)+100-1234));wait(SAMPLE_RECORD_READY);take(0,edge(0,2)-edge(0,1),960,edge(0,1));sample_record_release(0);
 c=config(1);c.loop_wait_wrap=1;c.arrange_count_in_ticks=1920;c.arrange_count_in_unit=960;
 assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,true,1234,(unsigned)(edge(0,4)+100-1234));wait(SAMPLE_RECORD_READY);take(0,edge(0,4)-edge(0,3),960,edge(0,3));sample_record_release(0);
 c=config(0);c.threshold=.1f;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,false,0,(unsigned)edge(0,1)+128,1500);wait(SAMPLE_RECORD_READY);
 assert(sample_record_frames()==edge(0,1)-1500&&sample_record_end_tick()==960);assert(sample_record_start_tick()==llroundl(tick_at(0,seconds(0,480)+1500/44100.L)-480));inspect(sample_record_file(0),edge(0,1)-1500,1500);sample_record_release(0);
 c=config(0);c.arrange_count_in_ticks=480;c.arrange_count_in_unit=960;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,false,0,(unsigned)edge(0,1)+128);wait(SAMPLE_RECORD_READY);
 uint64_t start=(uint64_t)ceill((seconds(0,960)-seconds(0,480))*44100);assert(sample_record_start_tick()==480&&sample_record_frames()==edge(0,1)-start);inspect(sample_record_file(0),edge(0,1)-start,start);sample_record_release(0);
 c=config(0);c.limit=1;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,false,0,128);wait(SAMPLE_RECORD_READY);assert(sample_record_frames()==1&&sample_record_start_tick()==0&&sample_record_end_tick()==1);inspect(sample_record_file(0),1,0);sample_record_release(0);
 c=config(0);c.threshold=.1f;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,false,0,(unsigned)edge(0,1),(unsigned)edge(0,1)-1);wait(SAMPLE_RECORD_READY);assert(sample_record_frames()==1&&sample_record_start_tick()==959&&sample_record_end_tick()==960);inspect(sample_record_file(0),1,edge(0,1)-1);sample_record_release(0);
 c=config(0);assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);drive(0,false,0,1000);drive(0,false,2000,128);wait(SAMPLE_RECORD_ERROR);assert(*sample_record_error());sample_record_release(0);
 puts("PASS own-clock WAV capture: exact Step/Linear nonzero loops, fractional frame boundaries without accumulated drift, durable passes and partial Stop, One pass, wait-wrap punch, threshold placement, musical punch count-in, natural short final buffer, native clock stopped, discontinuity rejection; real 24-bit stereo WAV and no RT allocation/write/fsync");return 0;
}
