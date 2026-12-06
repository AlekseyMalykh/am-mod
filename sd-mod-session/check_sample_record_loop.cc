#include "src/sample_record.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
#include <chrono>
#include <vector>
#include <atomic>
#include <cerrno>
#include <unistd.h>
static thread_local bool realtime;
static std::atomic<bool> fail_sync;
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int fd,const void*p,size_t n){assert(!realtime);return __real_write(fd,p,n);}
extern "C" int __wrap_fsync(int fd){assert(!realtime);if(fail_sync.load()){errno=EIO;return -1;}return __real_fsync(fd);}
static void wait(unsigned state){for(unsigned n=0;n<2000;++n){if(sample_record_state()==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}fprintf(stderr,"state=%u wanted=%u error=%s\n",sample_record_state(),state,sample_record_error());assert(false);}
static sample_record_config config(){sample_record_config c{};c.rate=48000;c.to_seq=c.to_arrange=1;c.tap=SAMPLE_RECORD_SOURCE_FX;c.loop_count=3;c.loop_ticks=960;c.loop_bpm=120;c.row[1]={1,2,1,32};c.row[2]={1,3,2,32};for(unsigned p=0;p<3;++p)c.loop_pads[p][0]=32+p;return c;}
static void feed(unsigned first,unsigned count,double offset=0,double bpm=120){
 float l[500],r[500],pads[500];for(unsigned n=0;n<500;++n){l[n]=.25f;r[n]=.1f;pads[n]=.9f;}
 for(unsigned at=first;at<first+count;at+=500){realtime=true;int active=sample_record_audio_begin(500,48000);if(active){sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,l,l,1,1);sample_record_audio_source(3,SAMPLE_RECORD_SOURCE_FX,r,r,1,1);sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,pads,pads,1,1);sample_record_audio_timing(bpm,offset+at*120./(60*48000.));sample_record_audio_commit(1,1,(int64_t)(at*.04));}realtime=false;std::this_thread::sleep_for(std::chrono::microseconds(100));}
}
static sample_record_segment segment(unsigned pass,unsigned frames=24000,int64_t ticks=960){sample_record_segment s{};for(unsigned n=0;n<2000;++n){if(sample_record_loop_take(&s)){assert(s.pass==pass&&s.frames==frames&&s.ticks==ticks&&s.count==1&&s.pads[0]==32+pass);return s;}std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(false);return s;}
static void inspect(const sample_record_segment&s){FILE*f=fopen(s.paths[0],"rb");assert(f);fseek(f,0,SEEK_END);assert(ftell(f)==44+long(s.frames)*6);rewind(f);unsigned char h[44];assert(fread(h,1,44,f)==44&&!memcmp(h,"RIFF",4)&&h[34]==24);for(unsigned n=0;n<s.frames*2;++n){unsigned char b[3];assert(fread(b,1,3,f)==3);int bits=b[0]|b[1]<<8|b[2]<<16;if(bits&0x800000)bits-=0x1000000;assert(fabs(bits/8388607.f-.35f)<1e-6);}fclose(f);}
int main(int argc,char**argv){assert(argc==2);auto c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);
 feed(0,24000);auto first=segment(0);inspect(first);assert(sample_record_state()==SAMPLE_RECORD_RUNNING);sample_record_loop_ack();
 feed(24000,12000);sample_record_stop();assert(!sample_record_audio_begin(500,48000));wait(SAMPLE_RECORD_READY);
 sample_record_stop();assert(sample_record_state()==SAMPLE_RECORD_READY);auto second=segment(1,12000,480);inspect(second);sample_record_loop_ack();sample_record_segment missing{};assert(!sample_record_loop_take(&missing)&&sample_record_frames()==36000);sample_record_release(0);assert(access(first.paths[0],F_OK)&&access(second.paths[0],F_OK));
 c=config();c.loop_count=1;c.loop_wait_wrap=1;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,12000,.5);assert(!sample_record_frames());feed(12000,24000,.5);wait(SAMPLE_RECORD_READY);inspect(segment(0));sample_record_loop_ack();sample_record_release(0);
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,24000);first=segment(0);sample_record_loop_ack();feed(24000,500,0,130);wait(SAMPLE_RECORD_ERROR);assert(!sample_record_loop_take(&missing));inspect(first);sample_record_release(0);
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);fail_sync.store(true);feed(0,24000);wait(SAMPLE_RECORD_ERROR);assert(!sample_record_loop_take(&missing));fail_sync.store(false);sample_record_release(0);
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,12000);realtime=true;assert(sample_record_audio_begin(500,48000));sample_record_audio_timing(120,.5);sample_record_audio_commit(1,0,480);realtime=false;wait(SAMPLE_RECORD_READY);assert(!sample_record_loop_take(&missing));sample_record_release(0);
 /* Rows 3 device log: loop take armed, Arrange still preparing: blocks without position or with another tempo before Play are ignored. */
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);for(unsigned k=0;k<4;++k){realtime=true;assert(sample_record_audio_begin(500,48000));if(k&1)sample_record_audio_timing(130,0);sample_record_audio_commit(1,0,-1);realtime=false;}assert(sample_record_state()==SAMPLE_RECORD_WAITING&&!*sample_record_error()&&!sample_record_frames());feed(0,24000);inspect(segment(0));sample_record_loop_ack();sample_record_stop();wait(SAMPLE_RECORD_READY);sample_record_release(0);
 /* Rows 3a device log: armed with another tempo (selected sequence) than Arrange plays: the playhead tempo wins. */
 c=config();c.loop_bpm=150;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,24000);inspect(segment(0));sample_record_loop_ack();sample_record_stop();wait(SAMPLE_RECORD_READY);sample_record_release(0);
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);sample_record_stop();wait(SAMPLE_RECORD_READY);assert(!sample_record_loop_take(&missing)&&!sample_record_frames());sample_record_release(0);
 c=config();assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,12000);assert(sample_record_audio_begin(500,48000));sample_record_stop();std::this_thread::sleep_for(std::chrono::milliseconds(10));assert(sample_record_state()==SAMPLE_RECORD_FINISHING&&!sample_record_loop_take(&missing));sample_record_audio_timing(120,.5);sample_record_audio_commit(1,1,480);wait(SAMPLE_RECORD_READY);inspect(segment(0,12000,480));sample_record_loop_ack();sample_record_release(0);
 c=config();c.loop_count=1;assert(sample_record_begin(argv[1],&c));wait(SAMPLE_RECORD_WAITING);feed(0,30000);wait(SAMPLE_RECORD_READY);assert(sample_record_frames()==24000);inspect(segment(0));sample_record_loop_ack();assert(!sample_record_loop_take(&missing));sample_record_release(0);
 puts("PASS One pass WAV: exact right boundary inside an oversized feed, automatic durable close, no second segment, render owner stays I/O-free");
 c=config();c.loop_pads[1][0]=c.loop_pads[0][0];assert(!sample_record_begin(argv[1],&c));c=config();c.threshold=.1f;assert(!sample_record_begin(argv[1],&c));
 puts("PASS cyclic WAV capture: source-isolated L/R mix, exact contiguous 24000-frame passes, durable first WAV while recording continues, immediate partial Stop without more audio, Stop while WAIT and during in-flight block, wait-wrap punch, tempo locked to the playhead while playing (pre-Play blocks and arm-time tempo ignored), reserved unique pads and zero render-thread I/O");
}
