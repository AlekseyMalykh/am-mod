/* Native owner lifecycle with controlled native services and real WAV I/O.
 * Assignment transactions themselves are separately verified against stock. */
#define sample_record_begin fixture_record_begin
#include "src/rear_native.cc"
#undef sample_record_begin
extern "C" int sample_record_begin(const char*,const sample_record_config*);
#include <cassert>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
static const char*directory;
extern "C" int fixture_record_begin(const char*,const sample_record_config*c){return sample_record_begin(directory,c);}
static bool wake_ok=true,occupied_pad[128];
static unsigned commits,cancels;
static unsigned char copy_mem[0xd0],things_mem[0x1d0],properties_mem[0x1280],input_mem[0xc0],program_mem[16],pool_mem[16],instruments[128][0x2320],loaded[0x140];
static Session parent;
static std::vector<std::shared_ptr<Assignment>> history;
static std::vector<Session*> allocated;
static void nothing(void*){}
static void string_init(void*,const char*){}
static void command_init(void*,const uint64_t*,int,int){}
static void*instrument(void*,int pad){return pad>=0&&pad<128?instruments[pad]:nullptr;}
static int instrument_used(void*p){for(unsigned n=0;n<128;++n)if(p==instruments[n])return occupied_pad[n];return 0;}
static int stereo(void*){return 2;}
static int sample_frames(void*){return (int)sample_record_frames();}
static int submit(void*,const void*p){auto command=*static_cast<const std::shared_ptr<Assignment>*>(p);int r=perform(command.get());if(!r)history.push_back(command);return r;}
static void stub(uintptr_t offset,uintptr_t function){
 auto*p=(unsigned char*)(image+offset);
#if defined(__aarch64__)
 const uint32_t code[]={0x58000050,0xd61f0200};memcpy(p,code,sizeof code);memcpy(p+8,&function,8);__builtin___clear_cache((char*)p,(char*)p+16);
#elif defined(__x86_64__)
 const unsigned char code[]={0x48,0xb8};memcpy(p,code,2);memcpy(p+2,&function,8);p[10]=0xff;p[11]=0xe0;
#else
#error unsupported fixture architecture
#endif
}
extern "C" int resample_queue_wake(resample_queue*){return wake_ok;}
extern "C" unsigned rear_setting(unsigned,unsigned field){return field==REAR_MODE?REAR_DUAL:0;}
extern "C" unsigned rear_record_state(){return REAR_IDLE;}
extern "C" void rear_record_release(int){}
extern "C" void rear_record_stop(){}
extern "C" int rear_record_begin(const char*,unsigned,unsigned,float,uint64_t){return 0;}
extern "C" const char*rear_record_file(unsigned){return "";}
extern "C" uint64_t rear_record_frames(){return 0;}
extern "C" void pad_source_layer_sample(void*p,int layer,uintptr_t*out,uintptr_t){out[0]=!layer&&instrument_used(p)?(uintptr_t)p:0;out[1]=0;}
extern "C" void pad_assignment_release(uintptr_t,uintptr_t p[2]){p[0]=p[1]=0;}
extern "C" void rear_load_sample(void*,const uint64_t*,uintptr_t*out,uintptr_t,float){out[0]=(uintptr_t)loaded;out[1]=0;}
struct pad_resample_commit{pad_commit_context context;unsigned pad;bool applied;};
extern "C" pad_resample_commit*pad_commit_prepare(const pad_commit_context*c,const uintptr_t*,unsigned pad,int overwrite){assert(c->validate(c->user,PAD_COMMIT_APPLY));if(occupied_pad[pad]&&!overwrite)return nullptr;return new pad_resample_commit{*c,pad,false};}
extern "C" int pad_commit_apply(pad_resample_commit*c){if(!c->context.validate(c->context.user,PAD_COMMIT_APPLY))return 0;c->applied=true;occupied_pad[c->pad]=true;++commits;return 1;}
extern "C" int pad_commit_undo(pad_resample_commit*c){if(!c->context.validate(c->context.user,PAD_COMMIT_UNDO))return 0;c->applied=false;occupied_pad[c->pad]=false;return 1;}
extern "C" pad_commit_state pad_commit_status(const pad_resample_commit*c){return c->applied?PAD_COMMIT_APPLIED:PAD_COMMIT_READY;}
extern "C" int pad_commit_destroy(pad_resample_commit*c){delete c;return 1;}
static void pump(){owner_tick(&parent);independent_tick(&parent,parent.source.load());}
static void wait_group(unsigned g,unsigned state){for(unsigned n=0;n<3000;++n){pump();if(sample_record_native_group_state(g)==state)return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}fprintf(stderr,"timeout state=%u expected=%u message=%s\n",sample_record_native_group_state(g),state,rear_native_message());assert(false);}
static void feed(float synth,float left,float right){float a[64],b[64],c[64];for(unsigned n=0;n<64;++n){a[n]=synth;b[n]=left;c[n]=right;}assert(sample_record_audio_begin(64,44100));sample_record_audio_source(0,SAMPLE_RECORD_SOURCE_FX,a,a,1,1);sample_record_audio_source(2,SAMPLE_RECORD_SOURCE_FX,b,b,1,1);sample_record_audio_source(3,SAMPLE_RECORD_SOURCE_FX,c,c,1,1);sample_record_audio_commit(1,1,123);}
static uint64_t frames(unsigned g){RecordContext scope(g+1);return sample_record_frames();}
static std::string file(unsigned g){RecordContext scope(g+1);return sample_record_file(0);}
static unsigned result(){unsigned pads[3],count,to_seq;int64_t tick;uintptr_t sequence;assert(sample_record_native_result(pads,&count,&tick,&sequence,&to_seq)&&count==1);return pads[0];}
static void remember(){for(unsigned g=0;g<parent.groups.load();++g)allocated.push_back(parent.children[g].load());}
int main(int argc,char**argv){
 assert(argc==2);directory=argv[1];image=(uintptr_t)mmap(nullptr,0x7000000,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(image!=(uintptr_t)MAP_FAILED);
 stub(0x286bbe0,(uintptr_t)instrument);stub(0x2804760,(uintptr_t)instrument_used);stub(0x2941f70,(uintptr_t)stereo);stub(0x2941f80,(uintptr_t)sample_frames);stub(0xf535c0,(uintptr_t)string_init);stub(0x19c9850,(uintptr_t)command_init);stub(0xf0a290,(uintptr_t)nothing);stub(0x236f110,(uintptr_t)nothing);stub(0x19d0a00,(uintptr_t)submit);
 FIELD(copy_mem,0x78,void*)=things_mem;FIELD(copy_mem,0xc8,void*)=properties_mem;FIELD(things_mem,0xb8,void*)=program_mem;FIELD(properties_mem,0x1278,void*)=pool_mem;FIELD(loaded,0x130,void*)=pool_mem;
 for(auto&i:instruments)FIELD(i,0x2310,void*)=program_mem;
 parent.copy=copy_mem;parent.properties_input=input_mem;parent.loader=pool_mem;parent.queue=(resample_queue*)pool_mem;parent.source.store(1);session.store(&parent);
 sample_record_config config{};config.rate=44100;config.tap=SAMPLE_RECORD_SOURCE_FX;config.threshold=.1f;config.row[0]={1,0,0,4};config.row[1]={1,2,0,5};config.row[2]={1,3,0,4};
 assert(sample_record_native_start_independent(&config,0));remember();wait_group(0,SAMPLE_RECORD_WAITING);wait_group(1,SAMPLE_RECORD_WAITING);assert(sample_record_native_group_count()==2&&sample_record_native_group_rows(0)==5);
 feed(0,0,0);assert(!frames(0)&&!frames(1));feed(.1f,.2f,.15f);assert(frames(0)==64&&frames(1)==64);std::string first=file(0);
 assert(sample_record_native_stop_group(0));wait_group(0,SAMPLE_RECORD_IDLE);assert(occupied_pad[4]&&!access(first.c_str(),F_OK)&&result()==4);assert(sample_record_native_group_state(1)==SAMPLE_RECORD_RUNNING);
 feed(0,.3f,0);assert(frames(1)==128);assert(sample_record_native_resume_group(0,6,.1f));wait_group(0,SAMPLE_RECORD_WAITING);feed(0,.4f,0);assert(!frames(0)&&frames(1)==192);feed(.2f,.4f,0);assert(frames(0)==64&&frames(1)==256);
 assert(sample_record_native_stop_group(0));wait_group(0,SAMPLE_RECORD_IDLE);assert(result()==6);assert(history.size()==2);assert(!undo(history[0].get())&&!occupied_pad[4]);assert(!perform(history[0].get())&&occupied_pad[4]);
 rear_native_stop();wait_group(1,SAMPLE_RECORD_IDLE);assert(result()==5);pump();assert(!sample_record_native_group_count()&&!rear_native_busy()&&occupied_pad[5]);
 /* Global finish during Auto WAITING creates no empty file/assignment. */
 config.row[0].pad=config.row[2].pad=8;config.row[1].pad=9;assert(sample_record_native_start_independent(&config,0));remember();wait_group(0,SAMPLE_RECORD_WAITING);wait_group(1,SAMPLE_RECORD_WAITING);unsigned before=commits;std::string empty=file(0);rear_native_stop();
 for(unsigned n=0;n<3000&&sample_record_native_group_count();++n){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(!sample_record_native_group_count()&&commits==before&&access(empty.c_str(),F_OK));
 /* Source/project invalidation retains the completed WAV for recovery. */
 assert(sample_record_native_start_independent(&config,0));remember();wait_group(0,SAMPLE_RECORD_WAITING);wait_group(1,SAMPLE_RECORD_WAITING);feed(.2f,.2f,.2f);std::string recovery=file(0);parent.epoch.fetch_add(1);rear_native_stop();
 for(unsigned n=0;n<3000&&sample_record_native_group_count();++n){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(!sample_record_native_group_count()&&!access(recovery.c_str(),F_OK));
 assert(commits==before);history.clear();for(auto*c:allocated)delete c;session.store(nullptr);munmap((void*)image,0x7000000);(void)cancels;
 puts("PASS independent native owner: stop/save one pad, shared-source group, others continue, re-arm with threshold, old Undo after re-arm, global save, empty waiting cleanup, project-change WAV recovery");return 0;
}
