#include "src/arrange_audio_player.h"
#include "src/mixer_buses.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>
#include <chrono>
#include <string>
static uint64_t current_epoch=1;
static bool natural_enabled=false;
extern "C" int am_arrange_tempo_elapsed(double from,double to,double*out){if(!natural_enabled)return 0;*out=(to-from)/44100.;return 1;}
extern "C" uint64_t pt_epoch(void){return current_epoch;}
static void le(std::ofstream&f,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)f.put((char)(v>>(i*8)));}
static void wav(const std::string&file,int sign=1){std::ofstream f(file,std::ios::binary);f.write("RIFF",4);le(f,52,4);f.write("WAVEfmt ",8);le(f,16,4);le(f,1,2);le(f,1,2);le(f,44100,4);le(f,88200,4);le(f,2,2);le(f,16,2);f.write("data",4);le(f,16,4);for(int i=0;i<8;++i)le(f,(unsigned)(sign*i*4096)&65535,2);}
static void stereo24(const std::string&file){std::ofstream f(file,std::ios::binary);f.write("RIFF",4);le(f,84,4);f.write("WAVEfmt ",8);le(f,16,4);le(f,1,2);le(f,2,2);le(f,44100,4);le(f,264600,4);le(f,6,2);le(f,24,2);f.write("data",4);le(f,48,4);for(int i=0;i<8;++i){le(f,i*1048576,3);le(f,(unsigned)(-i*524288)&0xffffff,3);}}
static int prepare(arrange_audio_window*w,const char assets[][128],unsigned count,const char*dir,uint64_t epoch,uint64_t receipt){int result;for(unsigned i=0;i<1000;++i){result=arrange_audio_player_prepare(w,assets,count,dir,epoch,receipt,8,1);if(result){if(result==1){assert(arrange_audio_player_commit(epoch,receipt));current_epoch=epoch;}return result;}std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(false);return -1;}
struct Output {float l[16]{},r[16]{};unsigned calls=0;};
static int emit(void*p,unsigned pad,unsigned out,const float*l,const float*r,unsigned n){assert(pad==5&&out==255&&n<=16);auto&o=*(Output*)p;++o.calls;for(unsigned i=0;i<n;++i){o.l[i]+=l[i];o.r[i]+=r[i];}return 1;}
static int bus_emit(void*p,unsigned pad,unsigned out,const float*l,const float*r,unsigned n){(void)n;(void)out;return mixer_buses_accumulate((mixer_buses*)p,pad,l,r,2,0)==MIXER_BUS_OK;}
static void routing(){mixer_project project;mixer_defaults(&project);assert(mixer_set_output(&project,5,2)==MIXER_OK);project.track[1].mix.level_db=-6.0206f;
 for(unsigned mute=0;mute<2;++mute){project.track[1].mix.mute=mute;mixer_bus_result error;auto*b=mixer_buses_prepare(&project,0,44100,16,nullptr,&error);assert(b&&error==MIXER_BUS_OK);
  assert(mixer_buses_begin(b,2)==MIXER_BUS_OK);assert(arrange_audio_player_render(3,1,2,bus_emit,b)==1);assert(mixer_buses_finish(b,nullptr,0)==MIXER_BUS_OK);mixer_pcm_view view;assert(mixer_buses_view(b,MIXER_METER_MASTER,&view));assert(std::fabs(view.channel[0][0]-(mute?0:-.25f))<.00001f);mixer_buses_destroy(b);}
}
static Output render(double tick,unsigned n){Output o;assert(arrange_audio_player_render(tick,1,n,emit,&o)>=0);return o;}
int main(int argc,char**argv){assert(argc==2);std::string file=std::string(argv[1])+"/take.wav";wav(file);char assets[1][128]={"take.wav"};arrange_audio_window w{};w.clip=1;w.frames=8;w.first=2;w.end=6;w.start=1;w.length=4;w.source=w.pad=5;
 assert(prepare(&w,assets,1,argv[1],1,1)==1);arrange_audio_player_collect(1,1);arrange_audio_player_enable(1);auto o=render(0,8);assert(o.calls==1);for(unsigned i=0;i<8;++i){float expect=i>=1&&i<5?float(i+1)/8:0;assert(o.l[i]==expect&&o.r[i]==expect);}

 arrange_audio_player_export(1);Output live_export=render(1,4);assert(!live_export.calls);
 Output offline_export;assert(arrange_audio_player_render_offline_at(1,1,4,44100,0,emit,&offline_export)==1);
 assert(offline_export.calls&&offline_export.l[0]==.25f&&offline_export.l[3]==.625f);
 /* Nested callback must not overwrite the outer renderer's shared scratch. */
 auto nested=[](void*,unsigned,unsigned,const float*,const float*,unsigned)->int{
   Output inner;assert(arrange_audio_player_render_offline_at(1,1,4,44100,0,emit,&inner)==-1);return 1;};
 assert(arrange_audio_player_render_offline_at(1,1,4,44100,0,nested,nullptr)==1);
 arrange_audio_player_export(0);assert(render(1,4).calls);
 puts("PASS export PCM: live callbacks silent, offline WAV samples exact, nested render refused, live restored");
 natural_enabled=true;Output natural_a,natural_b,natural_same,natural_seek;
 assert(arrange_audio_player_render_at(1,.5,2,44100,100,emit,&natural_a)==1&&natural_a.l[0]==.25f&&natural_a.l[1]==.375f);
 assert(arrange_audio_player_render_at(2,1,2,44100,102,emit,&natural_b)==1&&natural_b.l[0]==.5f&&natural_b.l[1]==.625f);
 assert(arrange_audio_player_render_at(2,1,2,44100,102,emit,&natural_same)==1&&natural_same.l[0]==natural_b.l[0]&&natural_same.l[1]==natural_b.l[1]);
 assert(arrange_audio_player_render_at(1,.5,2,48000,999,emit,&natural_seek)==1&&natural_seek.l[0]==.25f&&std::fabs(natural_seek.l[1]-(.25f+44100.f/48000/8))<1e-6);
 natural_enabled=false;
 puts("PASS natural WAV sample clock: changing musical tick speed keeps source samples at native rate, repeated host frame is idempotent, seek and 44.1/48 kHz conversion preserve pitch");
 o=render(3,2);assert(o.l[0]==.5f&&o.l[1]==.625f);o=render(7,3);assert(o.l[0]==0&&o.l[1]==0&&o.l[2]==.25f); // loop across a block
 // Live mute is an empty graph: a long clip ends at the next publication, without a new On or transport restart.
 assert(prepare(nullptr,nullptr,0,argv[1],1,2)==1);o=render(3,2);assert(!o.calls&&o.l[0]==0);
 w.start=3;assert(prepare(&w,assets,1,argv[1],1,3)==1);o=render(2,4);assert(o.l[0]==0&&o.l[1]==.25f&&o.l[3]==.5f);
 // Same Store receipt, different seek/window: do not reuse the previous graph.
 w.first=4;w.end=8;assert(prepare(&w,assets,1,argv[1],1,3)==1);o=render(3,2);assert(o.l[0]==.5f&&o.l[1]==.625f);
 char bad[1][128]={"missing.wav"};std::remove((std::string(argv[1])+"/missing.wav").c_str());
 assert(prepare(&w,bad,1,argv[1],1,4)==1);o=render(3,2);assert(!o.calls); // all missing is a valid silent song
 assert(prepare(&w,assets,1,argv[1],1,4)==1);o=render(3,2);assert(o.l[0]==.5f);
 assert(std::remove(file.c_str())==0);assert(prepare(&w,assets,1,argv[1],1,4)==1);o=render(3,2);assert(!o.calls);
 wav(file);assert(prepare(&w,assets,1,argv[1],1,4)==1);o=render(3,2);assert(o.l[0]==.5f); // restored file, same epoch/receipt
 arrange_audio_window mixed[2]={w,w};mixed[0].track=mixed[1].track=9;mixed[1].clip=2;mixed[1].start=2;
 char mixed_assets[2][128]={"take.wav","missing.wav"};assert(prepare(mixed,mixed_assets,2,argv[1],1,40)==1);o=render(3,2);assert(o.calls==1&&o.l[0]==.5f); // no phantom crossfade
 char invalid[1][128]={"../take.wav"};assert(prepare(&w,invalid,1,argv[1],1,41)==-1);o=render(3,2);assert(o.l[0]==.5f);
 std::string corrupt=std::string(argv[1])+"/corrupt.wav";{std::ofstream f(corrupt);f<<"broken";}
 char corrupt_asset[1][128]={"corrupt.wav"};assert(prepare(&w,corrupt_asset,1,argv[1],1,42)==-1);o=render(3,2);assert(o.l[0]==.5f); // real failures preserve previous graph
 // Same asset name in a new project must load new PCM.
 wav(file,-1);assert(prepare(&w,assets,1,argv[1],2,5)==1);o=render(3,2);assert(o.l[0]==-.5f);
 routing();
 // Actual recorder format: signed stereo 24-bit; preparation must not change playback before commit.
 stereo24(file);int ready=0;for(unsigned i=0;i<1000&&!ready;++i){ready=arrange_audio_player_prepare(&w,assets,1,argv[1],3,6,8,1);assert(ready>=0);if(!ready)std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 assert(ready==1);o=render(3,2);assert(o.l[0]==-.5f);assert(arrange_audio_player_commit(3,6));current_epoch=3;o=render(3,2);assert(o.l[0]==.5f&&o.r[0]==-.25f);
 // Two overlapping regions of the same take add independently through the same source route.
 arrange_audio_window regions[2]={w,w};regions[0].first=regions[1].first=2;regions[0].end=regions[1].end=6;regions[0].start=1;regions[1].start=3;
 char names[2][128]={"take.wav","take.wav"};assert(prepare(regions,names,2,argv[1],3,7)==1);o=render(3,2);assert(o.calls==2&&o.l[0]==.75f&&o.r[0]==-.375f);
 int ready_no_loop=0;for(unsigned i=0;i<1000&&!ready_no_loop;++i){ready_no_loop=arrange_audio_player_prepare(regions,names,2,argv[1],3,8,8,0);assert(ready_no_loop>=0);if(!ready_no_loop)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(ready_no_loop==1&&arrange_audio_player_commit(3,8));o=render(7,3);assert(!o.calls);
 current_epoch=99;o=render(3,2);assert(!o.calls);current_epoch=3;
 arrange_audio_player_enable(0);o=render(3,2);assert(!o.calls);arrange_audio_player_collect(current_epoch,0);arrange_audio_player_enable(1);o=render(3,2);assert(!o.calls);
 assert(arrange_audio_player_render(0,1,8193,emit,nullptr)==0);assert(arrange_audio_player_render(NAN,1,8,emit,nullptr)==0);
 // Row mix (4 Dec 2026): Level/Pan of the row, ramped from the previous gain; Out of the row; unknown rows keep the pad route.
 {struct Routed{unsigned out=999,calls=0;float l[2]{},r[2]{};}rt;
  arrange_audio_emit routed=[](void*p,unsigned pad,unsigned out,const float*l,const float*r,unsigned n)->int{(void)pad;auto&o=*(Routed*)p;o.out=out;++o.calls;for(unsigned i=0;i<n&&i<2;++i){o.l[i]=l[i];o.r[i]=r[i];}return 1;};
  arrange_audio_window row=w;row.track=7;char one[1][128]={"take.wav"};assert(prepare(&row,one,1,argv[1],3,9)==1);
  arrange_audio_player_mix_begin();arrange_audio_player_mix(0,7,3,-6.0206f,0);arrange_audio_player_mix_end(1);
  assert(arrange_audio_player_render(3,1,2,routed,&rt)==1&&rt.calls==1&&rt.out==3&&std::fabs(rt.l[0]-.25f)<1e-4f&&std::fabs(rt.r[0]+.125f)<1e-4f);
  arrange_audio_player_mix_begin();arrange_audio_player_mix(0,7,0,-6.0206f,1);arrange_audio_player_mix_end(1);
  assert(arrange_audio_player_render(3,1,2,routed,&rt)==1&&rt.out==0&&std::fabs(rt.l[0]-.125f)<1e-4f&&std::fabs(rt.l[1])<1e-6f&&std::fabs(rt.r[0]+.125f)<1e-4f);
  arrange_audio_player_mix_begin();arrange_audio_player_mix(0,8,1,-100,0);arrange_audio_player_mix_end(1);
  assert(arrange_audio_player_render(3,1,2,routed,&rt)==1&&rt.out==255&&std::fabs(rt.l[1]-.625f)<1e-4f);} /* ramps back to unity */
 // Overlapping audio blocks on one row (4 Dec 2026): equal-power crossfade across the overlap only.
 {struct Calls{unsigned n=0;float l[2][6]{};}cl;
  arrange_audio_emit grab=[](void*p,unsigned,unsigned,const float*l,const float*,unsigned n)->int{auto&o=*(Calls*)p;if(o.n<2){for(unsigned i=0;i<n&&i<6;++i)o.l[o.n][i]=l[i];}++o.n;return 1;};
  arrange_audio_window ov[2]={w,w};for(auto&x:ov){x.frames=8;x.first=0;x.end=4;x.length=4;x.track=9;}ov[0].clip=21;ov[0].start=0;ov[1].clip=22;ov[1].start=2;
  char two[2][128]={"take.wav","take.wav"};assert(prepare(ov,two,2,argv[1],3,10)==1);
  assert(arrange_audio_player_render(0,1,6,grab,&cl)==1&&cl.n==2);
  assert(std::fabs(cl.l[0][1]-.125f)<1e-5f&&std::fabs(cl.l[0][2]-.25f)<1e-5f&&std::fabs(cl.l[0][3]-.375f*0.70710678f)<1e-4f);
  assert(std::fabs(cl.l[1][2])<1e-6f&&std::fabs(cl.l[1][3]-.125f*0.70710678f)<1e-4f&&std::fabs(cl.l[1][4]-.25f)<1e-5f&&std::fabs(cl.l[1][5]-.375f)<1e-5f);}
 // The same row can contain blocks with different preserved mixes.
 {struct PerBlock{unsigned count=0,out[2]{};float sample[2]{};}o;
  arrange_audio_emit capture=[](void*p,unsigned,unsigned out,const float*l,const float*,unsigned n)->int{auto&v=*(PerBlock*)p;assert(v.count<2&&n==4);v.out[v.count]=out;v.sample[v.count]=l[v.count?2:0];++v.count;return 1;};
  arrange_audio_window clips[2]={w,w};clips[0].track=clips[1].track=9;clips[0].clip=clips[0].mix=101;clips[1].clip=clips[1].mix=102;clips[0].start=1;clips[0].length=2;clips[0].first=2;clips[0].end=4;clips[1].start=3;clips[1].length=2;clips[1].first=4;clips[1].end=6;
  char assets[2][128]={"take.wav","take.wav"};assert(prepare(clips,assets,2,argv[1],3,11)==1);
  arrange_audio_player_mix_begin();arrange_audio_player_mix(0,101,2,-6.0206f,0);arrange_audio_player_mix(1,102,6,0,0);arrange_audio_player_mix_end(2);
  assert(arrange_audio_player_render(1,1,4,capture,&o)==1&&o.count==2&&o.out[0]==2&&o.out[1]==6&&std::fabs(o.sample[0]-.125f)<1e-5f&&std::fabs(o.sample[1]-.5f)<1e-5f);
 }
 // Hardware loopfix2 report: all sound fades while transport still advances.
 // Exercise the real PCM player across the same long/fractional windows and
 // an initial Continue offset. Every emitted frame must remain non-silent.
 arrange_audio_player_mix_begin();arrange_audio_player_mix_end(0);
 for(unsigned n=0;n<4;++n){int64_t span=(int64_t[]){4800,8640,13440,13441}[n];
  arrange_audio_window clip=w;clip.track=clip.mix=0;clip.start=0;clip.length=span;clip.first=2;clip.end=6;
  int ready=0;for(unsigned i=0;i<1000&&!ready;++i){ready=arrange_audio_player_prepare(&clip,assets,1,argv[1],3,100+n,span,1);assert(ready>=0);if(!ready)std::this_thread::sleep_for(std::chrono::milliseconds(1));}
  assert(ready==1&&arrange_audio_player_commit(3,100+n));
  int64_t first=span>8640?8640:span/2;
  for(int64_t at=first;at<64*span;at+=16){auto samples=render(double(at),16);assert(samples.calls==1);
   for(unsigned j=0;j<16;++j)assert(samples.l[j]>=.25f&&samples.l[j]<.75f&&samples.r[j]<0);
  }
 }
 puts("PASS PCM long Loop/Continue: every rendered frame through 64 laps of 5/9/14-beat and fractional windows stays audible; renderer tested independently of native host callback availability");
 puts("PASS Arrange PCM: exact trim/seek, mono and signed stereo24, commit boundary, overlapping regions, block-boundary loop, live mute/move/window changes, failure preserves old graph, project epoch reload, stop, real mixer output/level/mute, bounded callback; no Extract or pad APIs linked");
}
