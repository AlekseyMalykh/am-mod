#define FREEZE_PROOF_MAIN existing_freeze_main
#include "check_freeze.cc"
#undef FREEZE_PROOF_MAIN
#include "src/pad_freeze_native.h"
extern "C" void check_pad_freeze_loop_init(const char*,uintptr_t*,void**);
extern "C" void check_pad_freeze_loop(unsigned);
extern "C" void check_pad_native_expect_unmixed(unsigned);
extern "C" int arrange_audio_player_clip_gain(uint64_t,float*l,float*r){*l=.5f;*r=.75f;return 1;}
static unsigned scenario,submitted;
static void*services;
int rear_pad_freeze_submit(const std::shared_ptr<PadFreezeRequest>&r){
 assert(r&&r->requested.load());++submitted;
 assert(pad_freeze_native_arm(services,r));r->submitted.store(true);check_pad_freeze_loop(scenario);pad_freeze_native_complete(r,true);r->released.store(true);return 2;
}
static uint64_t pads_note(){
 int mapping[128];for(int n=0;n<128;++n)mapping[n]=n;
 step_event notes[2]{};for(unsigned n=0;n<2;++n){auto&e=notes[n];e.time=n*480;e.type=3;e.data[32]=60;e.data[34]=100;float velocity=.75f;int64_t gate=240;std::memcpy(e.data,&velocity,4);std::memcpy(e.data+24,&gate,8);}
 pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0;assert(pt_arr_record_pads(0,0,960,notes,2,"program",mapping,pt_epoch(),a.revision,&id));return id;
}
/* UI submits a request; fixture executes the production native loop in this
 * thread. Native task submission/model queue is checked separately. */
static int drive(){for(unsigned n=0;n<10000;++n){
 int r=pt_freeze_poll(nullptr);if(r!=1)return r;std::this_thread::sleep_for(std::chrono::milliseconds(1));}return -9;}
int main(int argc,char**argv){
 assert(argc==2);assert(!existing_freeze_main());uintptr_t image=0;check_pad_freeze_loop_init(argv[1],&image,&services);check_pad_native_expect_unmixed(1);
 char directory[]="/tmp/pad-freeze-store-XXXXXX";assert(mkdtemp(directory));
 for(unsigned mode:{0u,2u,1u,0u}){
  pt_reset();pt_expect_epoch(0);auto id=pads_note();auto receipt=pt_serial();scenario=mode;unsigned before=submitted;
  assert(pt_freeze_begin(&id,1,120,directory));
  // The actual backend is armed once the worker has created its owned WAV.
  // Interpose arm below in the submit fixture rather than live model mutation.
  if(mode==1)pt_freeze_cancel();
  int result=drive();if(result!=2&&mode==0)std::cerr<<pt_freeze_error()<<"\n";
  pt_arr_clip source;assert(pt_arr_clip_by_id(id,&source));pt_arrangement a;assert(pt_arr_info(&a));
  if(!mode){assert(result==2&&submitted==before+1&&pt_serial()==receipt+1&&source.muted&&a.clips==2);
   pt_arr_clip audio;assert(pt_arr_clip_at(1,&audio)&&audio.audio&&audio.audio_frames==22050);
   char asset[128];assert(pt_arr_clip_asset(audio.id,asset,sizeof asset));auto file=std::string(directory)+"/"+asset;
   assert(pt_history(-1)&&pt_arr_clip_by_id(id,&source)&&!source.muted&&pt_history(1));
   pt_audio_edit edited{};assert(pt_arr_audio_parameters(audio.id,&edited));edited.first=100;edited.end=20000;edited.span=480;edited.pitch=1200;edited.fade_in=200;
   assert(pt_arr_info(&a)&&pt_arr_set_audio_parameters(audio.id,&edited,40,400,120,a.revision));
   assert(pt_arr_clip_by_id(id,&source)&&source.muted&&source.length==960);
   assert(pt_history(-1)&&pt_arr_audio_parameters(audio.id,&edited)&&edited.pitch==0);
   assert(pt_history(-1)&&pt_arr_clip_by_id(id,&source)&&!source.muted&&source.length==960);
   assert(pt_history(1)&&pt_arr_clip_by_id(id,&source)&&source.muted);
   assert(pt_history(1)&&pt_arr_audio_parameters(audio.id,&edited)&&edited.pitch==1200);
   unlink(file.c_str());
  }else assert(result==-1&&pt_serial()==receipt&&!source.muted&&a.clips==1);
 }
 pt_reset();pt_expect_epoch(0);uint64_t batch[2]={pads_note(),pads_note()};
 pt_arr_clip second;assert(pt_arr_clip_by_id(batch[1],&second)&&pt_arr_move(batch[1],second.track,480));
 scenario=0;unsigned before=submitted;auto receipt=pt_serial();assert(pt_freeze_begin(batch,2,120,directory));
 bool saw_second=false,saw_register=false;int result=1;
 for(unsigned n=0;n<10000&&result==1;++n){
  pt_freeze_view view{};assert(pt_freeze_status(&view)&&view.total==2&&view.part>=1&&view.part<=2&&view.percent<100);
  saw_second|=view.part==2;saw_register|=view.stage>=2;
  result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));
 }
 assert(result==2&&submitted==before+2&&saw_second&&saw_register&&pt_serial()==receipt+1);
 pt_arrangement batch_song;assert(pt_arr_info(&batch_song)&&batch_song.clips==4);
 for(unsigned n=0;n<batch_song.clips;++n){pt_arr_clip clip;assert(pt_arr_clip_at(n,&clip));if(clip.audio){char asset[128];assert(pt_arr_clip_asset(clip.id,asset,sizeof asset));assert(!unlink((std::string(directory)+"/"+asset).c_str()));}}
 assert(!pt_freeze_busy());pt_freeze_view idle{};assert(!pt_freeze_status(&idle));
 puts("PASS Freeze batch Store: overlapping pad selections, two isolated sequential native renders, part 1/2 and 2/2, resource stage, no premature 100%, single final Undo commit");
 assert(!rmdir((std::string(directory)+"/Freeze3").c_str()));assert(!rmdir(directory));
 puts("PASS Pads Freeze Store integration: selected MIDI to actual native resample loop, validated WAV, resources fixture, separate audio + muted original in one Undo, Cancel/NaN/retry leave arrangement and files intact; native DSP controlled");
}
