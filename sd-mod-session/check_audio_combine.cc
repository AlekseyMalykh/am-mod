#include "src/pattern_tools.h"
#include "src/arrange_audio_store.h"
#include "src/arrange_audio_render_job.h"
#include "src/arrange_audio_player.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
#include <sys/stat.h>
#include <unistd.h>
static void put(FILE*f,uint64_t v,unsigned n){while(n--){assert(fputc(v&255,f)!=EOF);v>>=8;}}
static void wav(const std::string&p,unsigned rate,float amplitude){FILE*f=fopen(p.c_str(),"wb");assert(f);fwrite("RIFF",1,4,f);put(f,36+rate*8,4);fwrite("WAVEfmt ",1,8,f);put(f,16,4);put(f,3,2);put(f,2,2);put(f,rate,4);put(f,rate*8,4);put(f,8,2);put(f,32,2);fwrite("data",1,4,f);put(f,rate*8,4);for(unsigned n=0;n<rate;++n){float v=amplitude*std::sin(n*6.283185307179586*220/rate);assert(fwrite(&v,4,1,f)==1&&fwrite(&v,4,1,f)==1);}assert(!fclose(f));}
static void test_pause(){std::this_thread::sleep_for(std::chrono::milliseconds(1));}
static uint64_t import(const std::string&p,int64_t at){pt_arrangement a;assert(pt_arr_info(&a)&&am_arrange_audio_import_begin(p.c_str(),0,at,pt_epoch(),a.revision,120));uint64_t id=0;for(unsigned n=0;n<10000;++n){int status=am_arrange_audio_import_poll(&id);assert(status>=0);if(status==2)return id;test_pause();}assert(false);return 0;}
struct Sum{std::vector<float>pcm;unsigned at=0;explicit Sum(size_t frames):pcm(frames*2){}};
static int emit(void*p,unsigned,unsigned,const float*l,const float*r,unsigned count){auto&o=*(Sum*)p;for(unsigned n=0;n<count;++n){o.pcm[(o.at+n)*2]+=l[n];o.pcm[(o.at+n)*2+1]+=r[n];}return 1;}
static std::vector<float>live(int64_t from,int64_t to){
 pt_arr_mix_sync();
 arrange_audio_window w[32];char assets[32][128]{};uint64_t serial=0;int count=pt_arr_audio_windows_all(0,0,w,32,&serial);assert(count>0);for(int n=0;n<count;++n)assert(pt_arr_clip_asset(w[n].clip,assets[n],128));
 for(unsigned n=0;n<10000;++n){int ready=arrange_audio_player_prepare(w,assets,(unsigned)count,"/no-temp-projectdata",pt_epoch(),serial,to,0);assert(ready>=0);if(ready){assert(arrange_audio_player_commit(pt_epoch(),serial));break;}assert(n<9999);test_pause();}
 am_arrange_tempo_point tempo[128];unsigned size;assert(pt_arr_tempo_points(tempo,128,&size));am_arrange_tempo_segment segments[128];am_arrange_tempo_prepared prepared;assert(am_arrange_tempo_prepare(tempo,size,segments,128,&prepared));long double first,last;assert(am_arrange_prepared_seconds(&prepared,from,&first)&&am_arrange_prepared_seconds(&prepared,to,&last));size_t frames=(size_t)ceill((last-first)*44100);Sum out(frames);am_arrange_timeline_plan plan{pt_epoch(),from,to,44100,0,prepared};
 // The fixture reuses numeric clip IDs after project resets. Settle the
 // previous fixture's row-gain ramps for every source before comparing the
 // current immutable mix, including sources which begin after a silent gap.
 for(int k=0;k<count;++k){long double at_seconds=0;assert(am_arrange_prepared_seconds(&prepared,w[k].start,&at_seconds));am_arrange_timeline_span warm{};warm.epoch=pt_epoch();warm.frames=128;warm.elapsed=at_seconds-first;Sum discarded(128);assert(arrange_audio_player_render_timeline(&plan,&warm,serial,128,emit,&discarded)==1);}

 for(size_t at=0;at<frames;at+=128){unsigned count=(unsigned)std::min<size_t>(128,frames-at);am_arrange_timeline_span span{};span.epoch=pt_epoch();span.frames=count;span.elapsed=(long double)at/44100;out.at=(unsigned)at;assert(arrange_audio_player_render_timeline(&plan,&span,serial,count,emit,&out)==1);}
 return out.pcm;
}
static int finish(uint64_t*out,char*path){for(unsigned n=0;n<30000;++n){unsigned progress=0;int status=am_arrange_audio_render_poll(out,path,1600,&progress);if(status!=1){if(status<0)fprintf(stderr,"RENDER ERROR %s / model %s\n",am_arrange_audio_error(),pt_error());return status;}test_pause();}return -9;}
static void edit(uint64_t id,int pitch,unsigned reverse,unsigned normalize,unsigned fade){pt_audio_edit e;pt_arrangement a;pt_arr_clip c;assert(pt_arr_audio_parameters(id,&e)&&pt_arr_info(&a)&&pt_arr_clip_by_id(id,&c));e.pitch=pitch;e.reverse=reverse;e.normalize=normalize;e.fade_in=fade;e.fade_out=fade;e.warp=1;assert(pt_arr_set_audio_parameters(id,&e,c.offset,c.length,120,a.revision));}
int main(int argc,char**argv){assert(argc==2);std::string root=argv[1],storage=root+"/MPC-Sample";mkdir(storage.c_str(),0755);mkdir((storage+"/Samples").c_str(),0755);FILE*f=fopen((root+"/save-path").c_str(),"w");assert(f);fprintf(f,"%s\n",storage.c_str());fclose(f);wav(root+"/a.wav",44100,.2f);wav(root+"/b.wav",48000,.3f);wav(root+"/c.wav",44100,.1f);
 pt_init(1);pt_reset();pt_expect_epoch(0);uint64_t track;assert(pt_arr_add_track("Audio",&track));
 uint64_t ids[3]={import(root+"/a.wav",960),import(root+"/b.wav",1920),import(root+"/c.wav",2400)};edit(ids[0],300,1,1,441);edit(ids[1],-700,0,0,882);
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{2880,90,AM_TEMPO_STEP}};assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));assert(pt_arr_track_mix(track,0,-60,12));
 int64_t from=INT64_MAX,to=0;for(auto id:ids){pt_arr_clip c;assert(pt_arr_clip_by_id(id,&c));from=std::min(from,c.start);to=std::max(to,c.start+c.length);}
 auto original=live(from,to);uint64_t serial=pt_serial(),epoch=pt_epoch(),joined=0;char path[1600];
 assert(am_arrange_audio_render_begin(ids,3,epoch,serial,0,nullptr));assert(finish(&joined,path)==2&&joined&&pt_serial()==serial+1);pt_arr_clip c;assert(pt_arr_clip_by_id(joined,&c)&&c.start==from&&c.length==to-from);for(auto id:ids)assert(!pt_arr_clip_by_id(id,&c));
 pt_audio_edit joined_edit{};assert(pt_arr_audio_parameters(joined,&joined_edit)&&joined_edit.crossfade==0);
 auto combined=live(from,to);assert(original.size()==combined.size());double error=0;for(size_t n=0;n<original.size();++n)error=std::max(error,(double)std::fabs(original[n]-combined[n]));fprintf(stderr,"COMBINE PCM max error=%g\n",error);assert(error<2e-4);
 assert(pt_history(-1));for(auto id:ids)assert(pt_arr_clip_by_id(id,&c));auto undone=live(from,to);assert(undone.size()==original.size());for(size_t n=0;n<original.size();++n)assert(std::fabs(undone[n]-original[n])<2e-6);assert(pt_history(1)&&pt_arr_clip_by_id(joined,&c));
 puts("PASS audio Combine PCM: different 44.1/48k WAVs, original timeline positions, three overlaps, identical crossfades, pitch/warp/reverse/Normalize/fades, variable tempo, row level/pan exactly once, one Undo/Redo");
 auto project=root+"/Combined.xpj";assert(am_arrange_audio_save(project.c_str()));am_arrange_audio_loaded(project.c_str());char asset[128],portable[1600];assert(pt_arr_clip_asset(joined,asset,sizeof asset)&&am_arrange_audio_resolve("/no-temp-projectdata",asset,portable,sizeof portable)==1&&strstr(portable,"Combined_[ProjectData]"));
 puts("PASS combined WAV portable Save: immutable cache copied into ProjectData and resolved on reopen");
 // Saving a sample leaves Store and the independent live graph untouched.
 auto before=live(from,to);serial=pt_serial();auto saved=root+"/Saved.wav";assert(am_arrange_audio_render_begin(&joined,1,pt_epoch(),serial,1,saved.c_str())&&finish(nullptr,path)==2&&pt_serial()==serial);auto after=live(from,to);assert(before==after&&access(saved.c_str(),F_OK)==0);
 // O_EXCL failures must never unlink another file.
 f=fopen((root+"/collision.wav").c_str(),"w");assert(f);fputs("keep",f);fclose(f);auto collision=root+"/collision.wav";assert(am_arrange_audio_render_begin(&joined,1,pt_epoch(),serial,1,collision.c_str())&&finish(nullptr,path)==-1);std::ifstream protected_file(collision);std::string text;protected_file>>text;assert(text=="keep");
 assert(am_arrange_audio_render_begin(&joined,1,pt_epoch(),serial,2,nullptr));am_arrange_audio_render_cancel();assert(finish(nullptr,path)==-1&&pt_serial()==serial);
 assert(am_arrange_audio_render_begin(&joined,1,pt_epoch(),serial,1,(root+"/stale.wav").c_str()));uint64_t other;assert(pt_arr_add_track("Changed",&other));assert(finish(nullptr,path)==-1&&access((root+"/stale.wav").c_str(),F_OK)!=0);
 puts("PASS audio sample render: source block/live PCM retained, independent buffers, saved sample, cancellation/stale rejection and existing destination preserved");
 // Disjoint selected blocks keep the musical pause instead of being packed.
 pt_reset();pt_expect_epoch(0);assert(pt_arr_add_track("Gaps",&track));am_arrange_tempo_point steady={0,120,AM_TEMPO_STEP};assert(pt_arr_tempo_set(&steady,1,pt_epoch(),pt_serial()));
 uint64_t separate[2]={import(root+"/a.wav",960),import(root+"/b.wav",4800)};from=960;to=6720;auto gap_before=live(from,to);serial=pt_serial();assert(am_arrange_audio_render_begin(separate,2,pt_epoch(),serial,0,nullptr)&&finish(&joined,path)==2);auto gap_after=live(from,to);assert(gap_before.size()==gap_after.size());
 double gap_error=0;size_t gap_index=0;for(size_t n=0;n<gap_before.size();++n)if(std::fabs(gap_before[n]-gap_after[n])>gap_error){gap_error=std::fabs(gap_before[n]-gap_after[n]);gap_index=n;}fprintf(stderr,"GAP PCM max error=%g index=%zu before=%g after=%g\n",gap_error,gap_index,gap_before[gap_index],gap_after[gap_index]);assert(gap_error<2e-6);for(unsigned n=50000;n<85000;++n)assert(gap_after[n*2]==0&&gap_after[n*2+1]==0);
 puts("PASS timeline gap: separate WAVs retain exact source positions and intervening silence after Combine");
 arrange_audio_player_collect(pt_epoch(),0);return 0;
}
