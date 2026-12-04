#include "src/arrange_frame_transport.h"
#include "src/arrange_audio_player.h"
#include "src/sample_record.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>
#include <chrono>
#include <string>
#include <unistd.h>
static uint64_t epoch=42;
extern "C" uint64_t pt_epoch(void){return epoch;}
static thread_local bool audio_owner;
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_fsync(int);
extern "C" ssize_t __wrap_write(int fd,const void*p,size_t n){assert(!audio_owner);return __real_write(fd,p,n);}
extern "C" int __wrap_fsync(int fd){assert(!audio_owner);return __real_fsync(fd);}
static void le(std::ofstream&f,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)f.put((char)(v>>(i*8)));}
static int16_t pcm[48000];
static void wav(const std::string&file){std::ofstream f(file,std::ios::binary);f.write("RIFF",4);le(f,36+96000,4);f.write("WAVEfmt ",8);le(f,16,4);le(f,1,2);le(f,1,2);le(f,48000,4);le(f,96000,4);le(f,2,2);le(f,16,2);f.write("data",4);le(f,96000,4);for(unsigned i=0;i<48000;++i){pcm[i]=(int16_t)std::lround(12000*std::sin(i*6.283185307179586/1297));le(f,(unsigned)pcm[i]&65535,2);}}
struct Output {uint64_t frame;unsigned calls;};
static int emit(void*p,unsigned pad,unsigned out,const float*l,const float*r,unsigned n){assert(pad==5&&out==255);auto&o=*(Output*)p;++o.calls;for(unsigned i=0;i<n;++i){float expected=pcm[(o.frame+i)%48000]/32768.f;assert(std::fabs(l[i]-expected)<2e-5f&&std::fabs(r[i]-expected)<2e-5f);}return 1;}
static void wait(unsigned state){for(unsigned n=0;n<2000;++n){if(sample_record_state()==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}fprintf(stderr,"state %u error %s\n",sample_record_state(),sample_record_error());assert(false);}
static void inspect(const sample_record_segment&s,unsigned pass,unsigned frames,int64_t ticks){assert(s.pass==pass&&s.frames==frames&&s.ticks==ticks&&s.pads[0]==32+pass);FILE*f=fopen(s.paths[0],"rb");assert(f);fseek(f,0,SEEK_END);assert(ftell(f)==44+(long)frames*6);fseek(f,44,SEEK_SET);for(unsigned i=0;i<frames*2;++i){unsigned char bytes[3];assert(fread(bytes,1,3,f)==3);int bits=bytes[0]|bytes[1]<<8|bytes[2]<<16;if(bits&0x800000)bits-=0x1000000;assert(fabs(bits/8388607.f-.2f)<1e-6);}fclose(f);}
static void long_record(const char*directory){
 sample_record_config config{};config.rate=44100;config.to_seq=config.to_arrange=1;config.tap=SAMPLE_RECORD_SOURCE_FX;config.row[1]={1,2,0,32};config.loop_count=2;config.loop_ticks=7680;config.loop_bpm=120;config.loop_pads[0][0]=32;config.loop_pads[1][0]=33;
 assert(sample_record_begin(directory,&config));wait(SAMPLE_RECORD_WAITING);am_arrange_frame_transport clock{};am_arrange_frame_plan plan{epoch,3840,11520,120,44100,1};assert(am_arrange_frame_start(&clock,&plan,3840));float input[257];for(float&v:input)v=.2f;
 for(unsigned at=0;at<176400;){unsigned n=176400-at;if(n>257)n=257;am_arrange_frame_span span{};audio_owner=true;assert(am_arrange_frame_advance(&clock,epoch,44100,n,&span)&&sample_record_audio_begin(n,44100));sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,input,input,1,1);sample_record_audio_timing(span.bpm,span.local/960);sample_record_audio_commit(1,1,(int64_t)std::llround(span.local));audio_owner=false;at+=n;std::this_thread::sleep_for(std::chrono::microseconds(100));}
 sample_record_segment segment{};unsigned ready=0;for(unsigned i=0;i<2000&&!ready;++i){ready=sample_record_loop_take(&segment);if(!ready)std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 assert(ready&&"two-bar 44.1kHz pass must close at frame 176400, without an extra sample");inspect(segment,0,176400,7680);sample_record_loop_ack();sample_record_stop();wait(SAMPLE_RECORD_READY);assert(!sample_record_loop_take(&segment));sample_record_release(0);
 puts("PASS 44.1kHz two-bar recorder boundary: durable full pass at exactly 176400 frames, no extra frame and no empty following pass");
}
int main(int argc,char**argv){assert(argc==2);wav(std::string(argv[1])+"/play.wav");char names[1][128]={"play.wav"};arrange_audio_window window{};window.clip=1;window.frames=window.end=48000;window.length=1920;window.pad=window.source=5;
 int ready=0;for(unsigned n=0;n<2000&&!ready;++n){ready=arrange_audio_player_prepare(&window,names,1,argv[1],epoch,1,1920,1);assert(ready>=0);if(!ready)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(ready==1&&arrange_audio_player_commit(epoch,1));arrange_audio_player_enable(1);
 sample_record_config config{};config.rate=48000;config.to_seq=config.to_arrange=1;config.tap=SAMPLE_RECORD_SOURCE_FX;config.row[1]={1,2,0,32};config.loop_count=3;config.loop_ticks=1920;config.loop_bpm=120;for(unsigned i=0;i<3;++i)config.loop_pads[i][0]=32+i;
 assert(sample_record_begin(argv[1],&config));wait(SAMPLE_RECORD_WAITING);
 am_arrange_frame_transport clock{};am_arrange_frame_plan plan{epoch,3840,5760,120,48000,1};assert(am_arrange_frame_start(&clock,&plan,3840));
 uint64_t at=0;float input[257];for(float&v:input)v=.2f;
 while(at<108000){unsigned n=(unsigned)(108000-at);if(n>257)n=257;am_arrange_frame_span span{};audio_owner=true;
  assert(am_arrange_frame_advance(&clock,epoch,48000,n,&span));assert(span.frames==n&&sample_record_audio_begin(n,48000));Output output{at,0};assert(arrange_audio_player_render(span.local,span.step,n,emit,&output)==1&&output.calls==1);
  sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,input,input,1,1);sample_record_audio_timing(span.bpm,span.local/960);sample_record_audio_commit(1,1,(int64_t)std::llround(span.local));audio_owner=false;at+=n;
  std::this_thread::sleep_for(std::chrono::microseconds(100));
 }
 sample_record_stop();am_arrange_frame_stop(&clock);wait(SAMPLE_RECORD_READY);
 for(unsigned pass=0;pass<3;++pass){sample_record_segment segment{};assert(sample_record_loop_take(&segment));inspect(segment,pass,pass==2?12000:48000,pass==2?480:1920);sample_record_loop_ack();}
 sample_record_segment none{};assert(!sample_record_loop_take(&none));sample_record_release(0);
 am_arrange_frame_span stale{};assert(am_arrange_frame_start(&clock,&plan,3840));assert(!am_arrange_frame_advance(&clock,++epoch,48000,257,&stale));arrange_audio_player_enable(0);arrange_audio_player_collect(epoch,0);
 long_record(argv[1]);
 puts("PASS own frame clock -> real WAV playback and source-isolated loop recorder: two exact full laps plus partial Stop, unique files/pads, stale epoch stops, no native Song/Sequence and no file I/O on audio owner");
}
