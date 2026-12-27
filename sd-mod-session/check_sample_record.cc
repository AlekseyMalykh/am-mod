#include "src/sample_record.h"
#include <cassert>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <cerrno>
#include <sys/stat.h>
static thread_local bool realtime=false;
static std::atomic<void*> rings[4]{};
static std::atomic<unsigned> live_rings{0},peak_rings{0};
extern "C" void*__real_calloc(size_t,size_t);
extern "C" void __real_free(void*);
extern "C" void*__wrap_calloc(size_t n,size_t size){
 assert(!realtime);void*p=__real_calloc(n,size);
 if(p&&n*size==(1u<<17)*6*sizeof(float)){
  bool stored=false;for(auto&slot:rings){void*empty=nullptr;if(slot.compare_exchange_strong(empty,p)){stored=true;break;}}assert(stored);
  unsigned live=++live_rings,peak=peak_rings.load();while(live>peak&&!peak_rings.compare_exchange_weak(peak,live)){}
 }return p;
}
extern "C" void __wrap_free(void*p){
 assert(!realtime);if(p)for(auto&slot:rings){void*expected=p;if(slot.compare_exchange_strong(expected,nullptr)){--live_rings;break;}}
 __real_free(p);
}
static std::atomic<bool> fail_write{false},fail_sync{false},fail_directory_sync{false};
extern "C" int __real_fsync(int);
extern "C" int __wrap_fsync(int fd){assert(!realtime);struct stat st{};assert(!fstat(fd,&st));if(fail_sync.load()||(fail_directory_sync.load()&&S_ISDIR(st.st_mode))){errno=EIO;return -1;}return __real_fsync(fd);}
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" ssize_t __wrap_write(int fd,const void*p,size_t n){assert(!realtime);if(fail_write.load()){errno=ENOSPC;return -1;}return __real_write(fd,p,n);}
static void wait_for(unsigned expected){for(unsigned i=0;i<1000;++i){if(sample_record_state()==expected)return;std::this_thread::sleep_for(std::chrono::milliseconds(2));}std::fprintf(stderr,"Expected %u, state %u, error %s\n",expected,sample_record_state(),sample_record_error());assert(false);}
static std::vector<unsigned char> read(const char*path){FILE*f=std::fopen(path,"rb");assert(f);assert(!std::fseek(f,0,SEEK_END));long n=std::ftell(f);assert(n>=44);std::rewind(f);std::vector<unsigned char>b((size_t)n);assert(std::fread(b.data(),1,b.size(),f)==b.size());assert(!std::fclose(f));return b;}
static unsigned le(const std::vector<unsigned char>&b,unsigned at,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=(unsigned)b[at+i]<<(i*8);return v;}
static float pcm(const std::vector<unsigned char>&b,unsigned frame,unsigned ch){unsigned bits=le(b,44+(frame*2+ch)*3,3);int value=(bits&0x800000)?(int)bits-0x1000000:(int)bits;return value/8388607.f;}
static void validate(const std::vector<unsigned char>&b,unsigned frames){assert(b.size()==44+frames*6&&std::memcmp(b.data(),"RIFF",4)==0&&std::memcmp(b.data()+8,"WAVEfmt ",8)==0&&le(b,22,2)==2&&le(b,24,4)==48000&&le(b,34,2)==24&&le(b,40,4)==frames*6);}
static void audio(unsigned frames,const float*l,const float*r,int playing=1,int64_t tick=123){realtime=true;assert(sample_record_audio_begin(frames,48000));int live,offline;sample_record_audio_bind(&live);assert(sample_record_audio_matches(&live)&&!sample_record_audio_matches(&offline));assert(!sample_record_audio_begin(frames,48000));sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_source(3,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_commit(1,playing,tick);realtime=false;}
int main(int argc,char**argv){
 assert(argc==2);sample_record_config c{};c.rate=48000;c.tap=SAMPLE_RECORD_SOURCE_FX;c.limit=100;c.row[0]={1,0,1,0};c.row[1]={1,2,2,1};c.row[2]={1,3,3,0};unsigned pads[3];assert(sample_record_groups(&c,pads)==2&&pads[0]==0&&pads[1]==1);
 auto bad=c;bad.row[2].source=2;assert(!sample_record_groups(&bad,pads));bad=c;bad.row[1].source=1;assert(!sample_record_groups(&bad,pads));bad=c;bad.to_seq=1;assert(!sample_record_groups(&bad,pads));
 float l[512]{},r[512]{};for(unsigned n=0;n<512;++n){l[n]=.125f;r[n]=-.25f;}
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);audio(128,l,r);wait_for(SAMPLE_RECORD_READY);assert(sample_record_frames()==100&&sample_record_start_tick()==123);
 auto a=read(sample_record_file(0)),b=read(sample_record_file(1));validate(a,100);validate(b,100);assert(std::fabs(pcm(a,0,0)-.25f)<2e-7f&&std::fabs(pcm(a,99,1)+.5f)<2e-7f&&std::fabs(pcm(b,99,0)-.125f)<2e-7f);std::string removed=sample_record_file(0);sample_record_release(0);assert(access(removed.c_str(),F_OK));
 puts("PASS synchronized 24-bit stereo WAV groups, three sources -> two pads, shared-pad sum, exact limit, channels and cleanup");
 /* Button + To Seq preserves the complete attack from the first valid Play block. */
 c.to_seq=1;c.sequence=0x1234;c.threshold=0;c.limit=50;c.row[2].enabled=0;
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);
 audio(128,l,r,0);assert(sample_record_frames()==0&&sample_record_state()==SAMPLE_RECORD_WAITING);
 audio(128,l,r,1,-1);assert(sample_record_frames()==0);
 for(unsigned n=0;n<40;++n)l[n]=r[n]=0;
 audio(128,l,r,1,456);wait_for(SAMPLE_RECORD_READY);
 assert(sample_record_frames()==50&&sample_record_start_tick()==456);
 a=read(sample_record_file(0));b=read(sample_record_file(1));validate(a,50);validate(b,50);
 assert(pcm(a,0,0)==0&&pcm(b,39,0)==0&&std::fabs(pcm(a,40,0)-.125f)<2e-7f&&std::fabs(pcm(b,40,0)-.125f)<2e-7f);
 sample_record_release(0);
 puts("PASS Button To Seq waits for playback and a valid tick, retains leading silence and attack in every file");
 /* Auto + To Seq has a signal trigger even while stopped or without a native tick. */
 c.threshold=.1f;c.limit=150;
 for(int64_t tick:{(int64_t)-1,(int64_t)456}){
  assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);
  audio(32,l,r,0,tick);assert(sample_record_frames()==0&&sample_record_state()==SAMPLE_RECORD_WAITING);
  audio(128,l,r,0,tick);assert(sample_record_frames()==88&&sample_record_state()==SAMPLE_RECORD_RUNNING);
  audio(128,l,r,0,tick);wait_for(SAMPLE_RECORD_READY);
  assert(sample_record_frames()==150&&sample_record_start_tick()==(tick<0?0:tick));
  a=read(sample_record_file(0));b=read(sample_record_file(1));validate(a,150);validate(b,150);
  assert(std::fabs(pcm(a,0,0)-.125f)<2e-7f&&std::fabs(pcm(b,0,0)-.125f)<2e-7f);
  sample_record_release(0);
 }
 puts("PASS Auto To Seq waits for signal while stopped, continues across blocks, trims every file identically, uses current tick or zero");
 c.to_seq=0;c.threshold=0;c.limit=64;c.tap=SAMPLE_RECORD_TRACK_FX;c.row[0]={1,0,1,0};c.row[1]={1,2,1,0};c.row[2]={1,3,1,1};assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);realtime=true;assert(sample_record_audio_begin(128,48000));sample_record_audio_track(1,l,r);sample_record_audio_track(1,l,r);sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,l,r,10,10);sample_record_audio_commit(1,1,1);realtime=false;wait_for(SAMPLE_RECORD_READY);a=read(sample_record_file(0));b=read(sample_record_file(1));assert(a==b&&std::fabs(pcm(a,63,0)-.125f)<2e-7f);sample_record_release(0);
 puts("PASS Track FX shared-track deduplication per pad, same track to multiple pads, source taps excluded");
 c.tap=SAMPLE_RECORD_DRY;c.row[1].enabled=c.row[2].enabled=0;assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);realtime=true;assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,l,r,10,10);sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,.5f,.25f);sample_record_audio_commit(1,1,1);realtime=false;wait_for(SAMPLE_RECORD_READY);a=read(sample_record_file(0));assert(std::fabs(pcm(a,63,0)-.0625f)<2e-7f);sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);sample_record_stop();wait_for(SAMPLE_RECORD_ERROR);assert(std::strstr(sample_record_error(),"No audio"));sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);assert(!sample_record_audio_begin(128,44100));wait_for(SAMPLE_RECORD_ERROR);assert(std::strstr(sample_record_error(),"rate"));sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);fail_write.store(true);realtime=true;assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_commit(1,1,1);realtime=false;wait_for(SAMPLE_RECORD_ERROR);fail_write.store(false);assert(std::strstr(sample_record_error(),"file"));sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);fail_sync.store(true);assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_commit(1,1,1);wait_for(SAMPLE_RECORD_ERROR);fail_sync.store(false);assert(std::strstr(sample_record_error(),"file"));sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);fail_directory_sync.store(true);assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_commit(1,1,1);wait_for(SAMPLE_RECORD_ERROR);fail_directory_sync.store(false);assert(std::strstr(sample_record_error(),"file"));sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);removed=sample_record_file(0);sample_record_cancel();wait_for(SAMPLE_RECORD_IDLE);sample_record_release(0);assert(access(removed.c_str(),F_OK));
 c.to_arrange=1;c.to_seq=1;c.sequence=0;c.limit=128;c.threshold=0;c.tap=SAMPLE_RECORD_DRY;
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_timing(120,3);sample_record_audio_commit(1,1,999);wait_for(SAMPLE_RECORD_READY);assert(sample_record_start_tick()==2880&&sample_record_end_tick()==2885);sample_record_release(0);
 // Re-arm audio without stopping song: input PPQ can restart at zero while song clock is in its middle.
 c.arrange_punch=1;
 for(int64_t at:{4800,6720}){assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_timing(120,0);sample_record_audio_commit(1,1,at);wait_for(SAMPLE_RECORD_READY);assert(sample_record_start_tick()==at&&sample_record_end_tick()==at+5);sample_record_release(0);}
 c.arrange_punch=0;puts("PASS resumed Arrange audio uses current song clock when input recorder PPQ restarts at zero");
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);assert(sample_record_audio_begin(128,48000));sample_record_audio_commit(1,1,999);wait_for(SAMPLE_RECORD_ERROR);sample_record_release(0);
 /* Rows 3 device log: before Play (Arrange preparing playback) blocks carry no song position and must not fail the take. */
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);for(unsigned k=0;k<4;++k){assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_commit(1,0,-1);}assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!*sample_record_error());
 assert(sample_record_audio_begin(128,48000));sample_record_audio_source(0,SAMPLE_RECORD_DRY,l,r,1,1);sample_record_audio_timing(120,3);sample_record_audio_commit(1,1,999);wait_for(SAMPLE_RECORD_READY);assert(sample_record_start_tick()==2880);sample_record_release(0);
 assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);assert(sample_record_audio_begin(128,48000));sample_record_audio_commit(1,1,999);wait_for(SAMPLE_RECORD_ERROR);assert(!strcmp(sample_record_error(),"Song position unavailable"));sample_record_release(0);
 puts("PASS Arrange timing uses audio playhead PPQ/BPM and frame duration, no selected-sequence dependency; missing audio clock rejected only for written blocks (none before Play)");
 /* Independent destinations keep their own writer, threshold and lifecycle. */
 c={};c.rate=48000;c.tap=SAMPLE_RECORD_SOURCE_FX;c.threshold=.1f;c.row[0]={1,0,0,4};c.row[1]={1,3,0,4};
 sample_record_context(1);assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);
 auto second=c;second.row[0].enabled=0;second.row[1]={1,2,0,5};second.threshold=.3f;
 sample_record_context(2);assert(sample_record_begin(argv[1],&second));wait_for(SAMPLE_RECORD_WAITING);
 sample_record_context(0);assert(sample_record_state()==SAMPLE_RECORD_IDLE);
 for(unsigned n=0;n<512;++n)l[n]=r[n]=.125f;
 audio(64,l,r);sample_record_context(1);assert(sample_record_state()==SAMPLE_RECORD_RUNNING&&sample_record_frames()==64);
 sample_record_context(2);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());
 for(unsigned n=0;n<512;++n)l[n]=r[n]=.375f;
 audio(64,l,r);assert(sample_record_frames()==64);
 sample_record_context(1);sample_record_stop();wait_for(SAMPLE_RECORD_READY);a=read(sample_record_file(0));validate(a,128);assert(std::fabs(pcm(a,0,0)-.25f)<2e-7f&&std::fabs(pcm(a,127,0)-.75f)<2e-7f);
 std::string kept=sample_record_file(0);sample_record_release(1);assert(!access(kept.c_str(),F_OK));
 /* Re-arm only destination 1; destination 2 never resets its time or frames. */
 c.row[0].pad=c.row[1].pad=6;c.threshold=.9f;assert(sample_record_begin(argv[1],&c));wait_for(SAMPLE_RECORD_WAITING);
 audio(64,l,r);assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!sample_record_frames());
 sample_record_context(2);assert(sample_record_state()==SAMPLE_RECORD_RUNNING&&sample_record_frames()==128);
 sample_record_stop();wait_for(SAMPLE_RECORD_READY);b=read(sample_record_file(0));validate(b,128);assert(std::fabs(pcm(b,0,0)-.375f)<2e-7f&&std::fabs(pcm(b,127,0)-.375f)<2e-7f);sample_record_release(0);
 sample_record_context(1);sample_record_cancel();wait_for(SAMPLE_RECORD_IDLE);sample_record_release(0);sample_record_context(0);assert(sample_record_state()==SAMPLE_RECORD_IDLE);
 unlink(kept.c_str());auto slash=kept.rfind('/');rmdir(kept.substr(0,slash).c_str());
 puts("PASS independent pad stop/save/re-arm, uninterrupted other destination, per-pad thresholds, shared-pad sum and legacy/Arrange context isolation");
 assert(!live_rings.load());
 /* Four simultaneous contexts across repeated completed/cancelled takes:
  * exact ownership, rather than allocator-dependent RSS after free. */
 sample_record_config stress{};stress.rate=48000;stress.tap=SAMPLE_RECORD_SOURCE_FX;stress.limit=64;stress.row[0]={1,0,1,0};
 for(unsigned pass=0;pass<8;++pass){
  for(unsigned index=0;index<4;++index){sample_record_context(index);assert(sample_record_begin(argv[1],&stress));wait_for(SAMPLE_RECORD_WAITING);}
  assert(live_rings.load()==4);
  if(pass&1){for(unsigned index=0;index<4;++index){sample_record_context(index);sample_record_cancel();wait_for(SAMPLE_RECORD_IDLE);sample_record_release(0);}}
  else{sample_record_context(0);audio(64,l,r);for(unsigned index=0;index<4;++index){sample_record_context(index);wait_for(SAMPLE_RECORD_READY);sample_record_release(0);}}
  assert(!live_rings.load());
 }
 sample_record_context(0);assert(peak_rings.load()==4);
 puts("PASS recorder ring ownership: 32 repeated completed/cancelled takes, 4 simultaneous contexts, peak 12 MiB, zero live rings after each round");
 puts("PASS Dry/Source FX/Track FX selection, empty Stop without audio callback, rate change, disk-full and flush errors, cancellation and owned-file cleanup");return 0;
}
