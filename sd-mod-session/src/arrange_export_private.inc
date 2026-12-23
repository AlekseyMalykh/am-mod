/* Included by resample_fast_native.cc. The native task owns this copied
 * Engine/Track, mixer and writer. No Sequence index, EventList or Song edit. */
namespace {
std::mutex arrange_export_mutex;
std::shared_ptr<ArrangeExportRequest>arrange_export_armed;
void*arrange_export_services=nullptr;
struct PrivateArrangeExport {
 std::shared_ptr<ArrangeExportRequest>request;uintptr_t image;
 am_pattern::ArrangePadBackend row_mix;void*previous_mix=nullptr;
 void*context,*engine,*program=nullptr,*track=nullptr,*writer=nullptr;const void*admitted=nullptr;
 unsigned block=0,count=0;size_t next=0;uint64_t emitted=0;bool ready=false,mixed=false,forwarding=false;
 resample_fast_tail tail{};
 PrivateArrangeExport(uintptr_t b,void*c,void*e,const std::shared_ptr<ArrangeExportRequest>&r):request(r),image(b),context(c),engine(e){previous_mix=am_arrange_pad_observer_enter(&row_mix);}
 ~PrivateArrangeExport(){row_mix.capture_external_end();am_arrange_pad_observer_leave(previous_mix);}
 void fail(const char*why){request->error=why;request->failed.store(true,std::memory_order_release);__atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);}
 void prepare(){
  void*things=F(engine,0x3c0,void*);program=things?F(things,0xb8,void*):nullptr;
  track=things?F(things,0x140,void*):nullptr;writer=F(context,0xa38,void*);void*configuration=F(context,0x88,void*);
  const char*actual=writer?F(writer,0xd8,const char*):nullptr;if(actual&&strnlen(actual,4096)<4096)request->actual_path=actual;
  block=configuration?F(configuration,0xa8,unsigned):0;const char*key=program?F(program,0xdc8,const char*):nullptr;
  if(!track||!program||F(track,0xbb8,void*)!=program||!key||request->key!=key||!writer||!block||block>8192||F(context,0x398,unsigned)!=request->rate||request->cancel.load())throw std::runtime_error("Arrange export copied source changed or unavailable");
  if(!resample_fast_tail_init(&tail,request->body,request->rate/2,request->total,1e-7f))throw std::runtime_error("Arrange export duration unavailable");
  F(context,0x9f0,uint64_t)=0;F(context,0x9f8,uint64_t)=request->total;F(context,0xa00,uint64_t)=request->total;
  ready=true;
 }
 void frame(void*clock){
  if(!ready||request->failed.load())return;
  if(request->cancel.load()){fail("Arrange export cancelled");return;}
  mixed=false;count=(unsigned)std::min<uint64_t>(block,request->total-emitted);
  void*music=F(engine,0x788,void*);
  if(!music){fail("Arrange export music clock unavailable");return;}
  // The copied clock alone follows Arrange tempo. The user's clock is untouched.
  reinterpret_cast<void(*)(void*,double)>(image+0x2142f90)(music,request->bpm);
  reinterpret_cast<void(*)(void*,void*)>(image+0x2114c00)(engine,clock);
  reinterpret_cast<void(*)(void*,double)>(image+0x2142f90)(music,request->bpm);
  while(next<request->events.size()){
   const auto&e=request->events[next];long double at=(long double)e.time*request->rate*60/(request->bpm*960);
   auto frame=(uint64_t)std::ceil(at-1e-8L);if(frame>=emitted+block)break;
   unsigned offset=frame>emitted?(unsigned)(frame-emitted):0;
   admitted=&e;
   const auto mix=next<request->event_mix.size()?request->event_mix[next]:std::array<float,2>{1.f,1.f};
   if(!row_mix.capture_external(reinterpret_cast<uintptr_t>(program),mix[0],mix[1]))throw std::runtime_error("Arrange export voice capture unavailable");
   try{reinterpret_cast<void(*)(void*,int64_t,uintptr_t,void*,const void*)>(image+0x211a230)(engine,e.time,offset,track,&e);}catch(...){row_mix.capture_external_end();throw;}
   row_mix.capture_external_end();
   admitted=nullptr;++next;
  }
  unsigned char position[88]={};double ppq=double(emitted)*request->bpm/(60*request->rate),seconds=double(emitted)/request->rate,bar=std::floor(ppq/4)*4;
  int four=4;int64_t sample=(int64_t)emitted;std::memcpy(position,&request->bpm,8);std::memcpy(position+8,&four,4);std::memcpy(position+12,&four,4);std::memcpy(position+16,&sample,8);std::memcpy(position+24,&seconds,8);std::memcpy(position+40,&ppq,8);std::memcpy(position+48,&bar,8);position[60]=1;std::memcpy(clock,position,sizeof position);
 }
 void mix(const float*l,const float*r,unsigned frames,int clear,int valid){
  if(mixed||!ready||request->failed.load())return;
  mixed=true;
  if(!valid||!l||!r||frames!=block){fail("Arrange export Mixer did not produce the full block");return;}
  static const float zero[8192]={};uint64_t before=tail.scanned;
  unsigned status=resample_fast_tail_scan(&tail,clear?zero:l,clear?zero:r,count);
  if(status==RFT_QUIET){count=(unsigned)(tail.scanned-before);F(context,0x9f8,uint64_t)=frames;}
  else if(status!=RFT_MORE){fail(status==RFT_NEEDS_MORE_ROOM?"Arrange export tail exceeds 30 seconds":"Arrange export contains invalid PCM");return;}
  emitted+=count;request->written.store(emitted,std::memory_order_release);request->progress.store((unsigned)std::min<uint64_t>(99,emitted*100/request->total),std::memory_order_release);
 }
};
thread_local std::unique_ptr<PrivateArrangeExport>arrange_export_run;
}
bool arrange_export_private_arm(void*services,const std::shared_ptr<ArrangeExportRequest>&r){
 if(!services||!r||!r->body||r->total<=r->body)return false;
 std::lock_guard<std::mutex>lock(arrange_export_mutex);if(arrange_export_armed)return false;
 arrange_export_services=services;arrange_export_armed=r;return true;
}
void arrange_export_private_disarm(const std::shared_ptr<ArrangeExportRequest>&r){
 std::lock_guard<std::mutex>lock(arrange_export_mutex);if(arrange_export_armed==r){arrange_export_armed.reset();arrange_export_services=nullptr;}
}
extern "C" int am_arrange_export_private_active(void){return arrange_export_run?1:0;}
extern "C" int am_arrange_export_private_input(void*engine,const void*event){
 if(!arrange_export_run||arrange_export_run->engine!=engine)return 0;
 return event&&event==arrange_export_run->admitted?1:-1;
}
extern "C" void am_arrange_export_private_forward(void*engine,const void*event,int begin){
 if(arrange_export_run&&arrange_export_run->engine==engine&&event==arrange_export_run->admitted)arrange_export_run->forwarding=begin!=0;
}
extern "C" int am_arrange_export_private_dispatch(void*engine,const void*event){
 if(!arrange_export_run||arrange_export_run->engine!=engine)return 0;
 /* Sequence input copies the admitted value before calling dispatch. Scope
  * the permission to that synchronous invocation, not its stack address. */
 return event&&arrange_export_run->forwarding?1:-1;
}
extern "C" int am_arrange_export_private_prepare(uintptr_t image,void*context,void*engine,int after){try{
 if(!after){std::shared_ptr<ArrangeExportRequest>r;{
   std::lock_guard<std::mutex>lock(arrange_export_mutex);
   if(arrange_export_armed&&arrange_export_services&&F(arrange_export_services,0x5c0,void*)==engine){r=arrange_export_armed;arrange_export_armed.reset();arrange_export_services=nullptr;}
  }if(!r)return 0;arrange_export_run.reset(new PrivateArrangeExport(image,context,engine,r));return 1;
 }
 if(!arrange_export_run||arrange_export_run->context!=context||arrange_export_run->engine!=engine)return 0;
 arrange_export_run->prepare();return 1;
 }catch(const std::exception&e){if(arrange_export_run)arrange_export_run->fail(e.what());else __atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);return 1;}catch(...){if(arrange_export_run)arrange_export_run->fail("Arrange export preparation failed");else __atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);return 1;}}
extern "C" int am_arrange_export_private_frame(void*engine,void*clock){if(!arrange_export_run||arrange_export_run->engine!=engine)return 0;try{arrange_export_run->frame(clock);}catch(...){arrange_export_run->fail("Arrange export scheduling failed");}return 1;}
extern "C" int am_arrange_export_private_mix(const float*l,const float*r,unsigned frames,int clear,int valid){if(!arrange_export_run)return 0;try{arrange_export_run->mix(l,r,frames,clear,valid);}catch(...){arrange_export_run->fail("Arrange export PCM failed");}return 1;}
extern "C" unsigned am_arrange_export_private_count(unsigned frames){return arrange_export_run?std::min(frames,arrange_export_run->count):frames;}
extern "C" void am_arrange_export_private_close(void*writer){
 if(!arrange_export_run||arrange_export_run->writer!=writer)return;
 auto&r=*arrange_export_run;bool complete=r.ready&&!r.request->failed.load()&&!r.request->cancel.load()&&!__atomic_load_n((unsigned char*)r.context+0xa18,__ATOMIC_ACQUIRE)&&r.tail.state==RFT_QUIET&&r.emitted>=r.request->body;
 if(!complete&&!r.request->failed.load())r.fail("Arrange export did not finish");
#ifdef MPC_MIXER_LIVE
 if(r.request->stems&&mixer_stems_last_folder){const char*folder=mixer_stems_last_folder();if(folder&&strnlen(folder,4096)<4096)r.request->stem_folder=folder;}
#endif
 r.request->closed.store(complete,std::memory_order_release);arrange_export_run.reset();
}
