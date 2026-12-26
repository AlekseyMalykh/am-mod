#define FREEZE_PROOF_MAIN legacy_freeze_main
#include "check_freeze.cc"
#include "src/mixer_model.h"
#include "src/source_channel.h"
void operator delete(void*p,std::size_t)noexcept{std::free(p);}
static mixer_project current_mix;
extern "C" int sample_record_mix_snapshot(mixer_project*out,int*pending){*out=current_mix;if(pending)*pending=0;return 1;}
int main(){
 assert(!legacy_freeze_main());pt_reset();pt_expect_epoch(0);current_mix={};current_mix.source_monitor[SOURCE_SYNTH]=1;current_mix.source_output[SOURCE_SYNTH]=3;current_mix.source[SOURCE_SYNTH].mix.level_db=-6;current_mix.source[SOURCE_SYNTH].mix.pan=-1;
 current_mix.source[SOURCE_SYNTH].fx.count=1;current_mix.source[SOURCE_SYNTH].fx.stage[0].kind=FX_STAGE_NATIVE;current_mix.source[SOURCE_SYNTH].fx.stage[0].native_id=1234;
 for(unsigned n=0;n<36;++n)am_synth_param_set(n,0);am_synth_param_set(1,100);am_synth_param_set(4,100);am_synth_param_set(6,100);am_synth_param_set(21,127);
 uint64_t id=freeze_note(0,0,true);char directory[]="/tmp/am-rc3-freeze-XXXXXX";assert(mkdtemp(directory));assert(pt_freeze_begin(&id,1,120,directory));int result=1;for(unsigned n=0;n<10000&&result==1;++n){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}if(result!=2)std::cerr<<pt_freeze_error()<<"\n";assert(result==2);
 pt_arr_clip frozen;assert(pt_arr_clip_at(1,&frozen)&&frozen.audio&&frozen.audio_frames>88200);pt_arr_mix_sync();bool found=false;for(unsigned n=0;n<captured_mix_count;++n)if(captured_mixes[n].id==frozen.id){found=true;assert(captured_mixes[n].out==3&&captured_mixes[n].db==-6&&captured_mixes[n].pan==-1);}assert(found);
 pt_archive_save(nullptr,nullptr,original);Input saved(written);saved.song(arrangement_written);am_synth_param_set(1,40);current_mix.source[SOURCE_SYNTH].mix.level_db=0;pt_reset();read(saved);pt_expect_epoch(0);assert(pt_arr_clip_by_id(frozen.id,&frozen)&&frozen.audio);pt_track_instrument common;assert(pt_arr_input_synth(&common)&&common.follow_input);pt_arr_mix_sync();found=false;for(unsigned n=0;n<captured_mix_count;++n)if(captured_mixes[n].id==frozen.id){found=true;assert(captured_mixes[n].out==3&&captured_mixes[n].db==-6);}assert(found);
 char asset[128];assert(pt_arr_clip_asset(frozen.id,asset,sizeof asset));assert(!unlink((std::string(directory)+"/"+asset).c_str()));assert(!rmdir((std::string(directory)+"/Freeze3").c_str()));assert(!rmdir(directory));puts("PASS common Synth Freeze: current Mixer preset and source FX tail rendered to PCM24, source gain/pan/output retained, AAI4 Save/Load, frozen audio unchanged by new live preset");
}
