#define main previous_wav_main
#include "check_arrange_wav_live.cc"
#undef main
#include "src/sample_record.h"
static thread_local bool capture_realtime=false;
static unsigned queued_prepare;
extern "C" unsigned sample_record_native_state(void){return queued_prepare?(unsigned)SAMPLE_RECORD_PREPARING:sample_record_state();}
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int f,const void*p,size_t n){assert(!capture_realtime);return __real_write(f,p,n);}
extern "C" int __wrap_fsync(int f){assert(!capture_realtime);return __real_fsync(f);}
static void capture_wait(unsigned state){for(unsigned n=0;n<3000;++n){if(sample_record_state()==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}fprintf(stderr,"capture state=%u expected=%u: %s\n",sample_record_state(),state,sample_record_error());assert(false);}
static am_arrange_capture_span capture_block(){
 capture_realtime=true;block();am_arrange_capture_span s{};assert(am_arrange_playback_capture_clock(128,44100,&s)==1);
 static float l[128],r[128];for(unsigned n=0;n<128;++n){l[n]=.25f;r[n]=-.125f;}
 if(sample_record_audio_begin(128,44100)){sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_timeline(&s);sample_record_audio_commit(1,0,-1);}
 capture_realtime=false;std::this_thread::sleep_for(std::chrono::microseconds(20));return s;
}
static void capture_inspect(const sample_record_segment&s){FILE*f=fopen(s.paths[0],"rb");assert(f);fseek(f,0,SEEK_END);assert(ftell(f)==44+(long)s.frames*6);rewind(f);unsigned char h[44];assert(fread(h,1,44,f)==44&&h[34]==24);
 for(uint64_t n=0;n<s.frames;++n)for(unsigned ch=0;ch<2;++ch){unsigned char b[3];assert(fread(b,1,3,f)==3);int value=b[0]|b[1]<<8|b[2]<<16;if(value&0x800000)value-=0x1000000;assert(std::fabs(value/8388607.f-(ch?-.125f:.25f))<3e-7);}
 fclose(f);
}
int main(int argc,char**argv){assert(argc==2);wav();check_pad_native_init(argv[1],&image,&program);am_arrange_playback_bind(image);pt_init(0x100000);
 /* The native owner queue has accepted Arm but has not called begin yet.
  * Audio/count-in must wait instead of mistaking raw IDLE for a failed take. */
 setup(true);queued_prepare=1;
 assert(sample_record_state()==SAMPLE_RECORD_IDLE);
 assert(am_arrange_playback_capture_start(480,1440,480,0,120,0,960,4)==1);ready();
 for(unsigned n=0;n<8;++n){block();assert(am_arrange_playback_state()==1&&!am_arrange_playback_fault());}
 sample_record_config prepared{};prepared.rate=44100;prepared.to_seq=prepared.to_arrange=1;prepared.tap=SAMPLE_RECORD_SOURCE_FX;prepared.threshold=0;prepared.row[1]={1,2,1,32};
 assert(sample_record_begin(AM_ARRANGE_AUDIO_DIRECTORY,&prepared));capture_wait(SAMPLE_RECORD_WAITING);queued_prepare=0;
 for(unsigned n=0;n<16&&!sample_record_frames();++n)capture_block();
 assert(sample_record_frames()&&sample_record_start_tick()==0);
 sample_record_stop();capture_wait(SAMPLE_RECORD_READY);sample_record_release(0);drain();
 puts("PASS queued native Arm: raw IDLE before owner preparation does not start/count/abort Arrange; first ready music block is captured at tick zero");
 for(unsigned one=0;one<2;++one){setup(true);sample_record_config c{};c.rate=44100;c.to_seq=c.to_arrange=1;c.tap=SAMPLE_RECORD_SOURCE_FX;c.loop_count=one?1:3;c.loop_ticks=960;c.loop_bpm=222;c.row[1]={1,2,1,32};for(unsigned p=0;p<c.loop_count;++p)c.loop_pads[p][0]=32+p;
  assert(sample_record_begin(AM_ARRANGE_AUDIO_DIRECTORY,&c));assert(am_arrange_playback_capture_start(480,1440,480,1,77,one?0:4,480,4)==1);ready();
  am_arrange_capture_span last{};uint64_t total=0;unsigned counted=0;
  for(unsigned n=0;n<5000;++n){last=capture_block();if(!last.frames){assert(!sample_record_frames());++counted;continue;}total=last.frame+last.frames;
   if(one){if(sample_record_state()==SAMPLE_RECORD_READY)break;}
   else if(am_capture_lap(&last,total)>=2&&total>am_capture_boundary(&last,2)+500)break;
  }
  assert(one||counted>0);if(!one)sample_record_stop();capture_wait(SAMPLE_RECORD_READY);
  unsigned passes=one?1:3;uint64_t prior=0;
  for(unsigned p=0;p<passes;++p){sample_record_segment segment{};assert(sample_record_loop_take(&segment)&&segment.pass==p);uint64_t end=p<2||one?am_capture_boundary(&last,p+1):total;
   assert(segment.frames==end-prior&&segment.ticks==(p<2||one?960:sample_record_end_tick()));capture_inspect(segment);sample_record_loop_ack();prior=end;
  }
  if(one)assert(sample_record_frames()==am_capture_boundary(&last,1));
  uint64_t lap=0;unsigned running=0;assert(am_arrange_playback_clock_lap(nullptr,&running,&lap)>=480&&running&&lap>=1);
  sample_record_release(0);drain();
 }
 puts("PASS live capture: real mixed Pads/Synth/WAV executor -> borrowed own span -> real source WAV writer, PCM pre-roll, immutable Linear curve, exact fractional loop boundaries, durable partial Stop and One pass; native transport never started, no audio-thread file I/O");return 0;
}
