#include "src/pattern_tools.h"
#include "src/arrange_audio_store.h"
#include "src/arrange_audio_asset.h"
#include "src/arrange_audio_player.h"
#include <cmath>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <thread>
#include <chrono>
#include <sys/stat.h>
#include <unistd.h>
static void put(FILE*f,uint64_t n,unsigned count){while(count--){assert(fputc(n&255,f)!=EOF);n>>=8;}}
static void wave(const std::string&path,unsigned rate=44100){FILE*f=fopen(path.c_str(),"wb");assert(f);fwrite("RIFF",1,4,f);put(f,36+rate*2,4);fwrite("WAVEfmt ",1,8,f);put(f,16,4);put(f,1,2);put(f,1,2);put(f,rate,4);put(f,rate*2,4);put(f,2,2);put(f,16,2);fwrite("data",1,4,f);put(f,rate*2,4);for(unsigned n=0;n<rate;++n)put(f,n%1000,2);assert(!fclose(f));}
static std::vector<char>read(const std::string&p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
static int finish(uint64_t*out){for(unsigned n=0;n<10000;++n){int status=am_arrange_audio_import_poll(out);if(status!=1)return status;std::this_thread::sleep_for(std::chrono::milliseconds(1));}return -9;}
static int captured;
static int emit_import(void*,unsigned,unsigned,const float*l,const float*r,unsigned n){for(unsigned i=0;i<n;++i)if(std::fabs(l[i])+std::fabs(r[i])>1e-7)++captured;return 1;}
static void audible(uint64_t id){
 arrange_audio_window w[8];char names[8][128]{};uint64_t receipt=0;
 int count=pt_arr_audio_windows_all(0,0,w,8,&receipt);assert(count>0);int slot=-1;
 for(int i=0;i<count;++i){assert(pt_arr_clip_asset(w[i].clip,names[i],128));if(w[i].clip==id)slot=i;}assert(slot>=0);
 for(unsigned i=0;i<10000;++i){int ready=arrange_audio_player_prepare(w,names,(unsigned)count,"/not-native-projectdata",pt_epoch(),receipt,19200,0);assert(ready>=0);if(ready){assert(arrange_audio_player_commit(pt_epoch(),receipt));break;}assert(i<9999);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 captured=0;arrange_audio_player_enable(1);assert(arrange_audio_player_render_offline_at(w[slot].start,1920./44100,512,44100,0,emit_import,nullptr)==1&&captured);
 arrange_audio_player_collect(pt_epoch(),0);
}
int main(int argc,char**argv){assert(argc==2);std::string root=argv[1],storage=root+"/MPC-Sample";mkdir(storage.c_str(),0755);mkdir((storage+"/Samples").c_str(),0755);
 FILE*f=fopen((root+"/save-path").c_str(),"w");assert(f);fprintf(f,"%s\n",storage.c_str());assert(!fclose(f));
 auto source=root+"/source.wav";wave(source);auto original=read(source);
 pt_init(1);pt_reset();pt_expect_epoch(0);uint64_t row;assert(pt_arr_add_track("Audio",&row));
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));
 pt_arrangement a;assert(pt_arr_info(&a));auto receipt=pt_serial();uint64_t id=0;
 assert(am_arrange_audio_import_begin(source.c_str(),0,480,pt_epoch(),a.revision,120)&&finish(&id)==2);
 pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip)&&clip.audio&&clip.start==480&&clip.track==row&&clip.audio_frames==44100&&clip.audio_rate==44100&&clip.length>1440&&clip.length<1920);
 assert(pt_serial()==receipt+1&&read(source)==original);char asset[128],resolved[4096];assert(pt_arr_clip_asset(id,asset,sizeof asset)&&!strncmp(asset,"Freeze3/Import-",15));
 assert(am_arrange_audio_resolve("/not-native-projectdata",asset,resolved,sizeof resolved)==1&&read(resolved)==original);
 assert(pt_history(-1)&&!pt_arr_clip_by_id(id,&clip)&&pt_history(1)&&pt_arr_clip_by_id(id,&clip));
 auto xpj=root+"/Portable.xpj";assert(am_arrange_audio_save(xpj.c_str()));am_arrange_audio_loaded(xpj.c_str());assert(am_arrange_audio_resolve("/not-native-projectdata",asset,resolved,sizeof resolved)==1&&strstr(resolved,"Portable_[ProjectData]")&&read(resolved)==original);
 // Import at the same cursor supports intentional overlap, with one Undo.
 assert(pt_arr_info(&a));receipt=pt_serial();uint64_t overlap=0;assert(am_arrange_audio_import_begin(source.c_str(),0,480,pt_epoch(),a.revision,120)&&finish(&overlap)==2&&overlap!=id&&pt_serial()==receipt+1);
 assert(pt_history(-1)&&!pt_arr_clip_by_id(overlap,&clip)&&pt_arr_clip_by_id(id,&clip));
 assert(pt_arr_info(&a));receipt=pt_serial();assert(am_arrange_audio_import_begin(source.c_str(),0,960,pt_epoch(),a.revision,120));am_arrange_audio_import_cancel();uint64_t untouched=99;assert(finish(&untouched)==-1&&untouched==99&&pt_serial()==receipt);
 assert(pt_arr_info(&a));assert(am_arrange_audio_import_begin(source.c_str(),0,960,pt_epoch(),a.revision,120));uint64_t other;assert(pt_arr_add_track("Concurrent change",&other));receipt=pt_serial();assert(finish(&untouched)==-1&&pt_serial()==receipt&&untouched==99);
 assert(pt_arr_info(&a));f=fopen((root+"/bad.wav").c_str(),"wb");assert(f);fputs("bad",f);fclose(f);assert(am_arrange_audio_import_begin((root+"/bad.wav").c_str(),0,960,pt_epoch(),a.revision,120)&&finish(&untouched)==-1&&pt_serial()==receipt);
 auto source48=root+"/source48.wav";wave(source48,48000);auto original48=read(source48);assert(pt_arr_info(&a));
 assert(am_arrange_audio_import_begin(source48.c_str(),0,2400,pt_epoch(),a.revision,90)&&finish(&id)==2);
 assert(pt_arr_clip_by_id(id,&clip)&&clip.audio_rate==48000&&clip.audio_frames==48000&&read(source48)==original48);
 uint64_t pads[2]={1,1};assert(pt_arr_audio_reserved(pads)&&!pads[0]&&!pads[1]);
 puts("PASS imported 48 kHz WAV retains original PCM/rate and reserves no native pad, including A01");
 // MPC samples with atem/smpl metadata can have stale RIFF size. Preserve
 // bytes exactly, accept complete data, reject a physically truncated copy.
 auto native=root+"/native-metadata.wav";{
  FILE*n=fopen(native.c_str(),"wb");assert(n);fwrite("RIFF",1,4,n);put(n,36+44100*2,4);fwrite("WAVEfmt ",1,8,n);put(n,16,4);put(n,1,2);put(n,1,2);put(n,44100,4);put(n,88200,4);put(n,2,2);put(n,16,2);
  fwrite("atem",1,4,n);put(n,506,4);for(unsigned i=0;i<506;++i)put(n,0,1);
  fwrite("smpl",1,4,n);put(n,94,4);for(unsigned i=0;i<94;++i)put(n,0,1);
  fwrite("data",1,4,n);put(n,88200,4);for(unsigned i=0;i<44100;++i)put(n,1000,2);assert(!fclose(n));
 }
 auto exact=read(native);assert(pt_arr_info(&a));assert(am_arrange_audio_import_begin(native.c_str(),0,4800,pt_epoch(),a.revision,90)&&finish(&id)==2);
 assert(pt_arr_clip_asset(id,asset,sizeof asset)&&am_arrange_audio_resolve("/not-native-projectdata",asset,resolved,sizeof resolved)==1&&read(resolved)==exact);
 assert(!arrange_audio_asset_missing("/not-native-projectdata",asset));audible(id);
 auto copied_path=std::string(resolved);assert(!truncate(copied_path.c_str(),exact.size()-1));assert(arrange_audio_asset_missing("/not-native-projectdata",asset));
 puts("PASS native metadata WAV: stale RIFF length with complete chunks remains visible and audible after import; byte-exact copy and truncated data rejected");
 assert(read(source)==original);puts("PASS Arrange audio import: exact cursor/track and tempo ramp duration, background durable WAV copy, no pad assignment, source unchanged, intentional overlap, one Undo, portable Save/resolver, cancel/stale/bad WAV leave Store untouched");
}
