#include "src/arrange_playback_live.h"
#include "src/arrange_playback_plan.h"
#include "src/arrange_music_owner.h"
#include "src/arrange_audio_asset.h"
#include "src/arrange_audio_render_file.h"
#include "src/arrange_audio_render_job.h"
#include "src/pattern_tools.h"
#include "src/synth_tracks.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>
#include <chrono>
extern "C" {
void am_arrange_playback_program(std::uintptr_t,void*,unsigned);
void check_pad_native_init(const char*,std::uintptr_t*,void**);
void check_pad_native_tick(void);
unsigned check_pad_native_ons(void),check_pad_native_count(void);
}
static std::uintptr_t image;static void*program;static uint64_t frame;
static unsigned loading;
extern "C" int am_synth_archive_loading(void){return loading!=0;}
static float pcm(unsigned i){return float(int(i%1024)-512)/1024.f;}
static void le(std::ofstream&f,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)f.put(char(v>>(8*i)));}
static void wav(){std::ofstream f(std::string(AM_ARRANGE_AUDIO_DIRECTORY)+"/take.wav",std::ios::binary);unsigned n=88200;f.write("RIFF",4);le(f,36+2*n,4);f.write("WAVEfmt ",8);le(f,16,4);le(f,1,2);le(f,1,2);le(f,44100,4);le(f,88200,4);le(f,2,2);le(f,16,2);f.write("data",4);le(f,2*n,4);for(unsigned i=0;i<n;++i)le(f,unsigned(int(pcm(i)*32768))&65535,2);}
struct Output{float l[128]{},r[128]{};unsigned calls=0;};
static int emit(void*p,unsigned pad,unsigned out,const float*l,const float*r,unsigned n){assert(pad==7&&(out<=8||out==255)&&n<=128);auto&o=*(Output*)p;++o.calls;for(unsigned i=0;i<n;++i){o.l[i]+=l[i];o.r[i]+=r[i];}return 1;}
static int synth_emit(void*,unsigned,const float*,const float*,unsigned){return 1;}
static Output block(unsigned frames=128,bool program_render=true,bool audio_render=true){
 am_arrange_music_block b{};b.frames=frames;b.rate=44100;b.frame=frame;am_arrange_music_owner_before(&b);
 if(program_render)am_arrange_playback_program(image,program,frames);
 Output o;if(audio_render){int result=am_arrange_playback_audio(frames,44100,emit,&o);assert(result>=0);Output duplicate;assert(am_arrange_playback_audio(frames,44100,emit,&duplicate)>=0&&duplicate.calls==0);}
 assert(am_synth_tracks_render(frames,synth_emit,nullptr));check_pad_native_tick();frame+=frames;return o;
}
static void drain(){am_arrange_playback_stop();for(unsigned i=0;i<64&&am_arrange_playback_state();++i)block();assert(!am_arrange_playback_state());am_arrange_playback_collect();assert(!check_pad_native_count());}
static step_event note(){step_event e{};e.type=3;e.data[32]=60;e.data[34]=100;float velocity=.75f;int64_t duration=240;std::memcpy(e.data,&velocity,4);std::memcpy(e.data+24,&duration,8);return e;}
static uint64_t setup(bool mixed=false,const char*asset="take.wav",bool step=false){
 pt_reset();pt_expect_epoch(0);am_synth_tracks_clear();
 if(mixed){int map[128];for(int i=0;i<128;++i)map[i]=i;uint64_t id;auto e=note();assert(pt_arr_add_sequence_copy_tempo(0,0,0,&e,1,2880,"program",map,120,&id));
  assert(pt_arr_add_sequence_copy_tempo(0,0,1,&e,1,2880,"program",map,120,&id));pt_track_instrument synth{};synth.synth=1;for(unsigned i=0;i<36;++i)synth.parameters[i]=am_synth_instance_param_get(0,i);assert(pt_arr_set_clip_instrument(id,&synth,pt_epoch(),pt_serial()));
  pt_track_synth instruments[8];assert(pt_arr_synths(instruments,8)==1);am_track_synth v{};v.id=instruments[0].id;v.carrier=127;std::memcpy(v.parameters,instruments[0].parameters,36);assert(am_synth_tracks_publish("program",pt_epoch(),1,&v,1));
 }
 pt_arr_audio_take take{};take.track=mixed?2:0;take.pad=7;take.sources=2;take.rate=44100;take.frames=88200;take.start=480;take.length=1920;std::strcpy(take.asset,asset);unsigned resolved[3]{};uint64_t id;pt_arrangement a{};assert(pt_arr_info(&a));assert(pt_arr_add_audio(&take,1,pt_epoch(),a.revision,&id,resolved));assert(pt_arr_length(2880));
 am_arrange_tempo_point tempo[]={{0,120,step?AM_TEMPO_STEP:AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));
 block();return id;
}
static void ready(){for(unsigned i=0;i<2000&&am_arrange_playback_state()==4;++i){am_arrange_playback_collect();if(am_arrange_playback_state()==4)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(am_arrange_playback_state()==1);}
static long double seconds(long double tick,bool step){if(tick<=960)return step?tick/1920:-2*std::log(double(1-tick/3840));return (step?.5L:-2*std::log(.75))+(tick-960)/1440;}
static long double ticks(long double sec,bool step){long double boundary=seconds(960,step);return sec<boundary?(step?sec*1920:3840*(1-std::exp(double(-sec/2)))):960+(sec-boundary)*1440;}
static float expected(long double sec,bool step,unsigned first=0){long double tick=ticks(sec,step);if(tick<480-1e-8L||tick>=2400-1e-8L)return 0;long double source=first+(sec-seconds(480,step))*44100;if(source<first||source>=88200)return 0;unsigned a=(unsigned)source;return pcm(a)+(pcm(a+1)-pcm(a))*float(source-a);}
static void exercise(bool loop,long long at,bool step,long long left=960){
 const auto receipt=pt_serial();unsigned before=check_pad_native_ons();assert(am_arrange_playback_start(loop?left:0,loop?1920:0,at,loop,120)==1);ready();
 uint64_t samples=0;long double from=seconds(loop?left:0,step),to=seconds(loop?1920:2880,step),origin=seconds(at,step)-from;
 for(unsigned k=0;k<1700&&am_arrange_playback_state();++k){unsigned n=k&1?37:128;auto o=block(n);
  for(unsigned i=0;i<n;++i){long double elapsed=origin+(long double)(samples+i)/44100;if(loop){elapsed-=std::floor((elapsed+1e-12L)/(to-from))*(to-from);if(elapsed<0)elapsed=0;}long double sec=from+elapsed;float want=(!loop&&sec>=to)?0:expected(sec,step);if(std::fabs(o.l[i]-want)>2e-4f||std::fabs(o.r[i]-want)>2e-4f){std::fprintf(stderr,"PCM mismatch sample=%llu got=%g want=%g sec=%Lg loop=%u step=%u at=%lld\n",(unsigned long long)(samples+i),o.l[i],want,sec,loop,step,at);assert(false);}}
  samples+=n;
 }
 if(loop)assert(am_arrange_playback_state()==2);else assert(!am_arrange_playback_state());
 assert(check_pad_native_ons()==before&&pt_serial()==receipt);drain();
}
static void check_audio_combine(){
 auto first=setup();
 pt_arr_clip clip{};
 assert(pt_arr_clip_by_id(first,&clip)&&pt_arr_track_mix(clip.track,0,0,0));
 uint64_t second=0;
 assert(pt_arr_copy(first,clip.track,960,&second));
 const am_arrange_tempo_point tempo{0,120,AM_TEMPO_STEP};
 const uint64_t epoch=pt_epoch();
 assert(pt_arr_tempo_set(&tempo,1,epoch,pt_serial()));
 const uint64_t ids[]={first,second};
 uint64_t receipt=0;
 arrange_audio_window windows[8];
 assert(pt_arr_audio_windows_all(0,0,windows,8,&receipt)==2&&pt_arr_audio_join_validate(ids,2,epoch,receipt));
 assert(am_arrange_playback_start(0,0,480,0,120)==1);ready();
 std::vector<float> live;
 for(unsigned i=0;i<98;++i){auto out=block();live.insert(live.end(),out.l,out.l+128);}
 drain();
 const char files[][128]={"take.wav","take.wav"};
 const std::string path=std::string(AM_ARRANGE_AUDIO_DIRECTORY)+"/inline-combine.wav";
 std::remove(path.c_str());
 std::atomic<bool>cancel{false};
 std::atomic<unsigned>progress{0};
 const auto frames=am_arrange_audio_render_file(windows,files,2,&tempo,1,480,2880,
     AM_ARRANGE_AUDIO_DIRECTORY,path.c_str(),epoch,cancel,progress,ids,2);
 assert(frames==55125&&progress.load()==100);
 std::ifstream rendered(path,std::ios::binary);rendered.seekg(44);
 for(float value:live){
     float pair[2];rendered.read(reinterpret_cast<char*>(pair),sizeof pair);
     assert(rendered&&std::fabs(value-pair[0])<2e-4f);
 }
 pt_arr_audio_take result{};result.length=2400;result.start=480;result.frames=frames;
 result.rate=44100;result.sources=1;result.bpm=120;std::strcpy(result.asset,"inline-combine.wav");
 uint64_t id=0;
 assert(pt_arr_audio_join_commit(ids,2,&result,epoch,receipt,pt_arr_mix_serial(),&id));
 assert(pt_arr_clip_by_id(id,&clip)&&clip.start==480&&clip.length==2400&&clip.audio_frames==frames);
 assert(pt_history(-1)&&pt_arr_clip_by_id(first,&clip)&&pt_arr_clip_by_id(second,&clip));
 std::remove(path.c_str());
 puts("PASS Combine: rendered WAV matches live PCM before and through the crossfade, one Undo restores sources");
}
int main(int argc,char**argv){
 assert(argc==2);wav();check_pad_native_init(argv[1],&image,&program);am_arrange_playback_bind(image);pt_init(0x100000);
 {auto id=setup(true);pt_audio_edit edit{};assert(pt_arr_audio_parameters(id,&edit));edit.first=4410;edit.end=22050;edit.span=960;unsigned before=check_pad_native_ons();uint64_t receipt=pt_serial();
  assert(am_arrange_playback_audio_preview(id,&edit,0,480,1,120)==1);ready();auto o=block();assert(o.calls&&std::fabs(o.l[0]-pcm(4410))<1e-5);
  for(unsigned n=0;n<500;++n)block();
  assert(check_pad_native_ons()==before&&pt_serial()==receipt);drain();
  edit.warp=1;edit.pitch=700;edit.fade_in=441;assert(am_arrange_playback_audio_preview(id,&edit,0,960,0,120)==1);ready();double energy=0;for(unsigned n=0;n<800&&am_arrange_playback_state();++n){auto output=block();for(float value:output.l)energy+=std::fabs(value);}assert(energy>1&&check_pad_native_ons()==before&&pt_serial()==receipt);drain();
  assert(am_arrange_playback_audio_preview(id,&edit,0,960,1,120)==1);drain();assert(pt_serial()==receipt);
  edit={};assert(pt_arr_audio_parameters(id,&edit));edit.first=4410;edit.end=22050;edit.span=960;edit.normalize=1;
  assert(am_arrange_playback_audio_preview(id,&edit,0,480,0,120)==1);ready();auto norm=block();float normalized_peak=0;
  for(float v:norm.l)normalized_peak=std::max(normalized_peak,std::fabs(v));
  drain();edit.normalize=0;assert(am_arrange_playback_audio_preview(id,&edit,0,480,0,120)==1);ready();auto plain=block();float plain_peak=0;
  for(float v:plain.l)plain_peak=std::max(plain_peak,std::fabs(v));
  drain();
  assert(plain_peak>0&&normalized_peak>plain_peak*1.5f&&pt_serial()==receipt);
  fprintf(stderr,"NORMALIZE_LIVE raw_peak=%g normalized_peak=%g ratio=%g\n",plain_peak,normalized_peak,normalized_peak/plain_peak);
  puts("PASS live Normalize: measurable gain on actual audition PCM without changing source/Store");
  auto missing=setup(false,"missing.wav");assert(am_arrange_playback_audio_preview(missing,&edit,0,480,0,120)==-1);
  puts("PASS block audition: draft-only Start/End/Warp/Pitch/fade PCM, selected audio alone in Pads+Synth+WAV project, loop/natural end/stop, no MIDI dispatch, no Store writes and missing source refused");
 }
 for(unsigned mode=0;mode<3;++mode){
  auto id=setup();pt_arr_clip clip{};assert(pt_arr_clip_by_id(id,&clip));uint64_t other=0;assert(pt_arr_add_track("Solo",&other));
  auto mute=[&](bool on){return mode==0?pt_arr_track_state(clip.track,on,0):mode==1?pt_arr_clips_mute(&id,1,on):pt_arr_track_state(other,0,on);};
  assert(am_arrange_playback_start(480,1920,480,1,120)==1);ready();assert(block().calls);
  assert(mute(true));for(unsigned k=0;k<20;++k)assert(!block().calls);
  assert(am_arrange_playback_state()==2&&!am_arrange_playback_fault());assert(mute(false));assert(block().calls);drain();
  id=setup();assert(pt_arr_clip_by_id(id,&clip));assert(pt_arr_add_track("Solo",&other));assert(mute(true));
  assert(am_arrange_playback_start(480,1920,480,1,120)==1);ready();assert(!block().calls);
  assert(pt_history(-1));assert(block().calls);assert(pt_history(1));assert(!block().calls);drain();
 }
 puts("PASS live WAV track/clip Mute/Solo: next-buffer silence and resume, initially muted decode, Undo/Redo, no transport restart");
 setup(false,"take.wav",true);uint64_t count_origin=frame;
 assert(am_arrange_playback_record_start(480,0,480,0,120,4,960,4)==1);ready();
 while(frame-count_origin<88200){auto o=block();assert(!o.calls);}
 auto first_record_audio=block();assert(first_record_audio.calls&&std::fabs(first_record_audio.l[0]-pcm(0))<.0001f);drain();
 puts("PASS record pre-roll with WAV: asynchronous preparation, silent count-in, original first PCM at independent start, no native clock");

 for(unsigned i=0;i<6;++i){setup(false,"take.wav",i&1);std::unique_ptr<am_pattern::ArrangePlaybackPlan> p;assert(am_pattern::prepare_current_arrange_playback(0,0,0,44100,0,120,p)&&p->events().events.empty()&&p->events().targets.empty());exercise(true,1440,i&1);}
 setup();exercise(true,1440,false,0);setup();exercise(false,0,false);setup();exercise(false,1440,false);setup();assert(pt_arr_length(2400));exercise(false,0,false);
 // Trimmed source offsets remain frames in the original WAV, not stretched PPQ.
 {auto id=setup();pt_arr_clip c{};pt_arrangement a{};assert(pt_arr_clip_by_id(id,&c)&&pt_arr_info(&a));assert(pt_arr_edit_audio_clip(id,c.track,480,1440,480,a.revision));assert(am_arrange_playback_start(0,0,480,0,120)==1);ready();auto o=block();assert(std::fabs(o.l[0]-pcm(22050))<1e-5);drain();}
 // Stop during background IO cancels without note/PCM output or legacy fallback.
 setup();assert(am_arrange_playback_start(0,0,0,0,120)==1);drain();assert(block().calls==0);
 setup();assert(am_arrange_playback_start(0,0,0,0,120)==1);pt_reset();am_arrange_playback_collect();assert(!am_arrange_playback_state());
 setup(false,"missing.wav");assert(am_arrange_playback_start(0,0,0,1,120)==1);ready();assert(block().calls==0);drain();
 {std::ofstream f(std::string(AM_ARRANGE_AUDIO_DIRECTORY)+"/bad.wav");f<<"broken";}setup(false,"bad.wav");assert(am_arrange_playback_start(0,0,0,1,120)==1);for(unsigned i=0;i<2000&&am_arrange_playback_state()==4;++i){am_arrange_playback_collect();std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(!am_arrange_playback_state()&&am_arrange_playback_fault());
 setup();assert(am_arrange_playback_start(0,0,0,1,120)==1);ready();block(128,true,false);block();drain();assert(am_arrange_playback_fault());
 setup(true);unsigned before=check_pad_native_ons();assert(am_arrange_playback_start(0,0,0,1,120)==1);ready();double energy=0;for(unsigned i=0;i<300;++i){auto o=block();for(float x:o.l)energy+=std::fabs(x);}assert(energy>0&&check_pad_native_ons()>before);drain();
 check_audio_combine();
 arrange_audio_player_collect(pt_epoch(),0);
 puts("PASS independent WAV: real decoder/PCM through live C Start, six Stop/Play, analytic sample-by-sample Linear/Step, Continue and nonzero full Loop, pre-loop clip source offset, short natural tail, trim, async cancel/stale/corrupt/missing, missing Mixer fault, Pads+Synth+WAV; no WAV pad trigger or Seq128");
 return 0;
}
