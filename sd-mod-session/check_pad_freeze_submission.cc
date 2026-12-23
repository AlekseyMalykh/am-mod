#include "src/pad_freeze_native.h"
#include "src/arrange_export_private.h"
#include <cassert>
#include <unistd.h>
#include <sys/stat.h>
#include <cstring>
#include <cstdio>
#include <fstream>
extern "C" {
void check_freeze_submission_init(const char*,uintptr_t*,void**,void**);
void check_freeze_submission_native_settings(const char*);unsigned check_freeze_submission_settings_count(void);
void check_freeze_submission_native_route(const char*);
uintptr_t check_freeze_submission_program(void);
void check_freeze_submission_path(const char*),check_freeze_submission_restored(void);
unsigned stock_callback_release(int),stock_callback_invoke(void);
int resample_fast_native_ready(uintptr_t){return 1;}
int resample_fast_native_arm(void*,unsigned,const char*){return 0;}
int resample_fast_native_prepare_import(const char*){return 0;}
const char*resample_fast_native_error(){return nullptr;}
int resample_fault_install(uintptr_t){return 1;}
void resample_fault_stage(unsigned){}
}
static void*services;
static std::shared_ptr<ArrangeExportRequest>private_request;
static unsigned stems_request,stems_finished;
extern "C" int mixer_stems_armed(void){return stems_request;}
extern "C" unsigned mixer_stems_finished(void){return stems_finished;}
static void write_valid_wav(const std::string&path,unsigned frames){
 std::ofstream f(path,std::ios::binary);auto le=[&](unsigned v,unsigned n){while(n--){f.put((char)v);v>>=8;}};
 f.write("RIFF",4);le(36+frames*6,4);f.write("WAVEfmt ",8);le(16,4);le(1,2);le(2,2);le(44100,4);le(264600,4);le(6,2);le(24,2);f.write("data",4);le(frames*6,4);for(unsigned n=0;n<frames*6;++n)f.put(0);assert(f.good());
}
bool arrange_export_private_arm(void*s,const std::shared_ptr<ArrangeExportRequest>&r){assert(s==services&&r);private_request=r;return true;}
void arrange_export_private_disarm(const std::shared_ptr<ArrangeExportRequest>&r){if(private_request==r)private_request.reset();}
extern "C" uint64_t pt_epoch(void){return 7;}
extern "C" uint64_t pt_serial(void){return 11;}
static unsigned armed,completed;static int invoked;
bool pad_freeze_native_arm(void*s,const std::shared_ptr<PadFreezeRequest>&r){assert(s==services&&r);++armed;return true;}
static void done(void*user,int value){assert(user==&completed);++completed;invoked=value;}
int main(int argc,char**argv){
 assert(argc==2);uintptr_t base;void*mode;check_freeze_submission_init(argv[1],&base,&mode,&services);
 check_freeze_submission_native_route(argv[1]);
 char path[]="/tmp/Freeze-submission-XXXXXX.wav";int fd=mkstemps(path,4);assert(fd>=0&&!close(fd));
 auto r=std::make_shared<PadFreezeRequest>();r->key="program";r->path=path;
 std::string scratch=std::string(path,strlen(path)-4)+"-native.wav";check_freeze_submission_path(scratch.c_str());
 for(unsigned n=0;n<3;++n){
  assert(resample_stock_freeze_start(base,mode,r,done,&completed));check_freeze_submission_restored();
  assert(armed==n+1&&completed==n);struct stat st{};assert(!stat(scratch.c_str(),&st)&&st.st_size==7);
  if(n==1){assert(stock_callback_release(0)==0&&completed==n+1&&!invoked);}
  else{assert(stock_callback_invoke()==0&&completed==n+1&&invoked);assert(stock_callback_release(0)==0&&completed==n+1);}
  assert(stat(scratch.c_str(),&st)&&!stat(path,&st)&&!st.st_size);
 }
 check_freeze_submission_native_settings(argv[1]);
 assert(resample_stock_freeze_start(base,mode,r,done,&completed));
 assert(check_freeze_submission_settings_count()==1&&armed==4&&completed==3);
 assert(stock_callback_invoke()==0&&completed==4&&invoked);assert(stock_callback_release(0)==0);
 check_freeze_submission_restored();struct stat st_result{};assert(stat(scratch.c_str(),&st_result)&&!stat(path,&st_result));
 assert(!unlink(path));puts("PASS Pads Freeze submission: actual native Seq export settings through task submission, despite empty selected H16 and unopened Resample UI, private path/rate/depth, mode scratch/destination restored, no native Assign callback, exactly-once completion and Cancel cleanup, durable WAV retained; task boundary controlled");
 step_event e{};e.type=3;e.data[32]=60;e.data[34]=100;int64_t gate=120;memcpy(e.data+24,&gate,8);
 uintptr_t program=check_freeze_submission_program();
 assert(!resample_stock_arrange_prepare(program,"program",&e,1,960,120,0,11));
 e.type=4;assert(!resample_stock_arrange_prepare(program,"program",&e,1,960,120,7,11));e.type=3;
 assert(resample_stock_arrange_prepare(program,"program",&e,1,960,120,7,10));
 assert(!resample_stock_arrange_submit(base,mode,path)&&resample_stock_arrange_status(nullptr)==-1&&!private_request);
 for(unsigned scenario=0;scenario<3;++scenario){
  assert(resample_stock_arrange_prepare(program,"program",&e,1,960,120,7,11));check_freeze_submission_path(path);
  assert(resample_stock_arrange_submit(base,mode,path)&&private_request&&resample_stock_arrange_status(nullptr)==2);
  assert(!resample_stock_arrange_prepare(program,"program",&e,1,960,120,7,11));
  assert(private_request->events.size()==1&&private_request->events[0].type==3);
  if(scenario==0){assert(stock_callback_release(0)==0);}
  else {if(scenario==1)resample_stock_arrange_cancel();assert(stock_callback_invoke()==0);assert(stock_callback_release(0)==0);}
  assert(resample_stock_arrange_status(nullptr)==-1&&!private_request); // Controlled writer emits scratch, never report a valid WAV.
  resample_stock_arrange_forget();assert(!resample_stock_arrange_status(nullptr));assert(!unlink(path));
 }
 puts("PASS private Arrange/Freeze submission with read-only selected user Seq128: actual native settings do not write it; stale snapshot/type4 rejected, private source snapshot, cancel/early disposal/broken WAV refused, retry; task boundary controlled");
 for(unsigned which=0;which<3;++which){
  stems_request=which==2;
  assert(resample_stock_arrange_prepare(program,"program",&e,1,960,120,7,11));check_freeze_submission_path(path);
  assert(resample_stock_arrange_submit(base,mode,path)&&private_request);
  std::string actual=path,folder;
  if(which==1){actual=std::string(path,strlen(path)-4)+"-Track-1.wav";private_request->actual_path=actual;}
  if(which==2){char temp[]="/tmp/Arrange-export-stems-XXXXXX";assert(mkdtemp(temp));folder=temp;private_request->stem_folder=folder;actual=folder+"/"+folder.substr(folder.find_last_of('/')+1)+"_Master.wav";assert(private_request->stems);++stems_finished;}
  write_valid_wav(actual,44100);private_request->written.store(44100);private_request->closed.store(true,std::memory_order_release);
  assert(stock_callback_invoke()==0&&resample_stock_arrange_status(nullptr)==3&&!private_request);
  assert(stock_callback_release(0)==0);resample_stock_arrange_forget();assert(!unlink(path));
  if(which==1)assert(!unlink(actual.c_str()));
  if(which==2){assert(!unlink(actual.c_str())&&!rmdir(folder.c_str()));}
 }
 step_event mixed_events[2]={e,e};mixed_events[0].time=480;float mixed_gains[2][2]={{.25f,.75f},{.5f,.1f}};
 assert(resample_stock_arrange_prepare_mixed(program,"program",mixed_events,2,960,120,7,11,mixed_gains));check_freeze_submission_path(path);
 assert(resample_stock_arrange_submit(base,mode,path)&&private_request&&private_request->events[0].time==0&&private_request->event_mix[0][0]==.5f&&private_request->events[1].time==480&&private_request->event_mix[1][0]==.25f);
 mixed_gains[1][0]=1;assert(private_request->event_mix[0][0]==.5f);assert(stock_callback_release(0)==0);resample_stock_arrange_forget();assert(!unlink(path));
 puts("PASS export row mix: gain snapshot immutable, unsorted event/gain pairs sorted together, original MIDI velocity retained");
 puts("PASS private Arrange completion: exact PCM24 WAV accepted, silent song valid, native sibling captured safely, Stems validates relocated Master after all writers finish; original Song exporter unchanged");
}
