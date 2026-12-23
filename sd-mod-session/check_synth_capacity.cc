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
static uint64_t freeze_note(int64_t start,uint64_t row=0){
 pt_track_instrument synth{};synth.synth=1;synth.parameters[1]=100;synth.parameters[4]=100;synth.parameters[6]=100;synth.parameters[21]=127;
 step_event e{};e.type=3;e.data[32]=127;e.data[34]=100;float velocity=.5f;std::memcpy(e.data,&velocity,4);int64_t duration=240;std::memcpy(e.data+24,&duration,8);
 pt_arrangement a;assert(pt_arr_info(&a));uint64_t id=0;
 assert(pt_arr_record_synth_setup(row,start,960,&e,1,"program",127,&synth,pt_epoch(),a.revision,&id));return id;
}
static unsigned stored_instruments(){
 pt_archive_save(nullptr,nullptr,original);std::string bytes;for(size_t n=5;n+1<arrangement_written.size()-1;n+=2){auto hex=[](char c){return c<='9'?c-'0':c-'a'+10;};bytes+=char(hex(arrangement_written[n])*16+hex(arrangement_written[n+1]));}
 uint32_t length=0;std::memcpy(&length,bytes.data(),4);assert(bytes.size()>4+length+8);return (unsigned char)bytes[4+length+8];
}
int main(){
 pt_init(reinterpret_cast<std::uintptr_t>(writer)-0x1d27d90);pt_reset();pt_expect_epoch(0);synth_binding_probe=1;
 pt_arr_clip c;for(unsigned n=0;n<7;++n){auto id=freeze_note(0);assert(pt_arr_clip_by_id(id,&c)&&pt_arr_remove_track(c.track));}
 auto original_id=freeze_note(0);assert(pt_arr_clip_by_id(original_id,&c));auto original_sound=c.instrument;pt_track_synth instruments[8];assert(pt_arr_synths(instruments,8)==1&&stored_instruments()==8);am_synth_channel channels[8];uint64_t generation;assert(pt_arr_synth_channels(channels,8,&generation)==1);
 pt_arr_audio_take take{};take.start=0;take.length=1200;take.frames=27563;take.rate=44100;take.bpm=120;std::snprintf(take.asset,128,"Freeze-capacity.wav");assert(pt_arr_freeze_commit(&original_id,&take,1,pt_epoch(),pt_serial()));
 auto receipt=pt_serial();assert(pt_arr_synth_room()==1&&pt_serial()==receipt);pt_archive_save(nullptr,nullptr,original);Input saved(written);saved.song(arrangement_written);pt_reset();read(saved);pt_expect_epoch(0);assert(pt_arr_synths(instruments,8)==1&&stored_instruments()==8&&pt_arr_synth_room()==1);for(unsigned n=1;n<8;++n)assert(pt_arr_synth_retained(n)==0);assert(pt_arr_synth_retained(original_sound)==1);
 receipt=pt_serial();auto recorded=freeze_note(1920);assert(pt_serial()==receipt+1&&pt_arr_synths(instruments,8)==2);assert(pt_arr_clip_by_id(original_id,&c)&&c.muted&&c.instrument==original_sound);assert(pt_arr_clip_by_id(recorded,&c)&&!c.muted&&c.instrument!=original_sound);
 pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==3);assert(pt_history(-1)&&pt_arr_synths(instruments,8)==1&&stored_instruments()==8&&pt_arr_info(&a)&&a.clips==2&&pt_arr_synth_room()==1);assert(pt_history(1)&&pt_arr_synths(instruments,8)==2&&pt_arr_info(&a)&&a.clips==3);
 pt_reset();pt_expect_epoch(0);uint64_t ids[8];for(unsigned n=0;n<8;++n)ids[n]=freeze_note(n*1920);assert(pt_arr_synths(instruments,8)==8&&pt_arr_synth_room()==0);receipt=pt_serial();
 pt_arr_clip source;assert(pt_arr_clip_by_id(ids[0],&source));pt_track_instrument setup;assert(pt_arr_clip_instrument(ids[0],&setup));step_event note{};note.type=3;note.data[32]=127;note.data[34]=100;float velocity=.5f;std::memcpy(note.data,&velocity,4);int64_t duration=240;std::memcpy(note.data+24,&duration,8);assert(pt_arr_info(&a));uint64_t created=0;
 assert(pt_arr_record_synth_setup(0,0,960,&note,1,"program",127,&setup,pt_epoch(),a.revision,&created)&&pt_arr_synths(instruments,8)==8&&pt_serial()==receipt+1);
 setup.id=0;assert(pt_arr_info(&a));receipt=pt_serial();created=999;assert(!pt_arr_record_synth_setup(0,0,960,&note,1,"program",127,&setup,pt_epoch(),a.revision,&created)&&created==999&&pt_serial()==receipt&&pt_arr_synths(instruments,8)==8);
 puts("PASS Synth capacity: seven orphan definitions plus one frozen instrument no longer block a new take; archive, one Undo/Redo, original MIDI/sound retained; only one generator/FX channel prepared before cleanup; eight referenced instruments remain protected and can be reused");
}
