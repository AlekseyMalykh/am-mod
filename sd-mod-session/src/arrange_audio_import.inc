namespace {
struct ImportJob {
 std::atomic<bool>done{false},cancel{false};std::string source,path,error;
 pt_arr_audio_take take{};uint64_t epoch=0,revision=0;std::vector<am_arrange_tempo_point>tempo;
};
std::shared_ptr<ImportJob>import_job;
void import_audio(const std::shared_ptr<ImportJob>&j){try{
  if(am_mp_background)am_mp_background();
  
 auto probe=resample_file_probe(j->source.c_str());
 if(!probe.valid||probe.bits==8||probe.rate<8000||probe.rate>192000||(probe.format!=1&&probe.format!=3))
  throw std::runtime_error("Choose PCM WAV 16/24/32 or float32 WAV");
 {FD in(open(j->source.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));if(in.value<0)throw std::runtime_error("Cannot open imported WAV");
  if(lseek(in.value,12,SEEK_SET)<0)throw std::runtime_error("Cannot seek imported WAV");
  unsigned char h[8];bool format=false;
  for(unsigned n=0;n<128;++n){if(read(in.value,h,8)!=8)break;unsigned size=resample_le(h+4,4);if(!memcmp(h,"fmt ",4)){unsigned char code[2];if(read(in.value,code,2)!=2||resample_le(code,2)!=probe.format)throw std::runtime_error("WAV extended container not supported");format=true;break;}if(lseek(in.value,(off_t)size+(size&1u),SEEK_CUR)<0)break;}
  if(!format)throw std::runtime_error("WAV format unavailable");
 }
 uint64_t frames=probe.bytes/(probe.channels*(probe.bits/8));
 if(!frames||frames>256u*1024u*1024u/8)throw std::runtime_error("Audio exceeds Arrange memory budget");
 auto folder=store(true);std::string name=folder+"/Freeze3/Import-XXXXXX.wav";std::vector<char>temp(name.begin(),name.end());temp.push_back(0);
 FD reserved(mkstemps(temp.data(),4));if(reserved.value<0)throw std::runtime_error("Cannot reserve imported audio");
 j->path=temp.data();if(unlink(j->path.c_str()))throw std::runtime_error("Cannot prepare imported audio");
 copy(j->source,j->path);auto copied=resample_file_probe(j->path.c_str());
 if(!copied.valid||copied.bytes!=probe.bytes||copied.rate!=probe.rate||copied.bits!=probe.bits||copied.channels!=probe.channels)throw std::runtime_error("Source changed during import");
 long double origin=0,end=0;
 if(!am_arrange_tick_to_seconds(j->tempo.data(),(unsigned)j->tempo.size(),j->take.start,&origin)||
    !am_arrange_seconds_to_tick(j->tempo.data(),(unsigned)j->tempo.size(),origin+(long double)frames/probe.rate,&end))throw std::runtime_error("Cannot place audio on tempo map");
 j->take.frames=frames;j->take.rate=probe.rate;j->take.length=std::max<int64_t>(1,(int64_t)std::ceil(end)-j->take.start);
 std::snprintf(j->take.asset,sizeof j->take.asset,"Freeze3/%s",strrchr(j->path.c_str(),'/')+1);
 }catch(const std::exception&e){j->error=e.what();}catch(...){j->error="Audio import failed";}
 j->done.store(true,std::memory_order_release);
}
}
extern "C" int am_arrange_audio_import_begin(const char*path,unsigned row,int64_t start,uint64_t epoch,uint64_t revision,double bpm){try{
 if(!pt_epoch||!pt_expect_epoch||!pt_arr_tempo_points||!pt_arr_import_audio||import_job||!path||path[0]!='/'||strnlen(path,4096)>=4096||row>=32||start<0||epoch!=pt_epoch())return 0;
 auto j=std::make_shared<ImportJob>();j->source=path;j->epoch=epoch;j->revision=revision;j->take.track=row;j->take.start=start;j->take.sources=1;j->take.bpm=bpm;
 am_arrange_tempo_point tempo[128];unsigned count=0;if(!pt_arr_tempo_points(tempo,128,&count))return 0;
 if(count)j->tempo.assign(tempo,tempo+count);else j->tempo.push_back(am_arrange_tempo_point{0,bpm,AM_TEMPO_STEP});
 std::thread worker(import_audio,j);worker.detach();import_job=j;return 1;
 }catch(...){error="Cannot start audio import";return 0;}}
extern "C" void am_arrange_audio_import_cancel(){if(import_job)import_job->cancel.store(true);}
extern "C" int am_arrange_audio_import_poll(uint64_t*out){
 if(!import_job)return 0;
 auto j=import_job;if(!j->done.load(std::memory_order_acquire))return 1;
 import_job.reset();uint64_t id=0;bool ok=false;
 if(j->cancel.load())j->error="Audio import cancelled";
 if(j->error.empty()){
  pt_expect_epoch(j->epoch);ok=j->epoch==pt_epoch()&&pt_arr_import_audio(&j->take,j->epoch,j->revision,&id);
  if(!ok)j->error="Project changed: import cancelled";
 }
 if(!ok){if(!j->path.empty())unlink(j->path.c_str());error=j->error;return -1;}
 error.clear();if(out)*out=id;return 2;
}
