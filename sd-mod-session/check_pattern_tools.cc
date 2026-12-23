#include "src/pattern_tools.h"
#include "src/pattern_library.h"
#include "src/arrangement.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <cstdio>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>
static std::string pattern_test_root;
extern "C" int am_midi_file_root(char*out,size_t size){if(pattern_test_root.empty())return 0;return std::snprintf(out,size,"%s",pattern_test_root.c_str())>0&&pattern_test_root.size()<size;}
using namespace am_pattern;
static uint64_t sequence_mutes[128][2];
extern "C" int music_sequence_mutes_get(unsigned sequence,uint64_t out[2]){
    assert(sequence<128);out[0]=sequence_mutes[sequence][0];out[1]=sequence_mutes[sequence][1];return (out[0]|out[1])!=0;
}
static unsigned pad_mapping_probe;
extern "C" int workflow_pads_mapping(char*key,unsigned capacity,int notes[128]){
 if(!pad_mapping_probe){return 0;}assert(capacity>=128);std::snprintf(key,capacity,"%s",pad_mapping_probe==2?"other":"program");std::fill(notes,notes+128,-1);notes[0]=pad_mapping_probe==3?37:36;notes[1]=pad_mapping_probe==4?36:42;return 1;
}
struct CapturedMix {uint64_t id;unsigned out;float db,pan;};
static CapturedMix captured_mixes[512];static unsigned captured_mix_count;
extern "C" void arrange_audio_player_mix_begin(void){captured_mix_count=0;}
extern "C" void arrange_audio_player_mix(unsigned slot,uint64_t id,unsigned out,float db,float pan){assert(slot<512);captured_mixes[slot]={id,out,db,pan};}
extern "C" void arrange_audio_player_mix_end(unsigned n){captured_mix_count=n;}
static unsigned synth_binding_probe;
extern "C" int am_synth_track_slot(uint64_t id,uint64_t epoch,unsigned*out){if(!synth_binding_probe||!epoch||!id||!out)return 0;*out=unsigned(id%8+1);return 1;}
static int fail_after=-1;
void*operator new(std::size_t size){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;void*p=std::malloc(size?size:1);if(!p)throw std::bad_alloc();return p;}
__attribute__((noinline)) void operator delete(void*p)noexcept{std::free(p);}
void*operator new(std::size_t size,const std::nothrow_t&)noexcept{try{return ::operator new(size);}catch(...){return nullptr;}}
void operator delete(void*p,const std::nothrow_t&)noexcept{::operator delete(p);}
template<class T>void put(void*p,unsigned at,T value){std::memcpy(static_cast<char*>(p)+at,&value,sizeof value);}
static std::string written,arrangement_written;static unsigned writes;
static void writer(void*,const char*key,const void*value){auto data=*static_cast<const char*const*>(value);std::size_t size;std::memcpy(&size,static_cast<const char*>(value)+sizeof data,sizeof size);
    if(!std::strcmp(key,"amArrangementV1")){arrangement_written.assign(data,size);return;}
    assert(!std::strcmp(key,"amPatternsV1"));written.assign(data,size);++writes;
}
static void original(void*,void*){}
struct Input {
    alignas(8) char wrapper[4][16]{},archive[0x158]{},frame[0x38]{},members[144]{};
    std::string text,arrangement;unsigned count=1;
    explicit Input(std::string value):text(std::move(value)){
        for(unsigned i=0;i<4;++i)put<void*>(wrapper[i],8,i==3?archive:wrapper[i+1]);
        put<std::uintptr_t>(archive,0x150,reinterpret_cast<std::uintptr_t>(frame)+0x38);put<unsigned>(frame,0x30,1);
        string(members,"amPatternsV1",12);string(members+24,text.data(),text.size());bounds();
    }
    static void string(void*p,const char*s,std::size_t n){put<uint32_t>(p,0,n);put<const char*>(p,8,s);put<unsigned short>(p,22,1u<<10);}
    void bounds(){put<std::uintptr_t>(frame,0,reinterpret_cast<std::uintptr_t>(members));put<std::uintptr_t>(frame,8,reinterpret_cast<std::uintptr_t>(members)+count*48);}
    void song(const std::string&value){arrangement=value;string(members+48,"amArrangementV1",15);string(members+72,arrangement.data(),arrangement.size());count=2;bounds();}
};
static Input*input;static int success=1;
static int read_original(void*p,void*){pt_archive_load(p,input->wrapper,original);return success;}
static void read(Input&i){input=&i;assert(pt_archive_read(nullptr,nullptr,read_original)==success);}
static unsigned editing;
static int encode(void*,const pr_note*n,step_event*out){return pt_encode(editing,n,out);}
static int commit(void*,const pr_plan*plan){return pt_commit(editing,plan);}
static void load(piano_roll&p){pt_entry e;assert(pt_info(editing,&e));pr_note notes[PR_MAX_EVENTS];unsigned char loaded[128];int n=pt_notes(editing,notes,PR_MAX_EVENTS,loaded);assert(n>=0&&pr_load(&p,notes,n,e.length,e.revision,loaded));}
int main(){
    /* The host uses no packed choice masks/native setter. Only the archive
     * writer entry is redirected by choosing this test image base. */
    pt_init(reinterpret_cast<std::uintptr_t>(writer)-0x1d27d90);
    int map[128],outputs[128];for(int i=0;i<128;++i){map[i]=i;outputs[i]=i<16?1:2;}
    std::swap(map[0],map[36]);std::swap(map[16],map[52]);
    pr_note notes[3]{};for(unsigned i=0;i<3;++i){notes[i].event.type=3;float velocity=.8f;std::memcpy(notes[i].event.data,&velocity,4);put(&notes[i].event,0x28,int64_t(480));notes[i].event.data[34]=100;notes[i].sound=i<2?0:16;notes[i].event.data[32]=map[notes[i].sound];}
    notes[2].event.time=100;put(&notes[2].event,0x28,int64_t(10000));auto before=std::string(reinterpret_cast<char*>(notes),sizeof notes);
    assert(pt_capture(notes,3,7680,1,"program",map,outputs,0)&&pt_count()==2);
    pt_entry missing_entry;std::memset(&missing_entry,42,sizeof missing_entry);assert(!pt_info(999,&missing_entry)&&!missing_entry.name[0]&&!missing_entry.id);
    assert(!std::memcmp(before.data(),notes,sizeof notes));pt_entry original_entry;assert(pt_info(0,&original_entry)&&original_entry.count==2);
    assert(pt_pad_number(0,map[0])==0&&pt_pad_number(999,0)==-1&&pt_pad_number(0,128)==-1);
    assert(pt_variation(0)&&pt_count()==3);editing=2;piano_roll roll;assert(pr_init(&roll,{nullptr,encode,commit}));load(roll);
    pr_select_all(&roll);assert(pr_copy(&roll));assert(pr_edit(&roll,240,0,120,-20)&&pr_apply(&roll));load(roll);
    assert(roll.notes[0].event.time==240);pt_entry unchanged;assert(pt_info(0,&unchanged)&&unchanged.revision==original_entry.revision);
    assert(pt_history(-1));load(roll);assert(roll.notes[0].event.time==0);assert(pt_history(1));load(roll);assert(roll.notes[0].event.time==240);
    assert(pt_extract(1,0,3840)&&pt_count()==4);pr_note extracted[4];assert(pt_notes(3,extracted,4,nullptr)==1);int64_t tail;std::memcpy(&tail,extracted[0].event.data+24,8);assert(tail==10000);
    assert(pt_capture(notes,3,240,1,"program",map,outputs,3));editing=4;pr_reset_view(&roll);load(roll);assert(!roll.count&&roll.clip_count==2);
    roll.clipboard[1].event.time=1920;
    assert(!pr_paste(&roll)&&!roll.count&&roll.length==240); /* Native-style bounded editor. */
    roll.paste_extend=1;assert(pr_paste(&roll));load(roll);assert(roll.count==2&&roll.length==2400);
    assert(pt_history(-1));load(roll);assert(!roll.count&&roll.length==240);
    assert(pt_history(1));load(roll);assert(roll.count==2&&roll.length==2400);
    assert(pt_info(0,&unchanged)&&unchanged.length==original_entry.length&&unchanged.revision==original_entry.revision);
    puts("PASS pattern paste growth: short empty destination fits all selected onsets/gates, atomic length+notes Undo/Redo, source unchanged, native bounded path preserved");
    pr_select_all(&roll);assert(pr_delete(&roll,0));load(roll);assert(!roll.count);assert(pt_info(0,&unchanged)&&unchanged.count==2);
    pt_archive_save(nullptr,nullptr,original);assert(writes==1&&written.compare(0,5,"AMP1 ")==0);std::string saved=written;
    Library decoded;assert(library_decode(saved,nullptr,decoded)==Result::ok&&decoded.entries.size()==5);
    assert(decoded.entries[2].pattern.parent()==decoded.entries[0].pattern.id());
    Library multi=decoded;auto routes=multi.entries[0].pattern.routes();routes[1].program_key="other-program";Pattern multi_pattern;auto&p=multi.entries[0].pattern;
    assert(Pattern::restore(p.id(),p.parent(),p.revision(),p.length(),routes,p.events(),nullptr,multi_pattern)==Result::ok);multi.entries[0].pattern=std::move(multi_pattern);
    Library keep=decoded;assert(library_decode(library_encode(multi),nullptr,keep)==Result::unsupported&&keep.entries.size()==decoded.entries.size());
    Library oversized=decoded;auto&big=oversized.entries[0].pattern;Pattern huge;
    assert(Pattern::restore(big.id(),big.parent(),big.revision(),library_tick_limit+1,big.routes(),big.events(),nullptr,huge)==Result::ok);big=std::move(huge);
    assert(library_decode(library_encode(oversized),nullptr,keep)==Result::unsupported&&keep.entries.size()==decoded.entries.size());
    for(std::size_t i=0;i<saved.size();++i){Library keep=decoded;assert(library_decode(saved.substr(0,i),nullptr,keep)!=Result::ok);assert(keep.entries.size()==decoded.entries.size());}
    auto bad=saved;bad[8]=bad[8]=='0'?'1':'0';Input corrupt(bad);input=&corrupt;bool refused=false;try{pt_archive_read(nullptr,nullptr,read_original);}catch(const std::exception&){refused=true;}assert(refused&&pt_count()==5);
    Input restored(saved);pt_reset();assert(!pt_count());read(restored);assert(pt_count()==5);pt_archive_save(nullptr,nullptr,original);assert(written==saved);
    Input missing("");missing.count=0;missing.bounds();success=0;read(missing);assert(pt_count()==5);success=1;read(missing);assert(!pt_count());writes=0;pt_archive_save(nullptr,nullptr,original);assert(!writes);
    Input future("AMP2 future opaque\n");read(future);assert(!pt_variation(0));pt_archive_save(nullptr,nullptr,original);assert(written==future.text);
    pt_reset();notes[0].selected=1;assert(pt_capture(notes,3,7680,1,"program",map,outputs,2)&&pt_count()==2);assert(pt_info(0,&unchanged)&&unchanged.count==1);assert(pt_info(1,&unchanged)&&unchanged.count==2);
    auto count=pt_count();outputs[0]=-1;assert(!pt_capture(notes,3,7680,1,"program",map,outputs,1)&&pt_count()==count);outputs[0]=1;
    assert(pt_capture(notes,3,7680,1,"program",map,outputs,1)&&pt_count()==count+2);
    Input duplicate(saved);std::memcpy(duplicate.members+48,duplicate.members,48);duplicate.count=2;duplicate.bounds();input=&duplicate;refused=false;try{pt_archive_read(nullptr,nullptr,read_original);}catch(const std::exception&){refused=true;}assert(refused&&pt_count()==4);
    pt_archive_save(nullptr,nullptr,original);std::string stable=written;unsigned failures=0;bool completed=false;
    for(int at=0;at<2048;++at){fail_after=at;int ok=pt_variation(0);fail_after=-1;
        if(ok){assert(pt_history(-1));completed=true;break;}
        ++failures;assert(pt_count()==4);pt_archive_save(nullptr,nullptr,original);assert(written==stable);
    }
    assert(completed&&failures>0);
    while(pt_count()<library_limit)assert(pt_variation(0));
    pt_archive_save(nullptr,nullptr,original);stable=written;
    assert(!pt_variation(0)&&pt_count()==library_limit);pt_archive_save(nullptr,nullptr,original);assert(written==stable);
    pt_reset();std::vector<pr_note>many(PR_MAX_EVENTS,notes[0]);std::vector<step_event>removed;removed.reserve(PR_MAX_EVENTS);
    for(unsigned i=0;i<many.size();++i){many[i].event.time=i%7680;removed.push_back(many[i].event);}
    assert(pt_capture(many.data(),many.size(),7680,1,"program",map,outputs,0)&&pt_count()==1);pt_entry large;assert(pt_info(0,&large)&&large.count==PR_MAX_EVENTS);
    pr_plan deletion{};deletion.revision=large.revision;deletion.removed=removed.data();deletion.removed_count=removed.size();
    assert(pt_commit(0,&deletion)&&pt_info(0,&large)&&!large.count);assert(pt_history(-1)&&pt_info(0,&large)&&large.count==PR_MAX_EVENTS);
    pt_expect_epoch(pt_epoch());pt_reset();assert(!pt_capture(notes,3,7680,1,"program",map,outputs,0)&&!pt_count());pt_expect_epoch(pt_epoch());assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));
    uint64_t row=0,block=0,right=0;assert(pt_arr_add_track("Drums",&row));assert(pt_arr_add_clip(row,0,0,15360,&block));
    pt_arrangement info;assert(pt_arr_info(&info)&&info.tracks==1&&info.clips==1);
    pt_arr_track track_view;pt_arr_clip clip_view;assert(pt_arr_track_at(0,&track_view)&&track_view.id==row&&!std::strcmp(track_view.name,"Drums"));
    assert(pt_arr_clip_at(0,&clip_view)&&clip_view.id==block&&pt_pattern_index(clip_view.pattern)==0);assert(!pt_arr_clip_at(99,&clip_view)&&!clip_view.id);
    assert(!pt_remove(0)&&pt_count()==2);PreparedArrangement ready;assert(pt_prepare_song(ready)&&pt_prepared_current(ready)&&ready.notes.size()==4);
    NativeDestination native_destination;native_destination.project_epoch=pt_epoch();native_destination.routing_revision=1;native_destination.destination_revision=1;
    native_destination.program_key="program";native_destination.sequence_ticks=info.length;native_destination.transport_valid=true;
    for(unsigned i=0;i<128;++i){native_destination.pad_to_note[i]=map[i];native_destination.note_to_pad[(unsigned)map[i]]=int(i);}
    NativeArrangementPlan native_plan;assert(pt_prepare_native_plan(native_destination,native_plan)&&native_plan.notes.size()==4&&pt_native_plan_current(native_plan,native_destination));
    assert(native_plan.store_receipt==pt_serial());
    assert(pt_arr_track_state(row,1,0)&&!pt_native_plan_current(native_plan,native_destination));
    assert(pt_history(-1)&&pt_prepared_current(ready)&&!pt_native_plan_current(native_plan,native_destination));
    /* Same revisions and immutable Store object after Undo/Redo must not
     * resurrect a plan admitted by an earlier asynchronous Start gesture. */
    assert(pt_history(1)&&pt_history(-1)&&pt_prepared_current(ready)&&!pt_native_plan_current(native_plan,native_destination));
    assert(pt_prepare_native_plan(native_destination,native_plan)&&native_plan.store_receipt==pt_serial()&&pt_native_plan_current(native_plan,native_destination));
    auto wrong_destination=native_destination;wrong_destination.playing=true;assert(!pt_prepare_native_plan(wrong_destination,native_plan)&&native_plan.notes.size()==4&&!pt_native_plan_current(native_plan,wrong_destination));
    assert(pt_arr_cut(block,3840,&right)&&!pt_prepared_current(ready));assert(pt_arr_join(block,right));
    assert(!pt_native_plan_current(native_plan,native_destination));
    pt_archive_save(nullptr,nullptr,original);std::string library_saved=written,song_saved=arrangement_written;assert(song_saved.compare(0,5,"AAI2 ")==0);
    Input combined(library_saved);combined.song(song_saved);char swap[48];std::memcpy(swap,combined.members,48);std::memcpy(combined.members,combined.members+48,48);std::memcpy(combined.members+48,swap,48);
    pt_reset();pt_expect_epoch(0);read(combined);assert(pt_arr_info(&info)&&info.clips==1&&pt_count()==2);assert(pt_prepare_song(ready));
    auto loaded_epoch=pt_epoch();success=0;read(combined);success=1;assert(pt_epoch()==loaded_epoch&&pt_prepared_current(ready));
    pt_expect_epoch(pt_epoch());assert(pt_arr_remove(block)&&pt_remove(0));assert(pt_arr_info(&info)&&!info.clips&&pt_count()==1);
    assert(pt_history(-1)&&pt_count()==2);assert(pt_history(-1)&&pt_arr_info(&info)&&info.clips==1);assert(pt_prepared_current(ready));
    read(combined);assert(!pt_prepared_current(ready));auto previous_size=ready.notes.size();assert(!pt_prepare_song(ready)&&ready.notes.size()==previous_size);pt_expect_epoch(pt_epoch());assert(pt_prepare_song(ready));
    Input broken(library_saved);broken.song(song_saved);broken.arrangement[8]=broken.arrangement[8]=='0'?'1':'0';Input::string(broken.members+72,broken.arrangement.data(),broken.arrangement.size());input=&broken;refused=false;
    try{pt_archive_read(nullptr,nullptr,read_original);}catch(const std::exception&){refused=true;}assert(refused&&pt_arr_info(&info)&&info.clips==1&&pt_count()==2);
    Input dangling("");dangling.count=0;dangling.bounds();dangling.song(song_saved);std::memmove(dangling.members,dangling.members+48,48);dangling.count=1;dangling.bounds();input=&dangling;refused=false;
    try{pt_archive_read(nullptr,nullptr,read_original);}catch(const std::exception&){refused=true;}assert(refused&&pt_count()==2);
    Input future_song(library_saved);future_song.song("AAR9 opaque song\n");read(future_song);pt_expect_epoch(pt_epoch());assert(pt_arr_info(&info)&&info.read_only&&!pt_remove(0)&&!pt_arr_add_track("New",&row));
    pt_archive_save(nullptr,nullptr,original);assert(arrangement_written==future_song.arrangement&&written==library_saved);
    pt_reset();pt_expect_epoch(0);pr_destroy(&roll);
    assert(!pt_native_plan_current(native_plan,native_destination));
    assert(pt_arr_info(&info)&&!info.tracks&&!info.clips&&!pt_count());
    assert(pt_capture(notes,3,7680,1,"program",map,outputs,0)&&pt_arr_add_track("Paste",&row));
    assert(pt_arr_add_clip(row,0,0,15360,&block)&&pt_arr_cut(block,3840,&right));
    assert(pt_arr_clip_at(1,&clip_view)&&clip_view.id==right&&clip_view.offset==3840);
    assert(pt_arr_remove(right)&&pt_arr_paste(&clip_view,row,3840,&right));
    assert(pt_arr_clip_at(1,&clip_view)&&clip_view.offset==3840&&clip_view.length==11520);
    uint64_t untouched=42;assert(!pt_arr_paste(&clip_view,row,3840,&untouched)&&untouched==42);
    assert(pt_arr_copy(right,row,15360,&block));pt_reset();
    pt_expect_epoch(pt_epoch());unsigned new_failures=0;bool new_done=false;
    for(int point=0;point<1024;++point){uint64_t out=42;fail_after=point;int ok=pt_arr_new_pattern(0,0,0,3840,&out);fail_after=-1;
        if(ok){new_done=true;block=out;break;}
        ++new_failures;assert(out==42&&!pt_count()&&pt_arr_info(&info)&&!info.tracks&&!info.clips);
    }
    assert(new_done&&new_failures&&pt_count()==1&&!pt_pattern_assigned(0));
    assert(pt_arr_info(&info)&&info.tracks==1&&info.clips==1&&pt_arr_clip_at(0,&clip_view));row=clip_view.track;
    assert(pt_history(-1)&&!pt_count()&&pt_arr_info(&info)&&!info.tracks&&!info.clips);
    assert(pt_history(1)&&pt_arr_clip_at(0,&clip_view));block=clip_view.id;
    uint64_t unassigned=clip_view.pattern;
    assert(pt_arr_copy(block,row,7680,&right));assert(pt_arr_variation(right)&&pt_count()==2);
    assert(pt_arr_clip_at(0,&clip_view)&&clip_view.pattern==unassigned);assert(pt_arr_clip_at(1,&clip_view)&&clip_view.pattern!=unassigned);
    assert(pt_history(-1)&&pt_count()==1&&pt_arr_clip_at(1,&clip_view)&&clip_view.pattern==unassigned);
    assert(pt_arr_info(&info));auto edit_revision=info.revision;
    assert(!pt_arr_edit_clip(block,row,7680,960,edit_revision));assert(pt_arr_info(&info)&&info.revision==edit_revision);
    assert(!pt_arr_edit_clip(block,row,960,960,edit_revision+1));assert(pt_arr_edit_clip(block,row,960,960,edit_revision));
    assert(pt_history(-1)&&pt_arr_clip_at(0,&clip_view)&&clip_view.start==0&&clip_view.length==3840);
    uint64_t invalid_output=55;unsigned before_new=pt_count();assert(!pt_arr_new_pattern(row,unassigned,7680,3840,&invalid_output)&&invalid_output==55&&pt_count()==before_new);
    pt_archive_save(nullptr,nullptr,original);Input new_archive(written);new_archive.song(arrangement_written);pt_reset();pt_expect_epoch(0);read(new_archive);
    assert(pt_count()==1&&pt_arr_info(&info)&&info.clips==2&&!pt_pattern_assigned(0));
    pt_reset();pt_expect_epoch(0);assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));pt_entry route_source;assert(pt_info(0,&route_source));
    assert(pt_arr_new_pattern(0,route_source.id,30720,7680,&block)&&pt_pattern_assigned(pt_count()-1));
    assert(pt_arr_info(&info)&&info.length==38400);assert(pt_history(-1)&&pt_count()==2&&pt_arr_info(&info)&&info.length==30720&&!info.tracks&&!info.clips);
    pt_reset();pt_expect_epoch(0);
    { /* r32a: Seq blocks share one library entry per sequence; unused Seq entries make room. */
        pt_reset();pt_expect_epoch(0);step_event ev[3];for(unsigned i=0;i<3;++i)ev[i]=notes[i].event;
        uint64_t lane=0,id=0;assert(pt_arr_add_track("Seq",&lane));
        for(unsigned k=0;k<40;++k)assert(pt_arr_add_link(lane,int64_t(k)*7680,0,ev,3,7680,"program",map,&id));
        assert(pt_count()==1&&pt_arr_info(&info)&&info.clips==40&&pt_link_seq(0)==0);
        ev[2].time=200;assert(pt_arr_add_link(lane,int64_t(40)*7680,0,ev,3,7680,"program",map,&id)&&pt_count()==1); /* live content refreshed */
        pr_note shown[4];assert(pt_notes(0,shown,4,nullptr)==3);
        pt_reset();pt_expect_epoch(0);assert(pt_arr_add_track("Seq",&lane));uint64_t blocks[32];
        for(unsigned k=0;k<32;++k)assert(pt_arr_add_link(lane,int64_t(k)*7680,int(k),ev,3,7680,"program",map,&blocks[k]));
        assert(pt_count()==library_limit);
        assert(!pt_arr_add_link(lane,int64_t(32)*7680,40,ev,3,7680,"program",map,&id)&&!std::strcmp(pt_error(),"Pattern library full (32)")&&pt_count()==library_limit);
        assert(pt_arr_add_link(lane,int64_t(33)*7680,5,ev,3,7680,"program",map,&id)&&pt_count()==library_limit); /* same sequence still fits */
        for(unsigned k=0;k<32;++k)if(k!=5)assert(pt_arr_remove(blocks[k]));
        assert(pt_count()==library_limit);
        assert(pt_arr_add_link(lane,0,40,ev,3,7680,"program",map,&id)&&pt_count()==2&&pt_arr_info(&info)&&info.clips==3);
        assert(pt_history(-1)&&pt_count()==library_limit&&pt_arr_info(&info)&&info.clips==2);
        assert(pt_arr_new_pattern(lane,0,7680,3840,&id)&&pt_count()==2);
        pt_reset();pt_expect_epoch(0);
        for(unsigned k=0;k<arrangement_track_limit;++k)assert(pt_arr_add_link(0,0,0,ev,3,7680,"program",map,&id));
        assert(!pt_arr_add_link(0,0,0,ev,3,7680,"program",map,&id)&&!std::strcmp(pt_error(),"Arrange: 32 rows max")&&pt_count()==1);
        pt_reset();pt_expect_epoch(0);
        std::cout<<"PASS seq link reuse: one entry per sequence, live refresh, full-library message, unused Seq entries pruned, Undo\n";
        { /* Unused recorded takes free capacity without guessing names. */
          pt_reset();pt_expect_epoch(0);assert(pt_arr_add_track("Takes",&lane));
          for(unsigned k=0;k<65;++k){assert(pt_arr_info(&info));assert(pt_arr_record_pads(lane,0,7680,ev,3,"program",map,pt_epoch(),info.revision,&id));assert(pt_arr_remove(id));}
          pt_archive_save(nullptr,nullptr,original);Library take_archive;assert(written.compare(0,5,"AMK2 ")==0&&library_decode(written,nullptr,take_archive)==Result::ok);
          assert(!take_archive.entries.empty());for(const auto&e:take_archive.entries)assert(e.recorded&&!e.keep);
          assert(pt_count()<=library_limit&&pt_arr_info(&info)&&!info.clips);
          assert(pt_history(-1)&&pt_arr_info(&info)&&info.clips==1);
          pt_reset();pt_expect_epoch(0);
        }
        { /* 4 Dec 2026 row mix and order: live mix without Undo/serial, kept by Undo; move is one Undo step. */
        pt_reset();pt_expect_epoch(0);uint64_t r1=0,r2=0;assert(pt_arr_add_track("Mix A",&r1)&&pt_arr_add_track("Mix B",&r2));
        pt_arr_track mt;assert(pt_arr_track_at(0,&mt)&&mt.id==r1&&mt.out==0&&!mt.level&&!mt.pan);
        auto mix_receipt=pt_serial();assert(pt_arr_track_mix(r1,3,-60,-20)&&pt_serial()==mix_receipt);
        assert(!pt_arr_track_mix(r1,9,0,0)&&!pt_arr_track_mix(r1,0,61,0)&&!pt_arr_track_mix(r1,0,0,51)&&!pt_arr_track_mix(424242,0,0,0)&&pt_arr_track_mix(r2,255,-600,50));
        assert(pt_arr_track_move(r1,1)&&pt_serial()!=mix_receipt&&pt_arr_track_at(1,&mt)&&mt.id==r1&&mt.out==3&&mt.level==-60&&mt.pan==-20);
        assert(pt_arr_track_mix(r1,4,-30,10));
        assert(pt_history(-1)&&pt_arr_track_at(0,&mt)&&mt.id==r1&&mt.out==4&&mt.level==-30&&mt.pan==10);
        assert(pt_arr_track_at(1,&mt)&&mt.id==r2&&mt.out==255&&mt.level==-600&&mt.pan==50);
        assert(!pt_arr_track_move(r1,2)&&!pt_arr_track_move(424242,0));
        std::cout<<"PASS row mix: Level/Pan/Out live without Undo or serial, kept through Undo, validated ranges, row move as one Undo step\n";}
    }
    { /* Source sequence mutes are per linked sequence, never a global pad filter. */
        pt_reset();pt_expect_epoch(0);step_event ev[4];for(unsigned i=0;i<3;++i)ev[i]=notes[i].event;
        ev[3]=notes[0].event;ev[3].data[32]=(unsigned char)map[127];ev[3].time=240;
        const auto original_events=std::string(reinterpret_cast<const char*>(ev),sizeof ev);
        sequence_mutes[0][0]=1;sequence_mutes[1][1]=UINT64_C(1)<<63;
        uint64_t lane=0,first=0,second=0,repeat=0;assert(pt_arr_add_track("Seq mutes",&lane));
        assert(pt_arr_add_link(lane,0,0,ev,4,7680,"program",map,&first));
        assert(pt_arr_add_link(lane,7680,1,ev,4,7680,"program",map,&second));
        assert(pt_arr_add_link(lane,15360,0,ev,4,7680,"program",map,&repeat)&&pt_count()==2);
        pr_note shown[4];assert(pt_notes(0,shown,4,nullptr)==4);
        assert(pt_notes(1,shown,4,nullptr)==4);
        PreparedArrangement prepared;assert(pt_prepare_song(prepared)&&prepared.notes.size()==7);
        auto receipt=pt_serial();assert(pt_link_sync(0,ev,4,7680,"program",map)==2&&pt_serial()==receipt);
        sequence_mutes[0][0]=0;assert(pt_link_sync(0,ev,4,7680,"program",map)==1&&pt_serial()>receipt);
        assert(pt_notes(0,shown,4,nullptr)==4&&pt_notes(1,shown,4,nullptr)==4);
        assert(pt_prepare_song(prepared)&&prepared.notes.size()==11); /* both Seq 1 occurrences restore */
        sequence_mutes[0][0]=UINT64_MAX;sequence_mutes[0][1]=UINT64_MAX;
        assert(pt_link_sync(0,ev,4,7680,"program",map)==1&&pt_notes(0,shown,4,nullptr)==4);
        assert(pt_prepare_song(prepared)&&prepared.notes.size()==3); /* Seq 2 remains audible */
        sequence_mutes[0][0]=sequence_mutes[0][1]=sequence_mutes[1][1]=0;
        assert(pt_link_sync(0,ev,4,7680,"program",map)==1&&pt_notes(0,shown,4,nullptr)==4);
        assert(original_events==std::string(reinterpret_cast<const char*>(ev),sizeof ev));
        pt_reset();pt_expect_epoch(0);
        std::cout<<"PASS Seq source mutes: independent linked sequences, both mask words, repeated blocks, mute/unmute sync, empty sequence, source events preserved\n";
    }
    {
        pt_reset();pt_expect_epoch(0);assert(pt_capture(notes,3,7680,1,"program",map,outputs,0));
        pt_entry entry;assert(pt_info(0,&entry));uint64_t row=0,clip=0;assert(pt_arr_add_track("Rows",&row)&&pt_arr_add_clip(row,0,0,7680,&clip));
        int muted=-1;uint64_t mask[2];assert(pt_pattern_row_toggle(0,0,entry.revision,&muted)&&muted==1&&pt_pattern_mutes_get(0,mask)&&mask[0]==1);
        assert(pt_pattern_pad_matches(0,0,"program")&&!pt_pattern_pad_matches(0,0,"other")&&!pt_pattern_pad_matches(0,128,"program"));
        assert(pt_info(0,&entry)&&entry.count==2);PreparedArrangement prepared;assert(pt_prepare_song(prepared)&&prepared.notes.empty());
        step_event added=notes[0].event;added.time=480;pr_plan plan{};plan.revision=entry.revision;plan.added=&added;plan.added_count=1;assert(pt_commit(0,&plan));
        assert(pt_info(0,&entry)&&entry.count==3&&pt_prepare_song(prepared)&&prepared.notes.empty());
        assert(pt_variation(0)&&pt_pattern_mutes_get(pt_count()-1,mask)&&mask[0]==1);
        pt_archive_save(nullptr,nullptr,original);Input roundtrip(written);roundtrip.song(arrangement_written);pt_reset();read(roundtrip);
        assert(pt_pattern_mutes_get(0,mask)&&mask[0]==1&&pt_prepare_song(prepared)&&prepared.notes.empty());
        assert(pt_info(0,&entry)&&pt_pattern_row_toggle(0,0,entry.revision,&muted)&&muted==0&&pt_prepare_song(prepared)&&prepared.notes.size()==3);
        assert(pt_history(-1)&&pt_pattern_mutes_get(0,mask)&&mask[0]==1);
        assert(pt_info(0,&entry)&&pt_pattern_row_toggle(0,127,entry.revision,&muted)&&muted==1&&pt_pattern_mutes_get(0,mask)&&(mask[1]>>63));
        pt_reset();pt_expect_epoch(0);
        std::cout<<"PASS Pattern row mutes: notes and later insertions preserved, empty rows, audition route identity, variation, archive roundtrip and Undo\n";
    }
    {
        pt_reset();pt_expect_epoch(0);step_event ev[3];for(unsigned i=0;i<3;++i)ev[i]=notes[i].event;
        sequence_mutes[2][0]=1;uint64_t first=0,second=0,copy=0;
        assert(pt_arr_add_sequence_copy(0,0,2,ev,3,7680,"program",map,&first));pt_arr_clip a,b,c;assert(pt_arr_clip_by_id(first,&a));
        assert(pt_arr_add_sequence_copy(a.track,7680,2,ev,3,7680,"program",map,&second)&&pt_arr_clip_by_id(second,&b)&&a.pattern!=b.pattern);
        assert(pt_link_seq(0)==-1&&pt_link_seq(1)==-1);uint64_t mask[2];assert(pt_pattern_mutes_get(0,mask)&&mask[0]==1);
        sequence_mutes[2][0]=0;ev[0].time=960;PreparedArrangement prepared;assert(pt_prepare_song(prepared)&&prepared.notes.size()==2); /* source changes do not leak */
        pr_note shown[4];assert(pt_notes(0,shown,4,nullptr)==3&&shown[0].event.time==notes[0].event.time);
        assert(pt_arr_copy_independent(first,a.track,15360,&copy)&&pt_arr_clip_by_id(copy,&c)&&c.pattern!=a.pattern&&c.pattern!=b.pattern);
        int index=pt_pattern_index(c.pattern);pt_entry e;assert(index>=0&&pt_info((unsigned)index,&e));int muted=-1;
        assert(pt_pattern_row_toggle((unsigned)index,0,e.revision,&muted)&&muted==0&&pt_pattern_mutes_get(0,mask)&&mask[0]==1);
        assert(pt_prepare_song(prepared)&&prepared.notes.size()==5);
        uint64_t ids[2]={first,second};assert(pt_arr_multi(ids,2,23040,0,3)&&pt_count()==5);
        assert(pt_arr_info(&info)&&info.clips==5);assert(pt_history(-1)&&pt_count()==3&&pt_arr_info(&info)&&info.clips==3);
        auto receipt=pt_serial();uint64_t duplicate=0;
        assert(pt_arr_duplicate(&first,1,&duplicate)&&pt_serial()==receipt+1&&pt_arr_info(&info)&&info.tracks==2&&info.clips==4);
        pt_arr_clip below;assert(pt_arr_clip_by_id(duplicate,&below)&&below.track!=a.track&&below.start==a.start);
        assert(pt_history(-1)&&pt_count()==3&&pt_arr_info(&info)&&info.tracks==1&&info.clips==3);
        assert(pt_arr_duplicate(ids,2,&duplicate)&&pt_arr_info(&info)&&info.tracks==2&&info.clips==5&&pt_count()==5);
        assert(pt_history(-1)&&pt_arr_info(&info)&&info.tracks==1&&info.clips==3&&pt_count()==3);
        assert(pt_arr_duplicate(&copy,1,&duplicate)&&pt_arr_clip_by_id(duplicate,&below)&&below.track==c.track&&below.start==c.start+c.length);
        assert(pt_history(-1)&&pt_count()==3);
        assert(pt_arr_length(c.start+c.length));auto boundary_serial=pt_serial();auto boundary_length=c.start+c.length;
        assert(pt_arr_duplicate(&copy,1,&duplicate)&&pt_arr_clip_by_id(duplicate,&below)&&below.track!=c.track&&below.start==c.start&&pt_arr_info(&info)&&info.length==boundary_length&&pt_serial()==boundary_serial+1);
        assert(pt_history(-1)&&pt_count()==3&&pt_history(-1));
        std::cout<<"PASS duplicate at song end: parallel copy on new row, unchanged song length and one Undo\n";
        assert(pt_arr_colours(ids,2,0x4080ff)&&pt_pattern_colour(0)==0x4080ff&&pt_pattern_colour(1)==0x4080ff&&!pt_pattern_colour(2));
        assert(pt_history(-1)&&!pt_pattern_colour(0)&&pt_history(1)&&pt_pattern_colour(0)==0x4080ff);
        pt_archive_save(nullptr,nullptr,original);Input independent(written);independent.song(arrangement_written);pt_reset();read(independent);
        assert(pt_arr_clip_by_id(first,&a)&&pt_arr_clip_by_id(copy,&c)&&a.pattern!=c.pattern&&pt_link_seq(0)==-1);
        assert(pt_pattern_colour(0)==0x4080ff&&pt_pattern_colour(1)==0x4080ff&&!pt_pattern_colour(2));
        pt_reset();pt_expect_epoch(0);
        std::cout<<"PASS independent Arrange copies: source notes/mutes snapshotted, repeated insertion and single/group duplication own separate patterns, edits isolated, one Undo and archive roundtrip\n";
    }
    // One joint take survives native archive Save/Reset/Load and one Undo.
    pt_reset();pt_expect_epoch(0);pt_arrangement joint;assert(pt_arr_info(&joint));
    step_event melody[2]={notes[0].event,notes[0].event};melody[0].time=0;melody[1].time=480;
    pt_arr_audio_take audio{};audio.track=1;audio.pad=1;audio.sources=2;audio.rate=44100;audio.frames=44100;audio.length=1920;std::strcpy(audio.asset,"RecordInputs/joint.wav");
    unsigned resolved[3];uint64_t first_joint;auto serial_before=pt_serial();
    assert(pt_arr_record_bundle(0,0,1920,melody,2,"program",127,&audio,1,pt_epoch(),joint.revision,&first_joint,resolved));
    assert(pt_serial()==serial_before+1&&pt_arr_info(&joint)&&joint.tracks==2&&joint.clips==2&&pt_count()==1&&resolved[0]==1);
    pt_archive_save(nullptr,nullptr,original);Input joint_archive(written);joint_archive.song(arrangement_written);
    assert(pt_history(-1)&&pt_arr_info(&joint)&&!joint.clips&&!pt_count());assert(pt_history(1)&&pt_arr_info(&joint)&&joint.clips==2);
    pt_reset();pt_expect_epoch(0);read(joint_archive);assert(pt_arr_info(&joint)&&joint.clips==2&&joint.tracks==2&&pt_count()==1);
    pt_entry joint_pattern;pr_note joint_notes[2];assert(pt_info(0,&joint_pattern)&&pt_notes(0,joint_notes,2,nullptr)==2&&joint_notes[1].event.time==480);
    int row_muted=-1;assert(pt_pattern_row_toggle(0,1,joint_pattern.revision,&row_muted)&&row_muted==1);
    PreparedArrangement joint_prepared;assert(pt_prepare_song(joint_prepared)&&joint_prepared.notes.size()==3); /* audio clip/pattern IDs may coincide; WAV must remain audible */
    auto joint_stable=pt_serial();auto stale_revision=joint.revision-1;
    assert(!pt_arr_record_bundle(0,0,1920,melody,2,"program",127,&audio,1,pt_epoch(),stale_revision,&first_joint,resolved)&&pt_serial()==joint_stable);
    for(int fail=0;fail<256;++fail){pt_reset();pt_expect_epoch(0);assert(pt_arr_info(&joint));auto unchanged_serial=pt_serial();
        fail_after=fail;int ok=pt_arr_record_bundle(0,0,1920,melody,2,"program",127,&audio,1,pt_epoch(),joint.revision,&first_joint,resolved);fail_after=-1;
        if(ok)break;
        assert(pt_arr_info(&joint)&&!joint.tracks&&!joint.clips&&!pt_count()&&pt_serial()==unchanged_serial);
    }
    pt_reset();pt_expect_epoch(0);
    std::cout<<"PASS joint record Store: audio and MIDI one atomic Undo/Redo, archive roundtrip, stale refusal and allocation failures without orphan blocks.\n";
    std::cout<<"PASS direct creation Store: atomic track/pattern/clip and song extension, route-only inheritance, unassigned drafts, archive roundtrip, unique variation per reference, staged clip edit/overlap/stale refusal and "<<new_failures<<" allocation failures without orphan data.\n";
    std::cout<<"PASS arrangement store: shared history, protected references, cut/join, value readers, prepared epoch guard, order-independent archive fields, failed/corrupt/dangling/future loads, reset. Native archive fixtures only.\n";
    std::cout<<"PASS pattern tools: copied source/pads/mixer/manual duplicate split, independent variation, existing Piano Roll edit/copy/paste/delete/history, empty pattern, retained tails, versioned archive roundtrip, legacy/failed/corrupt/duplicate/future fields; "<<failures<<" allocation failures and library limit preserve prior state; source unchanged. Host native archive frame/writer fixtures; hardware not tested.\n";
#include "check_track_instrument.inc"
#include "check_pads_store.inc"
#include "check_tempo_store.inc"
#include "check_sequence_colour_store.inc"
#include "check_overdub_store.inc"
#include "check_pattern_capacity.inc"
#include "check_pattern_manager.inc"
#include "check_parallel_bundle.inc"
#include "check_block_edit_store.inc"
#include "check_clip_window_store.inc"
return 0;
}
