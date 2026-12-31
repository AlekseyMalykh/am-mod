#include "arrange_audio_render_job.h"
#include "arrange_audio_render_file.h"
#include <array>
#pragma weak pt_arr_audio_windows_all
#pragma weak pt_arr_audio_join_validate
#pragma weak pt_arr_audio_join_commit
#pragma weak pt_arr_mix_serial
namespace {
struct AudioRenderJob {
 std::atomic<bool>done{false},cancel{false};std::atomic<unsigned>progress{0};
 std::vector<uint64_t>ids;std::vector<arrange_audio_window>windows;
 std::vector<std::array<char,128>>assets;std::vector<am_arrange_tempo_point>tempo;
 uint64_t epoch=0,receipt=0,mix=0,frames=0;int64_t from=INT64_MAX,to=0;unsigned mode=0,row=0;double bpm=120;
 std::string path,error;bool muted=true;
};
std::shared_ptr<AudioRenderJob>audio_render_job;
void audio_render_worker(std::shared_ptr<AudioRenderJob>j){try{
  if(am_mp_background)am_mp_background();
  
 if(j->path.empty()){auto folder=store(true);std::string pattern=folder+"/Freeze3/Import-XXXXXX.wav";std::vector<char>name(pattern.begin(),pattern.end());name.push_back(0);FD fd(mkstemps(name.data(),4));if(fd.value<0)throw std::runtime_error("Cannot reserve rendered audio");j->path=name.data();if(unlink(j->path.c_str()))throw std::runtime_error("Cannot prepare rendered audio");}
 j->frames=am_arrange_audio_render_file(j->windows.data(),reinterpret_cast<const char(*)[128]>(j->assets.data()),(unsigned)j->windows.size(),j->tempo.data(),(unsigned)j->tempo.size(),j->from,j->to,AM_ARRANGE_AUDIO_DIRECTORY,j->path.c_str(),j->epoch,j->cancel,j->progress,j->ids.data(),(unsigned)j->ids.size());
 auto slash=j->path.find_last_of('/');FD parent(open(j->path.substr(0,slash).c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC));if(parent.value<0||fsync(parent.value))throw std::runtime_error("Cannot flush sample directory");
 }catch(const std::exception&e){j->error=e.what();}catch(...){j->error="Audio render failed";}j->done.store(true,std::memory_order_release);
}
}
extern "C" int am_arrange_audio_render_begin(const uint64_t*ids,unsigned count,uint64_t epoch,uint64_t receipt,unsigned mode,const char*path){try{
 if(audio_render_job||import_job||!ids||!count||count>ARRANGE_AUDIO_WINDOWS||mode>2||!am_arrange_audio_render_file||!pt_arr_audio_windows_all||epoch!=pt_epoch()||receipt!=pt_serial())throw std::runtime_error("Audio render unavailable / project changed");
 if(mode==0&&(!pt_arr_audio_join_validate||!pt_arr_audio_join_validate(ids,count,epoch,receipt)))throw std::runtime_error(pt_error());
 auto j=std::make_shared<AudioRenderJob>();j->epoch=epoch;j->receipt=receipt;j->mix=pt_arr_mix_serial?pt_arr_mix_serial():0;j->mode=mode;j->ids.assign(ids,ids+count);
 if(path&&*path){if(path[0]!='/'||strnlen(path,1600)>=1600)throw std::runtime_error("Invalid sample destination");j->path=path;}
 arrange_audio_window all[ARRANGE_AUDIO_WINDOWS];uint64_t serial=0;int total=pt_arr_audio_windows_all(0,0,all,ARRANGE_AUDIO_WINDOWS,&serial);if(total<0||serial!=receipt)throw std::runtime_error("Cannot snapshot selected audio");
 for(unsigned n=0;n<count;++n){pt_arr_clip c{};if(!pt_arr_clip_by_id(ids[n],&c)||!c.audio)throw std::runtime_error("Select audio blocks");j->from=std::min(j->from,c.start);j->to=std::max(j->to,c.start+c.length);j->muted&=c.muted;if(!n){pt_arrangement a{};pt_arr_info(&a);bool found=false;for(unsigned row=0;row<a.tracks;++row){pt_arr_track t{};if(pt_arr_track_at(row,&t)&&t.id==c.track){j->row=row;found=true;break;}}if(!found)throw std::runtime_error("Audio track disappeared");}}
 for(unsigned n=0;n<count;++n){pt_arr_clip c{};pt_arr_clip_by_id(ids[n],&c);if(mode==0&&c.muted&&!j->muted)continue;
  bool found=false;for(int k=0;k<total;++k)if(all[k].clip==ids[n]){j->windows.push_back(all[k]);std::array<char,128>asset{};if(!pt_arr_clip_asset(ids[n],asset.data(),asset.size()))throw std::runtime_error("Audio source disappeared");j->assets.push_back(asset);found=true;break;}if(!found)throw std::runtime_error("Audio window unavailable");}
 // Retain neighbouring audio as fade context when saving one selected
 // contribution. Its samples affect automatic envelopes, never the output sum.
 if(mode&&count==1){pt_arr_clip chosen{};pt_arr_clip_by_id(ids[0],&chosen);
  for(int k=0;k<total;++k)if(all[k].clip!=ids[0]&&all[k].track==chosen.track&&all[k].start<j->to&&all[k].start+all[k].length>j->from){
   j->windows.push_back(all[k]);std::array<char,128>asset{};if(!pt_arr_clip_asset(all[k].clip,asset.data(),asset.size()))throw std::runtime_error("Fade context unavailable");j->assets.push_back(asset);
  }
 }
 am_arrange_tempo_point points[128];unsigned size=0;if(!pt_arr_tempo_points(points,128,&size)||!size)throw std::runtime_error("Tempo map unavailable");j->tempo.assign(points,points+size);if(!pt_arr_tempo_at(j->from,&j->bpm))throw std::runtime_error("Audio tempo unavailable");
 if(epoch!=pt_epoch()||receipt!=pt_serial())throw std::runtime_error("Project changed: retry audio render");
 std::thread thread(audio_render_worker,j);thread.detach();audio_render_job=j;error.clear();return 1;
 }catch(const std::exception&e){error=e.what();return 0;}}
extern "C" void am_arrange_audio_render_cancel(){if(audio_render_job)audio_render_job->cancel.store(true);}
extern "C" int am_arrange_audio_render_poll(uint64_t*out,char*path,unsigned size,unsigned*progress){
 if(!audio_render_job)return 0;
 auto j=audio_render_job;if(progress)*progress=j->progress.load();if(!j->done.load(std::memory_order_acquire))return 1;
 audio_render_job.reset();uint64_t id=0;bool ok=false;
 if(j->cancel.load())j->error="Audio render cancelled";
 if(j->error.empty()&&(j->epoch!=pt_epoch()||j->receipt!=pt_serial()||(pt_arr_mix_serial&&j->mix!=pt_arr_mix_serial())))j->error="Project changed: audio render cancelled";
 if(j->error.empty()){
  if(j->mode==0){pt_arr_audio_take take{};take.start=j->from;take.length=j->to-j->from;take.track=j->row;take.rate=44100;take.frames=j->frames;take.sources=1;take.bpm=j->bpm;snprintf(take.asset,sizeof take.asset,"Freeze3/%s",strrchr(j->path.c_str(),'/')+1);pt_expect_epoch(j->epoch);ok=pt_arr_audio_join_commit(j->ids.data(),(unsigned)j->ids.size(),&take,j->epoch,j->receipt,j->mix,&id);if(!ok)j->error=pt_error();}
  else ok=true;
 }
 if(!ok){if(j->frames&&!j->path.empty())unlink(j->path.c_str());error=j->error;return -1;}
 if(path&&size)snprintf(path,size,"%s",j->path.c_str());
 if(out)*out=id;
 error.clear();return 2;
}
