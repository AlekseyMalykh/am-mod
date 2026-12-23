namespace {
std::mutex stock_arrange_mutex;
std::shared_ptr<ArrangeExportRequest>stock_arrange_job;
std::string stock_arrange_prepare_error;
struct StockArrangeCompletion {
 std::shared_ptr<ArrangeExportRequest>job;std::function<void()>original;
 std::atomic<bool>delivered{false};
 void finish(bool invoked){
  if(delivered.exchange(true,std::memory_order_acq_rel))return;
  auto&r=*job;bool ok=invoked&&r.closed.load(std::memory_order_acquire)&&!r.failed.load()&&!r.cancel.load();
  std::string output=r.path;
  if(ok&&r.stems){
#ifdef MPC_MIXER_LIVE
   ok=mixer_stems_finished&&mixer_stems_finished()==r.stems_finished_before+1&&!r.stem_folder.empty();
   if(ok){auto slash=r.stem_folder.find_last_of('/');ok=slash!=std::string::npos&&slash+1<r.stem_folder.size();if(ok)output=r.stem_folder+"/"+r.stem_folder.substr(slash+1)+"_Master.wav";}
#else
   ok=false;
#endif
  }
  if(ok&&!r.stems&&!r.actual_path.empty()&&r.actual_path!=r.path){ResampleOutputFile captured;ok=captured.capture(r.path,r.actual_path,r.rate,r.body,true,true)&&captured.commit(r.path);}
  if(ok){auto probe=resample_file_probe(output.c_str());
   ok=probe.valid&&probe.channels==2&&probe.rate==r.rate&&probe.bits==r.depth&&probe.bytes==r.written.load()*2*(r.depth/8);
  }
  if(ok){try{original();}catch(...){ok=false;r.error="Arrange export completion failed";}}
  if(!ok&&r.error.empty())r.error=r.cancel.load()?"Arrange export cancelled":"Arrange export WAV is incomplete";
  if(arrange_export_private_disarm)arrange_export_private_disarm(job);
  if(!ok)r.failed.store(true,std::memory_order_release);
  r.progress.store(ok?100:0,std::memory_order_release);r.state.store(ok?3u:4u,std::memory_order_release);
 }
 ~StockArrangeCompletion(){finish(false);}
};
bool arrange_export_private_dispatch(void*runner,void*path,void*properties,unsigned option,unsigned rate,unsigned depth,void*callback){
 std::shared_ptr<ArrangeExportRequest>r;{
  std::lock_guard<std::mutex>lock(stock_arrange_mutex);r=stock_arrange_job;
 }
 if(!r||r->state.load(std::memory_order_acquire)!=1)return false;
 auto reject=[&](const char*why){r->error=why;r->failed.store(true);r->state.store(4,std::memory_order_release);std::fprintf(stderr,"ARRANGE_EXPORT PRIVATE_REJECT reason=%s\n",why);return true;};
 if(r->cancel.load()||!properties||!callback||!path||!runner||F(properties,0xb8,uintptr_t)!=r->program_identity)return reject("Arrange export source changed");
 const char*name=F(path,0,const char*);void*services=F(runner,0xb0,void*);
 if(!name||!*name||strnlen(name,4096)>=4096||rate!=44100||(depth!=16&&depth!=24)||!services||!arrange_export_private_arm)return reject("Arrange export format or services unavailable");
 r->path=name;r->rate=rate;r->depth=depth;
#ifdef MPC_MIXER_LIVE
 r->stems=mixer_stems_armed&&mixer_stems_armed();r->stems_finished_before=mixer_stems_finished?mixer_stems_finished():0;
#endif
 if(!arrange_export_private_arm(services,r))return reject("Arrange export renderer is busy");
 auto completion=std::make_shared<StockArrangeCompletion>();completion->job=r;completion->original=*static_cast<std::function<void()>*>(callback);
 std::function<void()>watched=[completion](){completion->finish(true);};r->state.store(2,std::memory_order_release);
 reinterpret_cast<Export>(image.load()+0x18c62f0)(runner,path,properties,option,rate,depth,&watched);
 std::fprintf(stderr,"ARRANGE_EXPORT PRIVATE_SUBMITTED notes=%u ticks=%lld; no Sequence or Song writes\n",(unsigned)r->events.size(),(long long)r->ticks);return true;
}
}
extern "C" uint64_t pt_epoch(void) __attribute__((weak));
extern "C" uint64_t pt_serial(void) __attribute__((weak));
extern "C" int resample_stock_arrange_submit(uintptr_t b,void*mode,const char*path){try{
 std::shared_ptr<ArrangeExportRequest>r;{std::lock_guard<std::mutex>lock(stock_arrange_mutex);r=stock_arrange_job;}
 if(!r||r->state.load()!=1)return 0;
 auto reject=[&](const char*why){r->error=why;r->failed.store(true);r->state.store(4,std::memory_order_release);return 0;};
 if(!b||image.load()!=b||scope||!mode||!path||!*path||strnlen(path,4096)>=4096||r->cancel.load())return reject("Arrange export submission unavailable");
 if((pt_epoch&&pt_epoch()!=r->epoch)||(pt_serial&&pt_serial()!=r->receipt))return reject("Arrange changed: reopen Export");
 if(F(mode,0,uintptr_t)!=b+0x6e10598||F(mode,0x48,uintptr_t)!=b+0x6e105f0||F(mode,0x90,uintptr_t)!=b+0x6e10678)return reject("Arrange export native mode mismatch");
 void*behavior=(char*)mode+0x48,*properties=F(behavior,0xe8,void*),*runner=F(behavior,0xd8,void*);
 if(F(behavior,0x80,unsigned)||!properties||!runner||!F(runner,0xb0,void*))return reject("Native AudioExport is busy or unavailable");
 void*transport=F(behavior,0x110,void*);
 if(transport){uintptr_t vt=F(transport,0,uintptr_t),playing=vt?F((void*)vt,0x18,uintptr_t):0;
  if(!playing||(reinterpret_cast<unsigned(*)(void*)>(playing)(transport)&1u))return reject("Stop native playback before Export");}
 uint64_t name=0;
 struct Guard{uintptr_t base;uint64_t&name;~Guard(){if(name)reinterpret_cast<void(*)(void*)>(base+0xf0a290)(&name);}}guard{b,name};
 reinterpret_cast<void(*)(void*,const char*)>(b+0xf535c0)(&name,path);
 std::function<void()>completed=[](){};
 if(!arrange_export_private_dispatch(runner,&name,properties,0,44100,24,&completed))return reject("Arrange export snapshot unavailable");
 return r->state.load()!=4;
 }catch(...){std::lock_guard<std::mutex>lock(stock_arrange_mutex);if(stock_arrange_job){stock_arrange_job->error="Arrange export submission failed";stock_arrange_job->failed.store(true);stock_arrange_job->state.store(4,std::memory_order_release);}return 0;}}
extern "C" int resample_stock_arrange_prepare_mixed(uintptr_t program,const char*key,const step_event*events,unsigned count,int64_t ticks,double bpm,uint64_t epoch,uint64_t receipt,const float(*mix)[2]){try{
 if(!program||!key||!*key||strnlen(key,128)>=128||(!events&&count)||count>8192||ticks<=0||!std::isfinite(bpm)||bpm<20||bpm>999||!epoch)return 0;
 std::lock_guard<std::mutex>lock(stock_arrange_mutex);
 if(stock_arrange_job&&stock_arrange_job->state.load()==2){stock_arrange_prepare_error="Arrange export already running";return 0;}
 auto r=std::make_shared<ArrangeExportRequest>();r->program_identity=program;r->key=key;r->ticks=ticks;r->bpm=bpm;r->epoch=epoch;r->receipt=receipt;
 std::vector<unsigned>order;for(unsigned i=0;i<count;++i)order.push_back(i);std::stable_sort(order.begin(),order.end(),[&](unsigned a,unsigned b){return events[a].time<events[b].time;});
 for(auto i:order){float l=mix?mix[i][0]:1.f,right=mix?mix[i][1]:1.f;if(!std::isfinite(l)||!std::isfinite(right)||l<0||right<0||l>4||right>4)return 0;r->events.push_back(events[i]);r->event_mix.push_back({l,right});}
 int64_t last=ticks;
 for(const auto&e:r->events){if((e.type&255u)!=3||e.time<0||e.time>=ticks)return 0;int64_t gate=0;std::memcpy(&gate,e.data+24,8);if(gate<=0||gate>INT64_MAX-e.time)return 0;last=std::max(last,e.time+gate);}
 std::stable_sort(r->events.begin(),r->events.end(),[](const step_event&a,const step_event&b){return a.time<b.time;});
 long double frames=std::ceil((long double)last*44100*60/(bpm*960));
 if(!std::isfinite(frames)||frames<1||frames>44100.L*3600)return 0;
 r->body=(uint64_t)frames;r->total=r->body+44100*30;
 stock_arrange_job=r;stock_arrange_prepare_error.clear();return 1;
 }catch(...){return 0;}}
extern "C" int resample_stock_arrange_prepare(uintptr_t p,const char*k,const step_event*e,unsigned n,int64_t ticks,double bpm,uint64_t epoch,uint64_t receipt){return resample_stock_arrange_prepare_mixed(p,k,e,n,ticks,bpm,epoch,receipt,nullptr);}
extern "C" void resample_stock_arrange_cancel(void){std::lock_guard<std::mutex>lock(stock_arrange_mutex);if(stock_arrange_job)stock_arrange_job->cancel.store(true,std::memory_order_release);}
extern "C" void resample_stock_arrange_forget(void){std::lock_guard<std::mutex>lock(stock_arrange_mutex);if(stock_arrange_job&&stock_arrange_job->state.load()!=2)stock_arrange_job.reset();}
extern "C" int resample_stock_arrange_status(unsigned*percent){std::lock_guard<std::mutex>lock(stock_arrange_mutex);if(!stock_arrange_job)return 0;if(percent)*percent=stock_arrange_job->progress.load(std::memory_order_acquire);unsigned s=stock_arrange_job->state.load(std::memory_order_acquire);return s==4?-1:(int)s;}
extern "C" const char*resample_stock_arrange_error(void){static thread_local std::string error;std::lock_guard<std::mutex>lock(stock_arrange_mutex);error=stock_arrange_job&&stock_arrange_job->state.load(std::memory_order_acquire)==4?stock_arrange_job->error:stock_arrange_prepare_error;return error.c_str();}
