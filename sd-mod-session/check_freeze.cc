#define main pattern_fixture_main
#include "check_pattern_tools.cc"
#undef main
#include "src/freeze_resources.h"
#include "src/synth.h"
#include "src/arrange_audio_window.h"
#include <cmath>
#include <thread>
#include <chrono>
// Explicit delayed native-FX fixture: an echo returns well after a silent gap.
struct fx_program {uint64_t frame=0;};
extern "C" fx_program*fx_program_prepare(const fx_chain_config*c,double rate,const fx_backend*){assert(c&&c->count==1&&c->stage[0].native_id==1234&&rate==44100);return new fx_program;}
extern "C" void fx_program_process(fx_program*p,float*pcm,size_t n){for(size_t i=0;i<n;++i)if(p->frame+i==88200)pcm[2*i]=pcm[2*i+1]=.125f;p->frame+=n;}
extern "C" void fx_program_destroy(fx_program*p){delete p;}
static int resources;
extern "C" int rear_freeze_resources_begin(const char*const*paths,const uint64_t*frames,unsigned count,uint64_t epoch){
 assert(paths&&frames&&count&&epoch==pt_epoch());for(unsigned n=0;n<count;++n){struct stat s;assert(!stat(paths[n],&s)&&s.st_size==off_t(44+frames[n]*6));}resources=2;return 1;
}
extern "C" int rear_freeze_resources_poll(void){return resources;}
extern "C" int rear_freeze_resources_finish(int commit){resources=commit?3:-1;return 1;}
extern "C" const char*rear_freeze_resources_error(void){return "fixture rollback";}
static uint64_t freeze_note(int64_t start,uint64_t row=0,bool common=false){
 pt_track_instrument synth{};synth.synth=1;synth.follow_input=common;synth.parameters[1]=100;synth.parameters[4]=100;synth.parameters[6]=100;synth.parameters[21]=127;
 step_event e{};e.type=3;e.data[32]=127;e.data[34]=100;float velocity=.5f;std::memcpy(e.data,&velocity,4);int64_t duration=240;std::memcpy(e.data+24,&duration,8);
 pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0;
 assert(pt_arr_record_synth_setup(row,start,960,&e,1,"program",127,&synth,pt_epoch(),a.revision,&id));return id;
}
#ifndef FREEZE_PROOF_MAIN
#define FREEZE_PROOF_MAIN main
#endif
int FREEZE_PROOF_MAIN(){
 pt_init(reinterpret_cast<std::uintptr_t>(writer)-0x1d27d90);pt_reset();pt_expect_epoch(0);synth_binding_probe=1;
 uint64_t ids[2]={freeze_note(0),freeze_note(1920)};pt_arr_clip originals[2];for(unsigned n=0;n<2;++n)assert(pt_arr_clip_by_id(ids[n],originals+n));
 pt_arr_audio_take takes[2]{};for(unsigned n=0;n<2;++n){takes[n].start=originals[n].start;takes[n].length=1200;takes[n].frames=27563;takes[n].rate=44100;takes[n].bpm=120;std::snprintf(takes[n].asset,128,"Freeze-model-%u.wav",n);}
 auto receipt=pt_serial();takes[1].rate=48000;assert(!pt_arr_freeze_commit(ids,takes,2,pt_epoch(),receipt)&&pt_serial()==receipt);takes[1].rate=44100;
 assert(!pt_arr_freeze_commit(ids,takes,2,pt_epoch(),receipt-1)&&pt_serial()==receipt);
 assert(pt_arr_freeze_commit(ids,takes,2,pt_epoch(),receipt)&&pt_serial()==receipt+1);
 pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==4);pt_arr_clip frozen[2];
 for(unsigned n=0;n<2;++n){pt_arr_clip c;assert(pt_arr_clip_by_id(ids[n],&c)&&c.muted&&!c.frozen&&c.pattern==originals[n].pattern);assert(pt_arr_clip_at(2+n,frozen+n)&&frozen[n].audio&&!frozen[n].frozen&&frozen[n].track!=c.track);}
 uint64_t gates[512];unsigned gate_count=0;assert(pt_arr_playback_gates(pt_epoch(),gates,&gate_count));for(unsigned n=0;n<gate_count;++n)assert(gates[n]!=ids[0]&&gates[n]!=ids[1]);
 assert(originals[0].instrument);
 auto synth_id=originals[0].instrument;
 assert(pt_arr_synth_frozen(synth_id,pt_epoch())&&pt_arr_synth_muted(synth_id,pt_epoch()));
 assert(pt_history(-1)&&!pt_arr_synth_frozen(synth_id,pt_epoch()));
 assert(pt_history(1)&&pt_arr_synth_frozen(synth_id,pt_epoch()));
 assert(pt_arr_clips_mute(ids,1,0)&&!pt_arr_synth_frozen(synth_id,pt_epoch()));
 assert(pt_history(-1)&&pt_arr_synth_frozen(synth_id,pt_epoch()));
 assert(pt_arr_remove(frozen[0].id)&&!pt_arr_synth_frozen(synth_id,pt_epoch()));
 assert(pt_history(-1)&&pt_arr_synth_frozen(synth_id,pt_epoch()));
 puts("PASS independent Freeze sleep eligibility, Undo/Redo, MIDI unmute and WAV removal");
 assert(pt_arr_move(frozen[0].id,frozen[0].track,240));assert(pt_arr_resize(frozen[0].id,960));uint64_t chopped=0;assert(pt_arr_cut(frozen[0].id,720,&chopped));pt_arr_clip right;assert(pt_arr_clip_by_id(chopped,&right)&&right.audio&&right.offset==480&&right.start==720&&right.length==480);
 assert(pt_arr_clip_by_id(ids[0],originals)&&originals[0].start==0&&originals[0].length==960&&originals[0].muted);
 pt_archive_save(nullptr,nullptr,original);Input saved(written);saved.song(arrangement_written);
 assert(pt_history(-1)&&pt_history(1));pt_reset();read(saved);pt_expect_epoch(0);assert(pt_arr_info(&a)&&a.clips==5&&pt_arr_clip_by_id(chopped,&right)&&right.offset==480);
 assert(pt_arr_remove(frozen[0].id)&&pt_arr_clip_by_id(ids[0],originals)&&originals[0].muted&&pt_history(-1));
 assert(pt_arr_clips_mute(ids,1,0)&&pt_arr_clip_by_id(ids[0],originals)&&!originals[0].muted);
 puts("PASS Freeze Store: separate audio tracks, muted original MIDI, live gates prevent double notes, independent move/resize/Chop, audio deletion preserves MIDI mute, archive and Undo/Redo.");
 // Real builtin DSP and WAV writer, with an explicit native-pool fixture.
 char directory[]="/tmp/am-freeze-XXXXXX";assert(mkdtemp(directory));pt_reset();pt_expect_epoch(0);ids[0]=freeze_note(0);receipt=pt_serial();
 assert(pt_freeze_begin(ids,1,120,directory));int result=1;
 for(unsigned wait=0;wait<10000&&result==1;++wait){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}
 if(result!=2)std::cerr<<"Freeze error: "<<pt_freeze_error()<<"\n";
 assert(result==2&&pt_serial()==receipt+1);
 assert(pt_arr_clip_at(1,frozen)&&frozen[0].audio);char asset[128];assert(pt_arr_clip_asset(frozen[0].id,asset,sizeof asset));std::string file=std::string(directory)+"/"+asset;
 std::ifstream wav(file,std::ios::binary);unsigned char h[44];wav.read((char*)h,44);assert(wav&&std::memcmp(h,"RIFF",4)==0&&h[20]==1&&h[22]==2&&h[34]==24);bool audible=false;char block[4096];while(wav.read(block,sizeof block)||wav.gcount())for(std::streamsize n=0;n<wav.gcount();++n)audible|=block[n]!=0;assert(audible);wav.close();
 arrange_audio_window window[512];uint64_t check=0;assert(pt_arr_audio_windows_all(0,0,window,512,&check)==1&&window[0].first==0&&window[0].end==frozen[0].audio_frames&&!window[0].frozen);
 assert(pt_history(-1));
 // Cancellation and project changes publish no replacement or partial mute.
 receipt=pt_serial();assert(pt_freeze_begin(ids,1,120,directory));pt_freeze_cancel();result=1;for(unsigned wait=0;wait<10000&&result==1;++wait){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(result==-1&&pt_serial()==receipt);
 unlink(file.c_str());
 // A nonlinear source range cannot yet be represented by ordinary audio trims.
 pt_reset();pt_expect_epoch(0);ids[0]=freeze_note(960);
 am_arrange_tempo_point tempo[2]={{0,90,AM_TEMPO_LINEAR},{1920,180,AM_TEMPO_STEP}};
 assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));receipt=pt_serial();
 assert(!pt_freeze_begin(ids,1,120,directory)&&pt_serial()==receipt);
 // Delayed FX must not be discarded by the first 100 ms of silence.
 pt_reset();pt_expect_epoch(0);ids[0]=freeze_note(0);am_synth_channel channels[8]{};uint64_t generation=0;assert(pt_arr_synth_channels(channels,8,&generation)==1);
 channels[0].fx.count=1;channels[0].fx.stage[0].kind=FX_STAGE_NATIVE;channels[0].fx.stage[0].native_id=1234;assert(pt_arr_set_synth_channel(channels,generation,pt_serial()));
 assert(pt_freeze_begin(ids,1,120,directory));result=1;
 for(unsigned wait=0;wait<10000&&result==1;++wait){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(result==2&&pt_arr_clip_at(1,frozen)&&frozen[0].audio_frames>88200&&frozen[0].audio_frames<44100*3);
 assert(pt_arr_clip_asset(frozen[0].id,asset,sizeof asset));file=std::string(directory)+"/"+asset;assert(pt_history(-1));unlink(file.c_str());
 // Rendering two selected instruments publishes one history step.
 pt_reset();pt_expect_epoch(0);ids[0]=freeze_note(0);ids[1]=freeze_note(1920);receipt=pt_serial();
 assert(pt_freeze_begin(ids,2,120,directory));result=1;
 for(unsigned wait=0;wait<10000&&result==1;++wait){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(result==2&&pt_serial()==receipt+1&&pt_arr_info(&a)&&a.clips==4);
 for(unsigned n=0;n<2;++n){assert(pt_arr_clip_at(2+n,frozen)&&pt_arr_clip_asset(frozen[0].id,asset,sizeof asset));file=std::string(directory)+"/"+asset;unlink(file.c_str());}
 assert(pt_history(-1));
 receipt=pt_serial();assert(pt_freeze_begin(ids,1,120,"/nonexistent-am-freeze-directory"));result=1;
 for(unsigned wait=0;wait<10000&&result==1;++wait){result=pt_freeze_poll(nullptr);if(result==1)std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(result==-1&&pt_serial()==receipt);
 assert(!rmdir((std::string(directory)+"/Freeze3").c_str()));assert(!rmdir(directory));
 puts("PASS Freeze render: actual builtin PCM to durable PCM24 WAV, source/tail timing, all-result commit after resource fixture, cancellation without mutation or orphan files. Native Save As/device still requires acceptance.");
 return 0;
}
