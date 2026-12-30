#include "sample_record.h"
#include "record_count_in.h"
#include "record_memory.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <thread>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace {
constexpr unsigned ring_size=1u<<17,max_block=8192;
enum {OK,FILE_ERROR,OVERFLOW,RATE_CHANGED,EMPTY,BLOCK_ERROR};
struct Recorder {
 sample_record_config config{};
 unsigned count=0,pads[3]{},group[3]{};
 float*ring=nullptr;
 float mix[3][2][max_block]{};
 char directory[1024]{},paths[3][1100]{};
 std::atomic<unsigned> state{SAMPLE_RECORD_IDLE},stop{0},cancel{0},failure{0},users{0};
 std::atomic<uint64_t> written{0},read{0},frames{0};
 std::atomic<int64_t> tick{-1},end_tick{-1};
 std::atomic<uint32_t> peaks[3][2]{};
 double musical_duration=0;
 std::thread worker;
 char loop_paths[SAMPLE_RECORD_LOOP_PASSES][3][1100]{};
 std::atomic<uint64_t> loop_boundaries[SAMPLE_RECORD_LOOP_PASSES]{};
 std::atomic<int64_t> loop_lengths[SAMPLE_RECORD_LOOP_PASSES]{};
 std::atomic<unsigned> loop_completed{0},loop_ready{0},loop_acknowledged{0},loop_done{0};
 unsigned loop_pass=0;double loop_phase=-1,loop_duration=0,loop_duration_error=0;
 double loop_tempo=0; /* playhead tempo of the first block heard while the loop plays */
 bool own_seen=false,own_wait_seen=false,started_playing=false;
 uint64_t own_epoch=0,own_next_frame=0,own_start_frame=0,own_boundary=0;
 long double own_punch_tick=0;
 ~Recorder(){cancel.store(1);if(worker.joinable())worker.join();std::free(ring);}
} recorders[4];
/* Control/worker context 0 is the grouped Arrange/legacy take; 1..3 are
 * independent Sample destinations. The render owner visits every live context. */
thread_local unsigned context=0;
struct Block {unsigned frames=0;double bpm=0,ppq=0;const void*destination=nullptr;unsigned tracks[3]{};bool own=false;am_arrange_capture_span timeline{};} ;
thread_local Block blocks[4];
std::atomic_flag owners[4]={ATOMIC_FLAG_INIT,ATOMIC_FLAG_INIT,ATOMIC_FLAG_INIT,ATOMIC_FLAG_INIT};
thread_local unsigned audio_mask=0;
#define rec recorders[context]
#define block_frames blocks[context].frames
#define block_bpm blocks[context].bpm
#define block_ppq blocks[context].ppq
#define block_destination blocks[context].destination
#define seen_tracks blocks[context].tracks
#define audio_owner owners[context]
float finite(float x){return std::isfinite(x)?x:0;}
void put(unsigned char*p,uint32_t value,unsigned bytes){for(unsigned i=0;i<bytes;++i)p[i]=(unsigned char)(value>>(i*8));}
bool write_all(int fd,const void*data,size_t size){auto*p=static_cast<const unsigned char*>(data);while(size){ssize_t n=write(fd,p,size);if(n<0&&errno==EINTR)continue;if(n<=0)return false;p+=n;size-=(size_t)n;}return true;}
bool header(int fd,uint64_t frames,unsigned rate){unsigned char h[44]{};uint32_t size=(uint32_t)(frames*6);std::memcpy(h,"RIFF",4);put(h+4,size+36,4);std::memcpy(h+8,"WAVEfmt ",8);put(h+16,16,4);put(h+20,1,2);put(h+22,2,2);put(h+24,rate,4);put(h+28,rate*6,4);put(h+32,6,2);put(h+34,24,2);std::memcpy(h+36,"data",4);put(h+40,size,4);return lseek(fd,0,SEEK_SET)==0&&write_all(fd,h,sizeof h)&&fsync(fd)==0;}
bool sync_directory(const char*path){int fd=open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return false;bool good=fsync(fd)==0;if(close(fd))good=false;return good;}
/* 4 Dec 2026 (Rows 3 device log): why the last block failed: 1 size, 2 Mixer bus, 3 no song position, 4 tempo differs from the loop. */
static std::atomic<unsigned> block_reason{0};
static void block_fail(unsigned why){block_reason.store(why,std::memory_order_relaxed);rec.failure.store(BLOCK_ERROR);}
#include "sample_record_loop.inc"
#include "sample_record_timeline.inc"
void writer(unsigned index){
 context=index;
 if(rec.config.loop_count){loop_writer();return;}
 int fd[3]={-1,-1,-1};unsigned char empty[44]{};
 for(unsigned g=0;g<rec.count;++g){fd[g]=open(rec.paths[g],O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);if(fd[g]<0||!write_all(fd[g],empty,44))rec.failure.store(FILE_ERROR);}
 rec.state.store(rec.failure.load()?SAMPLE_RECORD_FINISHING:SAMPLE_RECORD_WAITING,std::memory_order_release);
 uint64_t saved=0;
 while(!rec.cancel.load()&&!rec.failure.load()){
  uint64_t from=rec.read.load(std::memory_order_relaxed),end=rec.written.load(std::memory_order_acquire);
  unsigned count=(unsigned)std::min<uint64_t>(end-from,4096);
  if(!count){if(rec.stop.load()&&!rec.users.load(std::memory_order_acquire)&&rec.written.load(std::memory_order_acquire)==from)break;usleep(2000);continue;}
  unsigned char bytes[4096*6];
  for(unsigned g=0;g<rec.count;++g){
   for(unsigned n=0;n<count;++n)for(unsigned ch=0;ch<2;++ch){float value=rec.ring[(((from+n)&(ring_size-1))*3+g)*2+ch];value=std::max(-1.f,std::min(1.f,value));put(bytes+(n*2+ch)*3,(uint32_t)(int32_t)std::lrint(value*8388607.f),3);}
   if(!write_all(fd[g],bytes,count*6))rec.failure.store(FILE_ERROR);
  }
  saved+=count;rec.read.store(from+count,std::memory_order_release);
 }
 rec.state.store(SAMPLE_RECORD_FINISHING,std::memory_order_release);
 while(rec.users.load(std::memory_order_acquire))usleep(1000);
 if(!saved&&!rec.cancel.load()&&!rec.failure.load())rec.failure.store(EMPTY);
 for(unsigned g=0;g<rec.count;++g)if(fd[g]>=0){if(!rec.cancel.load()&&!rec.failure.load()&&!header(fd[g],saved,rec.config.rate))rec.failure.store(FILE_ERROR);if(close(fd[g]))rec.failure.store(FILE_ERROR);}
 /* Publish READY only after both file contents and their directory entries are durable. */
 if(!rec.cancel.load()&&!rec.failure.load()){
  char parent[sizeof rec.directory];std::memcpy(parent,rec.directory,sizeof parent);char*slash=std::strrchr(parent,'/');
  if(!slash)rec.failure.store(FILE_ERROR);
  else{if(slash==parent)slash[1]=0;else *slash=0;if(!sync_directory(rec.directory)||!sync_directory(parent))rec.failure.store(FILE_ERROR);}
 }
 rec.state.store(rec.cancel.load()?SAMPLE_RECORD_IDLE:rec.failure.load()?SAMPLE_RECORD_ERROR:SAMPLE_RECORD_READY,std::memory_order_release);
}
void add(unsigned g,const float*l,const float*r,float gl,float gr){for(unsigned n=0;n<block_frames;++n){rec.mix[g][0][n]+=finite(l?l[n]:0)*gl;rec.mix[g][1][n]+=finite(r?r[n]:0)*gr;}}
}
extern "C" unsigned sample_record_groups(const sample_record_config*c,unsigned pads[3]){
 if(c&&c->arrange_count_in_ticks&&(!c->to_arrange||c->arrange_count_in_ticks>64u*3840||!c->arrange_count_in_unit||c->arrange_count_in_unit>3840))return 0;
 if(!c||!pads||c->tap>SAMPLE_RECORD_TRACK_FX||c->to_seq>1||c->to_arrange>1||c->arrange_punch>1||(c->arrange_punch&&!c->to_arrange)||(c->to_arrange&&!c->to_seq)||c->rate<8000||c->rate>192000||!std::isfinite(c->threshold)||c->threshold<0||c->threshold>1||(c->to_seq&&!c->to_arrange&&!c->sequence))return 0;
 unsigned count=0,seen=0;
 for(const auto&r:c->row){if(r.enabled>1||r.source>=4||r.output>8||r.pad>=128)return 0;if(!r.enabled)continue;if(seen&(1u<<r.source))return 0;seen|=1u<<r.source;unsigned g=0;while(g<count&&pads[g]!=r.pad)++g;if(g==count)pads[count++]=r.pad;}
 if((seen&2)&&(seen&12))return 0;
 if((!c->synth_id!=!c->synth_epoch)||(c->synth_id&&(!(seen&1)||c->tap==SAMPLE_RECORD_TRACK_FX)))return 0;
 return count;
}
extern "C" int sample_record_begin(const char*directory,const sample_record_config*c){
 if(!directory||!*directory||rec.state.load()!=SAMPLE_RECORD_IDLE||rec.worker.joinable())return 0;
 unsigned pads[3]{};unsigned count=sample_record_groups(c,pads);if(!count)return 0;
 if(c->loop_count){
  if(!c->to_arrange||c->loop_count>SAMPLE_RECORD_LOOP_PASSES||c->loop_wait_wrap>1||c->loop_ticks<1||c->loop_ticks>INT64_C(960)*128*64||!std::isfinite(c->loop_bpm)||c->loop_bpm<20||c->loop_bpm>999||c->threshold!=0)return 0;
  if(c->loop_ticks*(double)c->rate/(c->loop_bpm*16)>(double)((UINT32_MAX-36)/6))return 0;
  unsigned used[8]{};for(unsigned p=0;p<c->loop_count;++p)for(unsigned g=0;g<count;++g){unsigned pad=c->loop_pads[p][g];if(pad>=128||(used[pad/16]&(1u<<(pad%16)))||(!p&&pad!=pads[g]))return 0;used[pad/16]|=1u<<(pad%16);}
 }
 record_memory_trace("ring-before",context,count);
 auto*ring=static_cast<float*>(std::calloc((size_t)ring_size*6,sizeof(float)));if(!ring)return 0;
 rec.config=*c;rec.config.limit=c->limit?std::min<uint64_t>(c->limit,(UINT32_MAX-36)/6):(UINT32_MAX-36)/6;
 for(auto&group:rec.peaks)for(auto&peak:group)peak.store(0,std::memory_order_relaxed);
 rec.count=count;std::memcpy(rec.pads,pads,sizeof pads);rec.ring=ring;
 /* Touch capture pages on the preparation owner before arming. */
 for(size_t i=0;i<(size_t)ring_size*6;i+=1024)static_cast<volatile float*>(ring)[i]=0;
 record_memory_trace("ring-ready",context,count);
 std::memset(rec.mix,0,sizeof rec.mix);
 if(std::snprintf(rec.directory,sizeof rec.directory,"%s/RecordInputs-XXXXXX",directory)>=(int)sizeof rec.directory||!mkdtemp(rec.directory)){std::free(rec.ring);rec.ring=nullptr;rec.directory[0]=0;return 0;}
 char path_directory[1024];std::memcpy(path_directory,rec.directory,sizeof path_directory);
 for(unsigned g=0;g<count;++g)std::snprintf(rec.paths[g],sizeof rec.paths[g],"%.1023s/Take-%c%02u.wav",path_directory,'A'+pads[g]/16,pads[g]%16+1);
 rec.started_playing=false;rec.own_seen=rec.own_wait_seen=false;rec.own_epoch=rec.own_next_frame=rec.own_start_frame=rec.own_boundary=0;rec.own_punch_tick=0;
 rec.loop_pass=0;rec.loop_phase=-1;rec.loop_duration=rec.loop_duration_error=0;rec.loop_tempo=0;rec.loop_completed.store(0);rec.loop_ready.store(0);rec.loop_acknowledged.store(0);rec.loop_done.store(0);
 for(unsigned p=0;p<c->loop_count;++p){rec.loop_lengths[p].store(c->loop_ticks);for(unsigned g=0;g<count;++g){unsigned pad=c->loop_pads[p][g];std::snprintf(rec.loop_paths[p][g],1100,"%.1023s/Loop-%02u-%c%02u.wav",path_directory,p+1,'A'+pad/16,pad%16+1);}}
 for(unsigned i=0;i<3;++i){rec.group[i]=0;while(rec.group[i]<count&&pads[rec.group[i]]!=c->row[i].pad)++rec.group[i];}
 rec.written.store(0);rec.read.store(0);rec.frames.store(0);rec.musical_duration=0;rec.tick.store(-1);rec.end_tick.store(-1);rec.stop.store(0);rec.cancel.store(0);rec.failure.store(0);block_reason.store(0);rec.state.store(SAMPLE_RECORD_PREPARING,std::memory_order_release);
 try{rec.worker=std::thread(writer,context);}catch(...){rec.state.store(SAMPLE_RECORD_ERROR);rec.failure.store(FILE_ERROR);sample_record_release(0);return 0;}return 1;
}
extern "C" void sample_record_stop(){rec.stop.store(1,std::memory_order_release);if(rec.config.loop_count){unsigned state=rec.state.load();while(state==SAMPLE_RECORD_WAITING||state==SAMPLE_RECORD_RUNNING||state==SAMPLE_RECORD_PREPARING){if(rec.state.compare_exchange_strong(state,SAMPLE_RECORD_FINISHING,std::memory_order_acq_rel))break;}}}
extern "C" void sample_record_cancel(){rec.cancel.store(1,std::memory_order_release);}
extern "C" unsigned sample_record_state(){return rec.state.load(std::memory_order_acquire);}
extern "C" uint64_t sample_record_frames(){return rec.frames.load(std::memory_order_acquire);}
extern "C" int64_t sample_record_start_tick(){return rec.tick.load(std::memory_order_acquire);}
extern "C" int64_t sample_record_end_tick(){return rec.end_tick.load(std::memory_order_acquire);}
extern "C" void sample_record_peaks(unsigned group,float out[2]){if(!out)return;for(unsigned ch=0;ch<2;++ch){uint32_t bits=group<3?rec.peaks[group][ch].load(std::memory_order_relaxed):0;std::memcpy(out+ch,&bits,4);}}
extern "C" const char*sample_record_error(){static const char*errors[]={"","Recording file error","Recording buffer overflow","Input sample rate changed","No audio recorded","Mixer audio block failed"};unsigned e=rec.failure.load();
 if(e==BLOCK_ERROR){static const char*why[]={"Mixer audio block failed","Mixer audio block size changed","Mixer audio bus failed","Song position unavailable","Tempo differs from the loop"};unsigned w=block_reason.load();return w<5?why[w]:why[0];}
 return e<6?errors[e]:"Recording failed";}
extern "C" const char*sample_record_file(unsigned group){return group<rec.count?rec.paths[group]:"";}
extern "C" void sample_record_release(int keep){
 unsigned state=rec.state.load(std::memory_order_acquire);if(state!=SAMPLE_RECORD_IDLE&&state!=SAMPLE_RECORD_READY&&state!=SAMPLE_RECORD_ERROR)return;
 rec.state.store(SAMPLE_RECORD_IDLE,std::memory_order_release);if(rec.worker.joinable())rec.worker.join();while(rec.users.load(std::memory_order_acquire))usleep(1000);
 if(!keep&&rec.directory[0]){for(unsigned g=0;g<rec.count;++g)if(rec.paths[g][0])unlink(rec.paths[g]);for(unsigned p=0;p<rec.config.loop_count;++p)for(unsigned g=0;g<rec.count;++g)unlink(rec.loop_paths[p][g]);rmdir(rec.directory);}
 bool had_ring=rec.ring!=nullptr;std::free(rec.ring);rec.ring=nullptr;rec.directory[0]=0;for(auto&path:rec.paths)path[0]=0;rec.count=0;
 if(had_ring)record_memory_trace("ring-released",context,keep!=0);
}
extern "C" int sample_record_loop_take(sample_record_segment*out){
 if(!out||!rec.config.loop_count||!rec.count)return 0;
 unsigned p=rec.loop_acknowledged.load(std::memory_order_acquire);
 if(p>=rec.loop_ready.load(std::memory_order_acquire))return 0;
 *out={};out->pass=p;out->count=rec.count;out->ticks=rec.loop_lengths[p].load(std::memory_order_acquire);
 out->frames=rec.loop_boundaries[p].load(std::memory_order_acquire)-(p?rec.loop_boundaries[p-1].load(std::memory_order_acquire):0);
 for(unsigned g=0;g<rec.count;++g){out->pads[g]=rec.config.loop_pads[p][g];std::memcpy(out->paths[g],rec.loop_paths[p][g],1100);}return 1;
}
extern "C" void sample_record_loop_ack(){unsigned p=rec.loop_acknowledged.load();if(p<rec.loop_ready.load(std::memory_order_acquire))rec.loop_acknowledged.store(p+1,std::memory_order_release);}
extern "C" unsigned sample_record_loop_pass(){unsigned p=rec.loop_completed.load(std::memory_order_acquire);return p<rec.config.loop_count?p+1:rec.config.loop_count;}
static int context_audio_begin(unsigned frames,unsigned rate){
 if(block_frames||audio_owner.test_and_set(std::memory_order_acquire))return 0;
 rec.users.fetch_add(1,std::memory_order_acq_rel);unsigned state=rec.state.load(std::memory_order_acquire);
 if((state!=SAMPLE_RECORD_WAITING&&state!=SAMPLE_RECORD_RUNNING)||rec.stop.load()||(rec.config.loop_count&&rec.loop_done.load())||rec.cancel.load()){rec.users.fetch_sub(1,std::memory_order_release);audio_owner.clear(std::memory_order_release);return 0;}
 if(!frames||frames>max_block||rate!=rec.config.rate){if(rate!=rec.config.rate)rec.failure.store(RATE_CHANGED);else block_fail(1);rec.users.fetch_sub(1,std::memory_order_release);audio_owner.clear(std::memory_order_release);return 0;}
 blocks[context].own=false;block_bpm=0;block_frames=frames;block_destination=nullptr;for(unsigned g=0;g<rec.count;++g){seen_tracks[g]=0;for(unsigned ch=0;ch<2;++ch)std::memset(rec.mix[g][ch],0,frames*sizeof(float));}return 1;
}
static void context_audio_bind(const void*destination){if(block_frames&&!block_destination)block_destination=destination;}
static int context_audio_matches(const void*destination){return block_frames&&block_destination==destination;}
static void context_audio_source(unsigned source,unsigned tap,const float*l,const float*r,float gl,float gr){
 if(!block_frames||tap!=rec.config.tap||tap==SAMPLE_RECORD_TRACK_FX||
    (source==0&&rec.config.synth_id))return;
 for(unsigned i=0;i<3;++i)if(rec.config.row[i].enabled&&rec.config.row[i].source==source)add(rec.group[i],l,r,gl,gr);
}
static void context_audio_track(unsigned output,const float*l,const float*r){
 if(!block_frames||rec.config.tap!=SAMPLE_RECORD_TRACK_FX||output>8)return;
 for(unsigned i=0;i<3;++i)if(rec.config.row[i].enabled&&rec.config.row[i].output==output){unsigned g=rec.group[i];if(!(seen_tracks[g]&(1u<<output))){add(g,l,r,1,1);seen_tracks[g]|=1u<<output;}}
}
static void context_audio_timing(double bpm,double ppq){if(block_frames&&std::isfinite(bpm)&&bpm>=20&&bpm<=999&&std::isfinite(ppq)&&ppq>=0&&ppq<1e8){block_bpm=bpm;block_ppq=ppq;}}
static void context_audio_commit(int good,int playing,int64_t tick){
 if(!block_frames)return;
 for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch){float peak=0;for(unsigned n=0;n<block_frames;++n)peak=std::max(peak,std::fabs(finite(rec.mix[g][ch][n])));uint32_t bits;std::memcpy(&bits,&peak,4);rec.peaks[g][ch].store(bits,std::memory_order_relaxed);}
 if(rec.config.to_arrange&&blocks[context].own){timeline_audio_commit(good);block_frames=0;block_destination=nullptr;rec.users.fetch_sub(1,std::memory_order_release);audio_owner.clear(std::memory_order_release);return;}
 const bool signal_start=rec.config.to_seq&&!rec.config.to_arrange&&rec.config.threshold>0;
 const bool requires_play=rec.config.to_seq&&!signal_start;
 if(rec.config.to_seq&&tick<0)playing=0;
 /* 4 Dec 2026: before Play (Arrange preparing, count-in) a block is not written, so a missing
  * song position there is not an error; only blocks that become audio need it. */
 bool writes=!requires_play||(playing&&tick>=0);
 if(!good&&writes)block_fail(2);
 else if(rec.config.to_arrange&&!block_bpm&&writes&&!rec.config.loop_count)block_fail(3);
 if(rec.config.loop_count){loop_audio_commit(good,playing);block_frames=0;block_destination=nullptr;rec.users.fetch_sub(1,std::memory_order_release);audio_owner.clear(std::memory_order_release);return;}
 bool waiting=rec.state.load()==SAMPLE_RECORD_WAITING;
 if(playing&&tick>=0&&tick>=rec.end_tick.load(std::memory_order_relaxed))rec.end_tick.store(tick,std::memory_order_release);
 if(rec.config.to_seq&&!playing&&!waiting&&(!signal_start||rec.started_playing))rec.stop.store(1);
 uint64_t write=rec.written.load(std::memory_order_relaxed),read=rec.read.load(std::memory_order_acquire);
 if(good&&!rec.failure.load()&&!rec.stop.load()&&!rec.cancel.load()&&(!requires_play||playing))for(unsigned n=0;n<block_frames;++n){
  if(waiting){float peak=0;for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch)peak=std::max(peak,std::fabs(finite(rec.mix[g][ch][n])));if(rec.config.threshold>0&&peak<rec.config.threshold)continue;waiting=false;rec.tick.store(rec.config.to_arrange?(int64_t)std::llround((rec.config.arrange_punch?(double)tick:block_ppq*960)+n*block_bpm*16/rec.config.rate):(signal_start&&tick<0?0:tick),std::memory_order_release);rec.started_playing=playing!=0;rec.state.store(SAMPLE_RECORD_RUNNING,std::memory_order_release);}
  if(write-read>=ring_size){rec.failure.store(OVERFLOW);break;}
  for(unsigned g=0;g<rec.count;++g)for(unsigned ch=0;ch<2;++ch)rec.ring[((write&(ring_size-1))*3+g)*2+ch]=finite(rec.mix[g][ch][n]);
  if(rec.config.to_arrange)rec.musical_duration+=block_bpm*16/rec.config.rate;
  if(++write>=rec.config.limit){rec.stop.store(1);break;}
 }
 if(rec.config.to_arrange&&write)rec.end_tick.store(rec.tick.load(std::memory_order_relaxed)+(int64_t)std::llround(rec.musical_duration),std::memory_order_release);
 rec.frames.store(write,std::memory_order_release);rec.written.store(write,std::memory_order_release);block_frames=0;block_destination=nullptr;rec.users.fetch_sub(1,std::memory_order_release);audio_owner.clear(std::memory_order_release);
}

extern "C" unsigned sample_record_context(unsigned index){unsigned prior=context;if(index<4)context=index;return prior;}
extern "C" int sample_record_audio_begin(unsigned frames,unsigned rate){
 if(audio_mask)return 0;
 unsigned prior=context;unsigned mask=0;
 for(context=0;context<4;++context)if(context_audio_begin(frames,rate))mask|=1u<<context;
 context=prior;audio_mask=mask;return mask!=0;
}
extern "C" void sample_record_audio_bind(const void*destination){unsigned prior=context;for(context=0;context<4;++context)if(audio_mask&(1u<<context))context_audio_bind(destination);context=prior;}
extern "C" int sample_record_audio_matches(const void*destination){unsigned prior=context;int matched=0;for(context=0;context<4;++context)if((audio_mask&(1u<<context))&&context_audio_matches(destination))matched=1;context=prior;return matched;}
extern "C" void sample_record_audio_source(unsigned source,unsigned tap,const float*l,const float*r,float gl,float gr){unsigned prior=context;for(context=0;context<4;++context)if(audio_mask&(1u<<context))context_audio_source(source,tap,l,r,gl,gr);context=prior;}
extern "C" unsigned sample_record_audio_synth_taps(uint64_t epoch,uint64_t id){
 if(!audio_mask||!id)return 0;
 unsigned prior=context,taps=0;
 for(context=0;context<4;++context)if((audio_mask&(1u<<context))&&block_frames&&id&&
    rec.config.synth_id==id&&rec.config.synth_epoch==epoch)taps|=1u<<rec.config.tap;
 context=prior;return taps;
}
extern "C" void sample_record_audio_synth(uint64_t epoch,uint64_t id,unsigned tap,const float*l,const float*r){
 unsigned prior=context;
 for(context=0;context<4;++context)if((audio_mask&(1u<<context))&&block_frames&&id&&
    rec.config.synth_id==id&&rec.config.synth_epoch==epoch&&rec.config.tap==tap)
     for(unsigned i=0;i<3;++i)if(rec.config.row[i].enabled&&rec.config.row[i].source==0)add(rec.group[i],l,r,1,1);
 context=prior;
}
extern "C" void sample_record_audio_track(unsigned output,const float*l,const float*r){unsigned prior=context;for(context=0;context<4;++context)if(audio_mask&(1u<<context))context_audio_track(output,l,r);context=prior;}
extern "C" void sample_record_audio_timing(double bpm,double ppq){unsigned prior=context;for(context=0;context<4;++context)if(audio_mask&(1u<<context))context_audio_timing(bpm,ppq);context=prior;}
extern "C" void sample_record_audio_timeline(const am_arrange_capture_span*s){if(!s)return;unsigned prior=context;for(context=0;context<4;++context)if((audio_mask&(1u<<context))&&rec.config.to_arrange){blocks[context].timeline=*s;blocks[context].own=true;}context=prior;}
extern "C" void sample_record_audio_commit(int good,int playing,int64_t tick){unsigned prior=context,mask=audio_mask;for(context=0;context<4;++context)if(mask&(1u<<context))context_audio_commit(good,playing,tick);context=prior;audio_mask=0;}
