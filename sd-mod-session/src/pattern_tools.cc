#include "audio_load.h"
#include "mixer_model.h"
#include "source_channel.h"
extern "C" int sample_record_mix_snapshot(mixer_project*,int*) __attribute__((weak));
#include "pattern_tools.h"
extern "C" int am_synth_seq_reserved(uint64_t[2]) __attribute__((weak));
#include "synth_values.h"
#include "arrange_audio_window.h"
#include "arrangement_native_material.h"
#include "pattern_library.h"
#include "block_instruments.h"
#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <chrono>
#include <climits>
#include <mutex>
#include <stdexcept>
#include <set>
/* Optional in standalone Pattern Store tools; production owns these project masks. */
extern "C" int am_synth_track_slot(uint64_t,uint64_t,unsigned*) __attribute__((weak));
extern "C" int am_synth_track_binding(uint64_t,uint64_t,unsigned*) __attribute__((weak));
extern "C" int am_arrange_tick_to_seconds(const am_arrange_tempo_point*,unsigned,long double,long double*) __attribute__((weak));
extern "C" int music_sequence_mutes_get(unsigned,uint64_t[2]) __attribute__((weak));
namespace {
using namespace am_pattern;
struct State {
    Library library;InstrumentArrangement routing;Arrangement&song;
    unsigned mode=0,arr_mode=0;std::string opaque,arr_opaque;
    Id channel_edit=0;InstrumentMix channel_edit_mix;
    // Independent Freeze takes have no legacy edit link. Track only the
    // current session for DSP sleep. Undo/redo copies this hint with State.
    // Key = original clip, value = instrument and independent WAV clip.
    std::map<Id,std::pair<Id,Id>> freeze_audio;
    State():song(routing.layout){}
    State(const State&s):library(s.library),routing(s.routing),song(routing.layout),mode(s.mode),arr_mode(s.arr_mode),opaque(s.opaque),arr_opaque(s.arr_opaque),channel_edit(s.channel_edit),channel_edit_mix(s.channel_edit_mix),freeze_audio(s.freeze_audio){}
    State&operator=(State s){library=std::move(s.library);routing=std::move(s.routing);mode=s.mode;arr_mode=s.arr_mode;opaque=std::move(s.opaque);arr_opaque=std::move(s.arr_opaque);channel_edit=s.channel_edit;channel_edit_mix=s.channel_edit_mix;freeze_audio=std::move(s.freeze_audio);return *this;}
};
std::mutex mutex;std::shared_ptr<const State>current,empty_state;
std::vector<std::shared_ptr<const State>>undo,redo;
std::atomic<uint64_t>epoch{1};uintptr_t image;
std::atomic<uint64_t>serial{1};
std::atomic<uint64_t>mix_serial{1};
// Published under the Store mutex. Music reads only atomic values, never State.
std::atomic<uint64_t> gate_generation{0},gate_epoch{0},gate_ids[arrangement_clip_limit]{};
std::atomic<unsigned> gate_count{0};
std::atomic<uint64_t> frozen_synth_ids[8]{};
std::atomic<unsigned> frozen_synth_count{0};
std::atomic<uint64_t> muted_synth_ids[8]{};
std::atomic<unsigned> muted_synth_count{0};
std::atomic<unsigned> used_synth_count{0};
#include "arrange_automation_store.inc"
void publish_gates(){
 automation_muted.store(current?current->song.automation_muted:0);
 automation_curve_muted.store(current?current->song.automation_curve_muted:0);
 if(!automation_take){
  publish_automation(current ? &current->song.automation : nullptr,current ? &current->song.automation_regions : nullptr);
  publish_plugin_automation(current ? &current->song.plugin_automation : nullptr,current ? &current->song.automation_regions : nullptr);
 }
 gate_generation.fetch_add(1);
 unsigned n=0;bool solo=false;
 if(current){for(const auto&t:current->song.tracks)solo|=t.solo;
  for(const auto&c:current->song.clips){
   auto t=std::find_if(current->song.tracks.begin(),current->song.tracks.end(),[&](const ArrangementTrack&t){return t.id==c.track;});
   if(!c.muted&&t!=current->song.tracks.end()&&!t->muted&&(!solo||t->solo))gate_ids[n++].store(c.id);
  }
 }
 unsigned sleeping=0,muted=0,used_count=0;
 if(current)for(const auto&i:current->routing.instruments){
  bool used=false,all=true,all_muted=true;
  for(const auto&b:current->routing.blocks)if(b.second.synth==i.id){
   used=true;bool frozen=false;for(const auto&c:current->song.clips)frozen|=c.frozen_from==b.first;
   auto take=current->freeze_audio.find(b.first);
   if(!frozen&&take!=current->freeze_audio.end()&&take->second.first==i.id){
    bool original_muted=false,has_audio=false;
    for(const auto&c:current->song.clips){
     if(c.id==b.first)original_muted=c.muted;
     if(c.id==take->second.second)has_audio=!c.audio_asset.empty();
    }
    frozen=original_muted&&has_audio;
   }
   all&=frozen;
   for(unsigned k=0;k<n;++k)if(gate_ids[k].load()==b.first)all_muted=false;
  }
  if(used&&all)frozen_synth_ids[sleeping++].store(i.id);
  if(used&&all_muted)muted_synth_ids[muted++].store(i.id);
  if(used)++used_count;
 }
 frozen_synth_count.store(sleeping);
 muted_synth_count.store(muted);
 used_synth_count.store(used_count);
 gate_count.store(n);gate_epoch.store(epoch.load());gate_generation.fetch_add(1);
}
thread_local char error[96];
thread_local uint64_t expected_epoch;
void need_room(State&,unsigned);
void validate_library_setups(const Library&);
void set_error(const char*text){std::snprintf(error,sizeof error,"%s",text);}
#include "pattern_instruments.inc"
am_midi_choice_get getter(){return reinterpret_cast<am_midi_choice_get>(image+0x27e4230);}
template<class T>T field(const void*p,std::size_t n){T v;std::memcpy(&v,static_cast<const char*>(p)+n,sizeof v);return v;}
std::shared_ptr<const State>snapshot(){std::lock_guard<std::mutex>lock(mutex);if(!current)throw std::runtime_error("Patterns unavailable");return current;}
const char*message(Result r){return r==Result::limit?"Pattern library limit":r==Result::stale?"Pattern changed: retry":r==Result::unsupported?"Routing or event unsupported":"Invalid pattern operation";}
template<class F>int edit_state(F function,int(*before_commit)(void*)=nullptr,void*commit_context=nullptr){try{
    uint64_t generation=epoch.load();if(expected_epoch&&generation!=expected_epoch)throw std::runtime_error("Project changed: reopen Patterns");
    auto old=snapshot();if(old->mode==2||old->arr_mode==2)throw std::runtime_error("Newer song data: read only");
    auto next=std::make_shared<State>(*old);next->channel_edit=0;Result result=function(*next);if(result!=Result::ok)throw std::runtime_error(message(result));
    settle_instruments(*next);
    validate_library_setups(next->library);
    result=next->routing.validate(next->library);if(result!=Result::ok)throw std::runtime_error("Pattern or instrument is used by arrangement");
    next->mode=1;std::lock_guard<std::mutex>lock(mutex);if(current!=old||epoch.load()!=generation)throw std::runtime_error("Project changed: retry");
    if(serial.load()==UINT64_MAX)throw std::runtime_error("Pattern receipt exhausted");
    undo.push_back(current);
    if(before_commit&&!before_commit(commit_context)){undo.pop_back();throw std::runtime_error("Parameter reset failed");}
    if(undo.size()>4)undo.erase(undo.begin());
    redo.clear();current=std::move(next);serial.fetch_add(1);publish_gates();error[0]=0;return 1;
}catch(const std::bad_alloc&){set_error("Not enough memory for patterns");return 0;}catch(const std::exception&e){set_error(e.what());return 0;}catch(...){set_error("Pattern operation failed");return 0;}}
template<class F>int edit(F function){return edit_state([&](State&s){return function(s.library);});}
template<class F>int arrange(F function){return edit_state([&](State&s){auto result=function(s.song,s.library);if(result==Result::ok)s.arr_mode=1;return result;});}
void publish(std::shared_ptr<State>value){std::lock_guard<std::mutex>lock(mutex);if(serial.load()==UINT64_MAX)throw std::runtime_error("Pattern receipt exhausted");current=std::move(value);reset_automation();undo.clear();redo.clear();epoch.fetch_add(1);serial.fetch_add(1);publish_gates();}
struct Bytes{const char*data;std::size_t size;};
Bytes archive_string(const void*p){
    unsigned flags=field<unsigned short>(p,22);if(!(flags&(1u<<10)))throw std::runtime_error("Patterns must be a string");
    if(flags&(1u<<12)){unsigned spare=field<unsigned char>(p,21);if(spare>21)throw std::runtime_error("Invalid inline patterns");return {static_cast<const char*>(p),21-spare};}
    auto size=field<uint32_t>(p,0);const char*data=field<const char*>(p,8);if(!data&&size)throw std::runtime_error("Missing patterns");return {data?data:"",size};
}
const char archive_key[]="amPatternsV1";
const char arrangement_key[]="amArrangementV1";
std::shared_ptr<State>capture_archive(void*wrapper){
    auto next=std::make_shared<State>();void*a=wrapper;for(unsigned i=0;i<4;++i){if(!a)throw std::runtime_error("Pattern archive unavailable");a=field<void*>(a,8);}
    if(!a)throw std::runtime_error("Pattern archive unavailable");
    auto cursor=field<uintptr_t>(a,0x150);
    if(cursor<0x38)throw std::runtime_error("Pattern frame unavailable");
    const void*frame=reinterpret_cast<void*>(cursor-0x38);
    if(field<unsigned>(frame,0x30)!=1)throw std::runtime_error("Patterns outside object");
    auto begin=field<uintptr_t>(frame,0),end=field<uintptr_t>(frame,8);
    if(end<begin||(end-begin)%48||(!begin&&end))throw std::runtime_error("Invalid pattern members");
    bool found=false,arr_found=false;std::string library_text,arr_text;
    for(auto at=begin;at<end;at+=48){auto name=archive_string(reinterpret_cast<void*>(at));
        bool is_library=name.size==sizeof(archive_key)-1&&!std::memcmp(name.data,archive_key,name.size);
        bool is_arr=name.size==sizeof(arrangement_key)-1&&!std::memcmp(name.data,arrangement_key,name.size);
        if(!is_library&&!is_arr)continue;
        if((is_library&&found)||(is_arr&&arr_found))throw std::runtime_error("Duplicate song data");
        auto value=archive_string(reinterpret_cast<void*>(at+24));
        if(value.size>(is_arr?1048576u:8u*1024u*1024u+64u))throw std::runtime_error("Song archive too large");
        if(is_library){found=true;library_text.assign(value.data,value.size);}else{arr_found=true;arr_text.assign(value.data,value.size);}
    }
    if(found){Result result=library_decode(library_text,getter(),next->library);
        if(result==Result::unsupported){next->mode=2;next->opaque=std::move(library_text);}
        else if(result!=Result::ok)throw std::runtime_error("Damaged pattern library");else next->mode=1;
    }
    if(next->mode==1)validate_library_setups(next->library);
    if(arr_found){Result result=next->mode==2?Result::unsupported:block_instruments_decode(arr_text,next->library,next->routing);
        if(result==Result::unsupported){next->arr_mode=2;next->arr_opaque=std::move(arr_text);}
        else if(result!=Result::ok)throw std::runtime_error("Damaged arrangement or pattern references");else next->arr_mode=1;
    }
    return next;
}
struct Transaction {std::shared_ptr<State>value;std::exception_ptr failure;bool captured=false;};
thread_local Transaction*transaction;
}
extern "C" void pt_init(uintptr_t base){if(!base)throw std::invalid_argument("Pattern image missing");std::lock_guard<std::mutex>lock(mutex);if(image&&image!=base)throw std::runtime_error("Pattern image changed");image=base;if(!empty_state)empty_state=std::make_shared<State>();if(!current)current=empty_state;}
extern "C" void pt_reset(){std::lock_guard<std::mutex>lock(mutex);current=empty_state;reset_automation();undo.clear();redo.clear();epoch.fetch_add(1);serial.fetch_add(1);publish_gates();}
extern "C" int pt_arr_playback_gates(uint64_t generation,uint64_t*out,unsigned*count){
 if(!out||!count)return 0;
 uint64_t copy[arrangement_clip_limit];
 for(unsigned attempt=0;attempt<4;++attempt){
  auto g=gate_generation.load();if(g&1)continue;
  if(gate_epoch.load()!=generation)return 0;
  unsigned n=gate_count.load();if(n>arrangement_clip_limit)return 0;
  for(unsigned i=0;i<n;++i)copy[i]=gate_ids[i].load();
  if(g==gate_generation.load()){std::copy(copy,copy+n,out);*count=n;return 1;}
 }
 return 0;
}
#include "arrange_automation_api.inc"
extern "C" uint64_t pt_epoch(){return epoch.load();}
extern "C" uint64_t pt_serial(){return serial.load();}
extern "C" int pt_arr_tempo_points(am_arrange_tempo_point*out,unsigned capacity,unsigned*count){
 if(!count)return 0;
 try{auto s=snapshot();if(s->song.tempo.size()>capacity||(!out&&!s->song.tempo.empty()))return 0;
  std::copy(s->song.tempo.begin(),s->song.tempo.end(),out);*count=(unsigned)s->song.tempo.size();return 1;}catch(...){return 0;}
}
extern "C" int pt_arr_tempo_set(const am_arrange_tempo_point*points,unsigned count,uint64_t generation,uint64_t receipt){
 if(count>128||(count&&!points)||generation!=pt_epoch()||!receipt)return 0;
 return edit_state([&](State&s){if(generation!=pt_epoch()||receipt!=pt_serial())return Result::stale;
  for(const auto&c:s.song.clips)if(c.frozen_from)throw std::runtime_error("Unfreeze blocks before changing tempo");
  if(s.song.revision==UINT64_MAX)return Result::limit;
  s.song.tempo.clear();if(count)s.song.tempo.assign(points,points+count);
  auto result=s.song.validate(s.library);if(result==Result::ok){++s.song.revision;s.arr_mode=1;}return result;
 });
}
extern "C" int pt_arr_tempo_at(int64_t tick,double*bpm){
 if(tick<0||!bpm)return 0;
 try{auto s=snapshot();const auto&p=s->song.tempo;if(p.empty())return 0;
  unsigned i=0;while(i+1<p.size()&&p[i+1].tick<=tick)++i;double value=p[i].bpm;
  if(i+1<p.size()&&p[i].curve==AM_TEMPO_LINEAR)value+=(p[i+1].bpm-value)*(double)(tick-p[i].tick)/(p[i+1].tick-p[i].tick);
  *bpm=value;return 1;}catch(...){return 0;}
}
extern "C" void pt_expect_epoch(uint64_t value){expected_epoch=value;}
extern "C" const char*pt_error(){return error;}
extern "C" unsigned pt_pattern_limit(void){return library_limit;}
extern "C" unsigned pt_count(){try{return snapshot()->library.entries.size();}catch(...){return 0;}}
extern "C" int pt_info(unsigned index,pt_entry*out){if(!out)return 0;std::memset(out,0,sizeof *out);try{auto s=snapshot();if(index>=s->library.entries.size())return 0;const auto&e=s->library.entries[index];std::snprintf(out->name,sizeof out->name,"%s",e.name.c_str());out->id=e.pattern.id();out->revision=e.pattern.revision();out->length=e.pattern.length();out->count=e.pattern.events().size();out->part=e.part;return 1;}catch(...){return 0;}}
extern "C" int pt_capture(const pr_note*notes,unsigned count,int64_t length,uint64_t revision,const char*key,const int mapping[128],const int outputs[128],unsigned mode){
    return edit([&](Library&library){
        if((!notes&&count)||!mapping||!outputs||!key||!key[0]||std::strlen(key)>=128||mode>3||count>PR_MAX_EVENTS||length<=0||length>library_tick_limit)return Result::invalid;
        std::vector<Route>routes;for(unsigned pad=0;pad<128;++pad){if(mapping[pad]<0||mapping[pad]>127||outputs[pad]< -1||outputs[pad]>8)return Result::invalid;Route r;r.program_key=key;r.pad=pad;r.source_note=mapping[pad];r.mixer_bus=outputs[pad]<0?-2:outputs[pad]-1;routes.push_back(r);}
        if(mode==3)return library.empty(length,routes,getter());
        std::vector<InputEvent>input;std::vector<Id>selected;
        for(unsigned i=0;i<count;++i){if(notes[i].sound<0||notes[i].sound>=128)return Result::invalid;InputEvent e;e.native=notes[i].event;e.route=notes[i].sound;input.push_back(e);if(notes[i].selected)selected.push_back(i+1);}
        std::shared_ptr<const Snapshot>source;Result result=Snapshot::capture(library.next,"piano-roll-values",revision,length,routes,input,getter(),source);
        if(result!=Result::ok)return result;
        return library.split(source,mode==2?&selected:nullptr,mode==1?SplitBy::mixer:SplitBy::pads,getter());
    });
}
extern "C" int pt_extract(unsigned i,int64_t begin,int64_t end){return edit([&](Library&l){return l.window(i,begin,end,getter());});}
extern "C" int pt_variation(unsigned i){return edit([&](Library&l){return l.variation(i);});}
/* A library index may refer to another pattern after Undo. Validate the edit snapshot before the guarded commit. */
extern "C" int pt_remove_checked(unsigned i,uint64_t receipt){
 return edit([&](Library&l){return receipt==pt_serial()?l.erase(i):Result::stale;});
}
extern "C" int pt_extract_checked(unsigned i,int64_t begin,int64_t end,uint64_t receipt){
 return edit([&](Library&l){return receipt==pt_serial()?l.window(i,begin,end,getter()):Result::stale;});
}
extern "C" int pt_remove(unsigned i){return edit([&](Library&l){return l.erase(i);});}
extern "C" void arrange_audio_player_mix_begin(void) __attribute__((weak));
extern "C" void arrange_audio_player_mix(unsigned,uint64_t,unsigned,float,float) __attribute__((weak));
extern "C" void arrange_audio_player_mix_end(unsigned) __attribute__((weak));
extern "C" void pt_arr_mix_sync(void){if(!arrange_audio_player_mix||!arrange_audio_player_mix_begin||!arrange_audio_player_mix_end)return;try{auto s=snapshot();unsigned n=0;arrange_audio_player_mix_begin();for(const auto&c:s->song.clips){auto m=s->routing.blocks.at(c.id).audio_mix;if(!c.audio_asset.compare(0,15,"Freeze3/Import-")&&m.output==255)m.output=0;if(c.audio_asset.empty()){for(const auto&t:s->song.tracks)if(t.id==c.track){m=InstrumentMix(t.out,t.level,t.pan);break;}}arrange_audio_player_mix(n++,c.id,m.output,m.level<=-600?-1000.f:float(m.level)/10.f,float(m.pan)/50.f);}arrange_audio_player_mix_end(n);}catch(...){}}
extern "C" uint64_t pt_arr_mix_serial(void){return mix_serial.load();}
extern "C" int pt_arr_track_mix(uint64_t id,unsigned out,int level,int pan){
 if((out>8&&out!=255)||level<-600||level>60||pan<-50||pan>50)return 0;
 try{
  std::lock_guard<std::mutex>lock(mutex);
  if(!current||current->mode==2||current->arr_mode==2)return 0;
  auto next=std::make_shared<State>(*current);
  auto track=std::find_if(next->song.tracks.begin(),next->song.tracks.end(),
      [id](const ArrangementTrack&t){return t.id==id;});
  if(track==next->song.tracks.end())return 0;
  auto route=next->routing.synth_outputs.find(id);
  if(route!=next->routing.synth_outputs.end()){
   auto i=find_synth(*next,next->routing.synth_slots.at(route->second-1));
   if(!i||out>8)return 0;
   i->mix=InstrumentMix(out,level,pan);i->sound.output=out;
  }else{
  track->out=out;track->level=level;track->pan=pan;
  if(auto i=find_synth(*next,source_synth(*next,id))){
   i->mix=InstrumentMix(out==255?i->mix.output:out,level,pan);
   i->sound.output=i->mix.output;
   if(i->follow_input){
    i->direct_output=out!=255;
    if(!i->direct_output){
     for(auto&row:next->song.tracks)if(source_synth(*next,row.id)==i->id)row.out=255;
    }
   }
  }
  for(const auto&c:next->song.clips)if(c.track==id&&!c.audio_asset.empty())
   next->routing.blocks.at(c.id).audio_mix=InstrumentMix(out,level,pan);
  }
  settle_instruments(*next);
  if(next->routing.validate(next->library)!=Result::ok)return 0;
  next->mode=1;next->arr_mode=1;current=std::move(next);
 }catch(...){return 0;}
 mix_serial.fetch_add(1);pt_arr_mix_sync();return 1;
}
extern "C" int pt_arr_track_move(uint64_t id,unsigned index){return arrange([&](Arrangement&a,const Library&l){return a.move_track(id,index,l);});}
extern "C" int pt_history(int direction){try{std::lock_guard<std::mutex>lock(mutex);if(expected_epoch&&expected_epoch!=epoch.load())throw std::runtime_error("Project changed: reopen Patterns");auto&from=direction<0?undo:redo;auto&to=direction<0?redo:undo;if(from.empty())throw std::runtime_error("No pattern history");if(serial.load()==UINT64_MAX)throw std::runtime_error("Pattern receipt exhausted");
 auto live=current;auto restored=std::make_shared<State>(*from.back());
 Id channel=direction<0?live->channel_edit:restored->channel_edit;
 /* Generic arrangement Undo keeps live mix, but an explicit channel edit owns
  * its own mix Undo. A later non-Undo row-mix gesture still takes precedence. */
 if(direction<0&&channel){auto p=find_synth(*live,channel);const auto&m=live->channel_edit_mix;
  if(!p||p->mix.output!=m.output||p->mix.level!=m.level||p->mix.pan!=m.pan)channel=0;
 }
 for(auto&t:restored->song.tracks)for(const auto&p:live->song.tracks)if(p.id==t.id){t.out=p.out;t.level=p.level;t.pan=p.pan;}
 for(auto&i:restored->routing.instruments)if(auto p=find_synth(*live,i.id)){if(i.id!=channel)i.mix=p->mix;i.direct_output=i.follow_input&&p->direct_output;i.sound.output=i.mix.output;}
 for(auto&b:restored->routing.blocks){auto p=live->routing.blocks.find(b.first);if(p!=live->routing.blocks.end())b.second.audio_mix=p->second.audio_mix;}
 restored->routing.next_instrument=std::max(restored->routing.next_instrument,live->routing.next_instrument);settle_instruments(*restored);
 if(restored->routing.validate(restored->library)!=Result::ok)throw std::runtime_error("Invalid instrument history");
 to.push_back(current);current=std::move(restored);from.pop_back();serial.fetch_add(1);publish_gates();error[0]=0;return 1;
 }catch(const std::exception&e){set_error(e.what());return 0;}}
static int pattern_notes(const Pattern&p,pr_note*out,unsigned capacity,unsigned char loaded[128]){
    if(p.events().size()>capacity||(!out&&!p.events().empty()))return -1;
    if(loaded)std::memset(loaded,0,128);
    unsigned i=0;for(const auto&e:p.events()){am_midi_event decoded{};if(!am_midi_event_copy(&e.native,getter(),AM_MIDI_EVENT_NOTE_ON,&decoded))return -1;
        auto&n=out[i++];std::memset(&n,0,sizeof n);n.event=e.native;n.sound=p.routes()[e.route].pad;n.tune=decoded.tune;n.slice=decoded.slice;/* Match native Events/Piano Roll: bit0 Chop, bit1 Levels. These
         * are derived view flags, not persisted event type IDs. */
        unsigned mask=e.native.data[4]|unsigned(e.native.data[5])<<8;
        const unsigned levels=(1u<<0)|(1u<<2)|(1u<<7)|(1u<<8)|(1u<<14);
        n.flags=(mask&0x8000?1u:0u)|((mask&levels)||e.native.data[0x22]!=100||(e.native.data[0x24]&7)||e.native.data[0x23]<128?2u:0u);}
    if(loaded)for(const auto&e:p.events())loaded[p.routes()[e.route].pad]=1;
    return int(i);
}
extern "C" int pt_notes(unsigned index,pr_note*out,unsigned capacity,unsigned char loaded[128]){try{
    auto s=snapshot();if(index>=s->library.entries.size())return -1;return pattern_notes(s->library.entries[index].pattern,out,capacity,loaded);
}catch(...){return -1;}}
#include "pattern_clip_window.inc"
extern "C" int pt_pattern_source_pads(uint64_t mask[2]){if(!mask)return 0;mask[0]=mask[1]=0;try{
 auto s=snapshot();for(const auto&e:s->library.entries)for(const auto&note:e.pattern.events()){
  if(note.route>=e.pattern.routes().size())return 0;
  unsigned pad=e.pattern.routes()[note.route].pad;if(pad>=128)return 0;
  mask[pad/64]|=UINT64_C(1)<<(pad%64);
 }return 1;}catch(...){return 0;}}
extern "C" int workflow_pads_mapping(char*,unsigned,int[128]) __attribute__((weak));
namespace {
/* Existing routes remain authoritative. Extend only from the same verified Program/map. */
bool pad_route_extension(const Pattern&p,std::vector<Route>&routes){
 char key[128];int map[128];if(!workflow_pads_mapping||!workflow_pads_mapping(key,sizeof key,map)||p.routes().empty())return false;
 for(const auto&r:p.routes())if(r.program_key!=key||r.pad>=128||map[r.pad]!=(int)r.source_note)return false;
 bool used[128]{};for(unsigned pad=0;pad<128;++pad)if(map[pad]>=0){if(map[pad]>=128||used[map[pad]])return false;used[map[pad]]=true;}
 routes=p.routes();for(unsigned pad=0;pad<128;++pad){if(map[pad]<0)continue;bool have=false;for(const auto&r:routes)if(r.pad==pad)have=true;if(have)continue;
  Route r;r.program_key=key;r.pad=pad;r.source_note=(unsigned)map[pad];routes.push_back(r);
 }return true;
}
}
extern "C" int pt_pad_targets(unsigned index,int out[128]){if(!out)return 0;std::fill(out,out+128,-1);try{auto s=snapshot();if(index>=s->library.entries.size())return 0;const auto&p=s->library.entries[index].pattern;std::vector<Route>routes;if(!pad_route_extension(p,routes))routes=p.routes();unsigned count=0;for(const auto&r:routes)if(r.pad<128&&r.source_note<128){out[r.pad]=(int)r.source_note;}for(unsigned pad=0;pad<128;++pad)count+=out[pad]>=0;return (int)count;}catch(...){return 0;}}
extern "C" int pt_note_number(unsigned index,int pad){try{auto s=snapshot();if(index>=s->library.entries.size())return -1;for(const auto&r:s->library.entries[index].pattern.routes())if(int(r.pad)==pad)return r.source_note;std::vector<Route>routes;if(pad_route_extension(s->library.entries[index].pattern,routes))for(const auto&r:routes)if(int(r.pad)==pad)return r.source_note;}catch(...){}return -1;}
extern "C" int pt_pad_number(unsigned index,int note){try{auto s=snapshot();if(index>=s->library.entries.size())return -1;int pad=-1;for(const auto&r:s->library.entries[index].pattern.routes())if(int(r.source_note)==note){if(pad>=0&&pad!=int(r.pad))return -1;pad=r.pad;}return pad;}catch(...){return -1;}}
extern "C" int pt_pattern_synth_pad(unsigned index,const char*key,unsigned carrier){try{
 if(!key||!key[0]||::strnlen(key,128)>=128||carrier>=128)return -1;
 auto s=snapshot();if(index>=s->library.entries.size())return -1;
 const auto&routes=s->library.entries[index].pattern.routes();if(routes.empty())return -1;
 for(const auto&r:routes)if(r.program_key!=key||r.pad!=carrier)return -1;
 return (int)carrier;
}catch(...){return -1;}}

extern "C" int pt_encode(unsigned index,const pr_note*n,step_event*out){
    if(!n||!out||n->tune< -120||n->tune>120||n->slice<0||n->slice>128)return 0;
    int note=pt_note_number(index,n->sound);if(note<0)return 0;step_event e=n->event;e.data[32]=note;
    am_midi_event old{};if(!am_midi_event_copy(&e,getter(),AM_MIDI_EVENT_NOTE_ON,&old))return 0;
    auto setter=reinterpret_cast<void(*)(void*,int,int,int)>(image+0x27e4400);
    if(old.tune!=n->tune)setter(e.data+4,0,0,n->tune);
    if(old.slice!=n->slice){if(!n->slice)return 0;setter(e.data+4,15,0,n->slice);}
    *out=e;return 1;
}
static int commit_pattern(unsigned index,const pr_plan*plan,Id clip,uint64_t receipt){if(!plan||plan->removed_count>PR_MAX_EVENTS||plan->added_count>PR_MAX_EVENTS||(!plan->removed&&plan->removed_count)||(!plan->added&&plan->added_count))return 0;return edit_state([&](State&s){auto&l=s.library;
    if(clip&&(!receipt||receipt!=serial.load()))return Result::stale;
    std::vector<step_event>removed,added;if(plan->removed_count)removed.assign(plan->removed,plan->removed+plan->removed_count);if(plan->added_count)added.assign(plan->added,plan->added+plan->added_count);
    if(index>=l.entries.size())return Result::invalid;
    if(clip){auto c=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&v){return v.id==clip;});
        if(c==s.song.clips.end()||c->pattern!=l.entries[index].pattern.id()||!c->audio_asset.empty())return Result::stale;
        if(plan->revision!=l.entries[index].pattern.revision())return Result::stale;
        auto result=materialize_clip_window(s,clip,index);if(result!=Result::ok)return result;}
    if(l.entries[index].link>=0)throw std::runtime_error("Seq block: edit in Seq or Select pads");
    auto&p=l.entries[index].pattern;bool needs_routes=false;for(const auto&e:added){bool found=false;for(const auto&r:p.routes())if(r.source_note==e.data[32])found=true;if(!found)needs_routes=true;}
    if(plan->paste_length){
        if(plan->revision!=p.revision())return Result::stale;
        if(plan->paste_length<=p.length()||plan->paste_length>INT64_C(960)*128*64||!plan->added_count||plan->removed_count)return Result::invalid;
        Pattern value;auto result=Pattern::restore(p.id(),p.parent(),p.revision(),plan->paste_length,p.routes(),p.events(),getter(),value);
        if(result!=Result::ok)return result;
        p=std::move(value);
    }
    if(needs_routes){std::vector<Route>routes;if(!pad_route_extension(p,routes))return Result::stale;Pattern value;auto result=Pattern::restore(p.id(),p.parent(),p.revision(),p.length(),routes,p.events(),getter(),value);if(result!=Result::ok)return result;p=std::move(value);}
    auto result=l.edit(index,plan->revision,removed,added,getter());if(result!=Result::ok)return result;
    if(clip&&plan->paste_length){
        auto c=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&v){return v.id==clip;});
        if(c==s.song.clips.end()||c->pattern!=l.entries[index].pattern.id()||!c->audio_asset.empty())return Result::stale;
        const auto&value=l.entries[index].pattern;int64_t extent=c->length;
        for(const auto&e:added){int64_t gate;std::memcpy(&gate,e.data+24,8);
            int64_t onset=(e.time-c->offset)%value.length();if(onset<0)onset+=value.length();
            if(gate<0||onset>library_tick_limit-gate)return Result::limit;
            extent=std::max(extent,onset+std::max<int64_t>(1,gate));}
        if(extent>library_tick_limit-c->start||s.song.revision==UINT64_MAX)return Result::limit;
        if(extent>c->length){c->length=extent;s.song.length=std::max(s.song.length,c->start+extent);++s.song.revision;s.arr_mode=1;
            if(s.song.validate(l)!=Result::ok)throw std::runtime_error("Paste overlaps the next MIDI block");}
    }
    return Result::ok;
});}
extern "C" int pt_commit(unsigned index,const pr_plan*plan){return commit_pattern(index,plan,0,0);}
extern "C" int pt_commit_clip(unsigned index,const pr_plan*plan,uint64_t clip,uint64_t receipt){if(!clip)return 0;return commit_pattern(index,plan,clip,receipt);}
extern "C" int pt_arr_info(pt_arrangement*out){if(!out)return 0;std::memset(out,0,sizeof *out);try{auto s=snapshot();out->revision=s->song.revision;out->length=s->song.length;out->tracks=s->song.tracks.size();out->clips=s->song.clips.size();out->read_only=s->mode==2||s->arr_mode==2;return 1;}catch(...){return 0;}}
extern "C" int pt_arr_requires_synth(void){try{
 auto s=snapshot();bool solo=false;for(const auto&t:s->song.tracks)solo|=t.solo;
 for(const auto&t:s->song.tracks)if(!t.muted&&(!solo||t.solo))for(const auto&c:s->song.clips)if(c.track==t.id&&!c.muted&&c.audio_asset.empty()){
  if(!playback_block_binding(s->routing,c.id).synth)continue;
  for(const auto&e:s->library.entries)if(e.pattern.id()==c.pattern&&!e.pattern.events().empty())return 1;
 }
 return 0;
 }catch(...){return -1;}}
extern "C" int pt_arr_track_at(unsigned index,pt_arr_track*out){if(!out)return 0;std::memset(out,0,sizeof *out);try{auto s=snapshot();if(index>=s->song.tracks.size())return 0;const auto&t=s->song.tracks[index];out->id=t.id;std::snprintf(out->name,sizeof out->name,"%s",t.name.c_str());out->muted=t.muted;out->solo=t.solo;out->out=t.instrument.synth&&(t.out==255||(!t.out&&t.instrument.output))?t.instrument.output:t.out;out->level=t.level;out->pan=t.pan;if(auto i=find_synth(*s,source_synth(*s,t.id))){out->through_source=synth_source_output(*s,*i);out->out=out->through_source?255:i->mix.output;out->level=i->mix.level;out->pan=i->mix.pan;}auto route=s->routing.synth_outputs.find(t.id);if(route!=s->routing.synth_outputs.end()){
 out->synth_slot=route->second;out->through_source=0;out->out=0;
 if(auto i=find_synth(*s,s->routing.synth_slots.at(route->second-1))){
  out->out=i->mix.output;out->level=i->mix.level;out->pan=i->mix.pan;
 }else{out->missing_instrument=1;return 1;}
}out->missing_instrument=track_has_unassigned_midi(s->routing,s->library,t.id);return 1;}catch(...){return 0;}}
extern "C" int pt_arr_clip_at(unsigned index,pt_arr_clip*out){if(!out)return 0;std::memset(out,0,sizeof *out);try{auto s=snapshot();if(index>=s->song.clips.size())return 0;const auto&c=s->song.clips[index];out->id=c.id;out->track=c.track;out->pattern=c.pattern;out->start=c.start;out->length=c.length;out->offset=c.offset;out->muted=c.muted;out->audio=!c.audio_asset.empty();out->audio_ticks=c.audio_edit.end?c.audio_edit.span:c.audio_ticks;out->audio_frames=c.audio_frames;out->audio_rate=c.audio_rate;out->source_bpm=c.source_bpm;clip_binding_value(*s,c.id,*out);out->frozen=c.frozen_from?2:0;for(const auto&v:s->song.clips)if(v.frozen_from==c.id)out->frozen=1;return 1;}catch(...){return 0;}}
extern "C" int pt_arr_clips_mute(const uint64_t*ids,unsigned n,int muted){
 if(!ids||!n||n>arrangement_clip_limit)return 0;
 return edit_state([&](State&s){for(unsigned i=0;i<n;++i){auto r=s.song.clip_state(ids[i],muted!=0,s.library);if(r!=Result::ok)return r;}return Result::ok;});
}
extern "C" int pt_arr_tracks_toggle_mute(const uint64_t*ids,unsigned n,int*muted){
 if(!ids||!n||n>arrangement_track_limit||!muted)return 0;
 bool value=false;
 int ok=edit_state([&](State&s){std::set<Id>rows(ids,ids+n);
  for(auto id:rows){auto t=std::find_if(s.song.tracks.begin(),s.song.tracks.end(),[&](const ArrangementTrack&t){return t.id==id;});
   if(t==s.song.tracks.end())return Result::invalid;
   value|=!t->muted;
  }
  for(auto&t:s.song.tracks)if(rows.count(t.id))t.muted=value;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  ++s.song.revision;return Result::ok;
 });if(ok)*muted=value;return ok;
}
extern "C" int pt_arr_clip_asset(uint64_t id,char*out,size_t size){if(!out||!size)return 0;out[0]=0;try{auto s=snapshot();for(const auto&c:s->song.clips)if(c.id==id){std::snprintf(out,size,"%s",c.audio_asset.c_str());return 1;}}catch(...){}return 0;}
extern "C" int pt_arr_clip_by_id(uint64_t id,pt_arr_clip*out){if(!out)return 0;std::memset(out,0,sizeof *out);try{auto s=snapshot();for(const auto&c:s->song.clips)if(c.id==id){out->id=c.id;out->track=c.track;out->pattern=c.pattern;out->start=c.start;out->length=c.length;out->offset=c.offset;out->muted=c.muted;out->audio=!c.audio_asset.empty();out->audio_ticks=c.audio_edit.end?c.audio_edit.span:c.audio_ticks;out->audio_frames=c.audio_frames;out->audio_rate=c.audio_rate;out->source_bpm=c.source_bpm;clip_binding_value(*s,c.id,*out);out->frozen=c.frozen_from?2:0;for(const auto&v:s->song.clips)if(v.frozen_from==c.id)out->frozen=1;return 1;}}catch(...){}return 0;}
extern "C" int pt_pattern_index(uint64_t id){try{auto s=snapshot();for(unsigned i=0;i<s->library.entries.size();++i)if(s->library.entries[i].pattern.id()==id)return (int)i;}catch(...){}return -1;}
static Result record_audio(State&s,const pt_arr_audio_take*takes,unsigned count,Id&first,unsigned resolved[3],bool overlap=false){
  auto original_tracks=s.song.tracks.size();std::array<Id,32>dest{};for(unsigned i=0;i<original_tracks;++i)dest[i]=s.song.tracks[i].id;
  for(unsigned i=0;i<count;++i){const auto&t=takes[i];if(t.track>=32||t.start<0||t.length<=0||t.length>library_tick_limit-t.start||::strnlen(t.asset,128)>=128||!t.asset[0])return Result::invalid;
   if(!dest[t.track]){auto r=s.song.add_track("Audio "+std::to_string(s.song.tracks.size()+1),s.library,dest[t.track]);if(r!=Result::ok)return r;}
   if(t.start+t.length>s.song.length){auto r=s.song.song_length(t.start+t.length,s.library);if(r!=Result::ok)return r;}
   if(s.song.clips.size()>=arrangement_clip_limit||s.song.next==UINT64_MAX||s.song.revision==UINT64_MAX)return Result::limit;
   /* Recording over MIDI keeps both blocks; existing audio still needs a free audio window. */
   for(const auto&e:s.song.clips)if(!overlap&&!e.audio_asset.empty()&&e.track==dest[t.track]&&e.start<t.start+t.length&&t.start<e.start+e.length)return Result::invalid;
   ArrangementClip c;c.id=s.song.next++;c.track=dest[t.track];c.start=t.start;c.length=t.length;c.audio_asset=t.asset;c.audio_frames=t.frames;c.audio_ticks=t.length;c.audio_rate=t.rate;c.audio_pad=t.pad;c.audio_sources=t.sources;c.audio_tap=t.tap;
   for(unsigned row=0;row<s.song.tracks.size();++row)if(s.song.tracks[row].id==c.track)resolved[i]=row;
   s.song.clips.push_back(c);++s.song.revision;if(!first)first=c.id;
  }s.arr_mode=1;return s.song.validate(s.library);
}
extern "C" int pt_arr_synth_frozen(uint64_t id,uint64_t generation){
 auto v=gate_generation.load();if((v&1)||generation!=gate_epoch.load())return 0;
 bool found=false;unsigned n=frozen_synth_count.load();if(n>8)return 0;
 for(unsigned i=0;i<n;++i)found|=frozen_synth_ids[i].load()==id;
 return found&&v==gate_generation.load()&&generation==gate_epoch.load();
}
extern "C" int pt_arr_freeze_commit(const uint64_t*ids,const pt_arr_audio_take*takes,unsigned count,uint64_t generation,uint64_t receipt){
 if(!ids||!takes||!count||count>arrangement_clip_limit||generation!=pt_epoch())return 0;
 return edit_state([&](State&s){
  if(generation!=pt_epoch()||receipt!=pt_serial())return Result::stale;
  if(count>arrangement_clip_limit-s.song.clips.size()||s.song.revision==UINT64_MAX)return Result::limit;
  std::set<Id>seen;std::map<Id,Id>audio_rows;
  for(auto it=s.freeze_audio.begin();it!=s.freeze_audio.end();){
   if(!s.routing.blocks.count(it->first)||!s.routing.blocks.count(it->second.second))
    it=s.freeze_audio.erase(it);
   else ++it;
  }
  for(unsigned n=0;n<count;++n){
   if(!seen.insert(ids[n]).second)return Result::invalid;
   auto original=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==ids[n];});
   if(original==s.song.clips.end()||!original->audio_asset.empty())return Result::invalid;
   if(!audio_rows.count(original->track)){
    if(s.song.tracks.size()>=arrangement_track_limit||s.song.next==UINT64_MAX)return Result::limit;
    ArrangementTrack row;for(const auto&t:s.song.tracks)if(t.id==original->track)row=t;
    Id source=row.id;row.id=s.song.next++;row.name="Freeze "+std::to_string(s.song.tracks.size()+1);row.instrument=TrackInstrument{};
    audio_rows[source]=row.id;s.routing.sources[row.id]=0;s.song.tracks.push_back(row);
   }
   for(const auto&c:s.song.clips)if(c.frozen_from==ids[n])return Result::invalid;
   const auto&t=takes[n];if(!t.asset[0]||::strnlen(t.asset,128)>=128||t.start!=original->start||t.length<original->length||t.length>library_tick_limit-t.start||!t.frames||t.rate!=44100)return Result::invalid;
   if(s.song.next==UINT64_MAX)return Result::limit;
   ArrangementClip c;c.id=s.song.next++;c.track=audio_rows.at(original->track);c.start=t.start;c.length=c.audio_ticks=t.length;
   c.audio_asset=t.asset;c.audio_frames=t.frames;c.audio_rate=t.rate;c.audio_pad=0;c.audio_sources=1;
   c.source_bpm=t.bpm;c.muted=original->muted;
   original->muted=true;BlockInstrument b;auto binding=s.routing.blocks.find(original->id);
   if(binding==s.routing.blocks.end())return Result::stale;
   if(binding->second.synth)s.freeze_audio[original->id]={binding->second.synth,c.id};
   b.audio_mix=binding->second.synth?binding->second.audio_mix:InstrumentMix(0,0,0);
   if(!binding->second.synth)for(auto&row:s.song.tracks)if(row.id==c.track){row.out=0;row.level=0;row.pan=0;}
   if(binding->second.synth){bool found=false;for(const auto&i:s.routing.instruments)if(i.id==binding->second.synth){b.audio_mix=i.mix;if(i.follow_input){mixer_project mix;int pending=0;if(!sample_record_mix_snapshot||!sample_record_mix_snapshot(&mix,&pending)||pending)throw std::runtime_error("Wait for current Synth Mixer settings");const auto&m=mix.source[SOURCE_SYNTH].mix;b.audio_mix=InstrumentMix(mix.source_output[SOURCE_SYNTH],std::isfinite(m.level_db)?int(std::lround(m.level_db*10)):-600,int(std::lround(m.pan*50)));c.muted=c.muted||(!m.solo&&m.mute)||!mix.source_monitor[SOURCE_SYNTH]||!std::isfinite(m.level_db);}bool solo=false;for(const auto&v:s.routing.instruments)solo|=v.solo;c.muted=c.muted||i.mute||(solo&&!i.solo);found=true;}if(!found)return Result::stale;}
   s.routing.blocks.emplace(c.id,b);s.song.clips.push_back(c);s.song.length=std::max(s.song.length,c.start+c.length);
  }
  if(s.song.tempo.empty()){if(!std::isfinite(takes[0].bpm)||takes[0].bpm<20||takes[0].bpm>999)return Result::invalid;s.song.tempo.push_back(am_arrange_tempo_point{0,takes[0].bpm,AM_TEMPO_STEP});}
  ++s.song.revision;s.arr_mode=1;return Result::ok;
 });
}
extern "C" int pt_arr_unfreeze(const uint64_t*ids,unsigned count,uint64_t generation,uint64_t receipt){
 if(!ids||!count||count>arrangement_clip_limit||generation!=pt_epoch())return 0;
 return edit_state([&](State&s){
  if(generation!=pt_epoch()||receipt!=pt_serial())return Result::stale;
  std::set<Id>remove;
  for(unsigned n=0;n<count;++n){bool found=false;
   for(const auto&c:s.song.clips)if(c.frozen_from&&(c.id==ids[n]||c.frozen_from==ids[n])){
    found=true;remove.insert(c.id);for(auto&original:s.song.clips)if(original.id==c.frozen_from)original.muted=c.frozen_was_muted;
   }
   if(!found)return Result::invalid;
  }
  if(s.song.revision==UINT64_MAX)return Result::limit;
  s.song.clips.erase(std::remove_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return remove.count(c.id);}),s.song.clips.end());
  for(auto id:remove)s.routing.blocks.erase(id);
  ++s.song.revision;s.arr_mode=1;return Result::ok;
 });
}
extern "C" int pt_arr_add_audio(const pt_arr_audio_take*takes,unsigned count,uint64_t generation,uint64_t revision,uint64_t*out,unsigned resolved_tracks[3]){
 if(!resolved_tracks||!takes||!count||count>3||!out||generation!=pt_epoch())return 0;
 Id first=0;unsigned resolved[3]{};int ok=edit_state([&](State&s){
  if(s.song.revision!=revision)return Result::stale;
  return record_audio(s,takes,count,first,resolved);
 });if(ok){*out=first;std::memcpy(resolved_tracks,resolved,count*sizeof(unsigned));}return ok;
}
extern "C" int pt_arr_import_audio(const pt_arr_audio_take*take,uint64_t generation,uint64_t revision,uint64_t*out){
 if(!take||!out||generation!=pt_epoch())return 0;
 Id id=0;unsigned rows[3]{};int ok=edit_state([&](State&s){if(s.song.revision!=revision)return Result::stale;uint64_t used=0;std::set<std::string>assets;
 for(const auto&c:s.song.clips)if(!c.audio_asset.empty()&&assets.insert(c.audio_asset).second)used+=c.audio_frames;
 if(used>256u*1024u*1024u/8||take->frames>256u*1024u*1024u/8-used)throw std::runtime_error("Arrange audio memory budget exceeded");
 return record_audio(s,take,1,id,rows,true);});if(ok)*out=id;return ok;
}
#include "arrange_audio_join_model.inc"
extern "C" int pt_arr_add_track(const char*name,uint64_t*out){if(!name||!out||::strnlen(name,32)>=32)return 0;Id id=0;int ok=arrange([&](Arrangement&a,const Library&l){return a.add_track(name,l,id);});if(ok)*out=id;return ok;}
extern "C" int pt_arr_add_clip(uint64_t track,unsigned pattern,int64_t start,int64_t length,uint64_t*out){if(!out)return 0;Id id=0;int ok=arrange([&](Arrangement&a,const Library&l){if(pattern>=l.entries.size())return Result::invalid;return a.add_clip(track,l.entries[pattern].pattern.id(),start,length,0,l,id);});if(ok)*out=id;return ok;}
extern "C" int pt_arr_move(uint64_t id,uint64_t track,int64_t start){return arrange([&](Arrangement&a,const Library&l){return a.move_clip(id,track,start,l);});}
namespace {
Result clone_clip_pattern(State&s,Id source,Id&out){
 if(s.library.entries.size()>=library_limit)throw std::runtime_error("Project pattern limit (255): remove unused patterns");
 unsigned index=0;while(index<s.library.entries.size()&&s.library.entries[index].pattern.id()!=source)++index;
 auto result=s.library.variation(index);if(result==Result::ok)out=s.library.entries.back().pattern.id();return result;
}
Result paste_independent(State&s,const pt_arr_clip&source,Id track,int64_t start,Id&out){
 if(start<0||source.length<=0||source.length>library_tick_limit-start)return Result::invalid;
 if(start+source.length>s.song.length){auto r=s.song.song_length(start+source.length,s.library);if(r!=Result::ok)return r;}
 Result result;
 if(source.audio)result=s.song.copy_clip(source.id,track,start,s.library,out);
 else{Id pattern=0;result=clone_clip_pattern(s,source.pattern,pattern);if(result!=Result::ok)return result;result=s.song.add_clip(track,pattern,start,source.length,source.offset,s.library,out);if(result==Result::ok)paste_block_binding(s,source,out);}
 if(result==Result::ok)for(auto&c:s.song.clips)if(c.id==out)c.source_bpm=source.source_bpm;
 if(result==Result::ok&&source.muted)result=s.song.clip_state(out,true,s.library);
 if(result==Result::ok)s.arr_mode=1;
 return result;
}
}
extern "C" int pt_arr_paste_independent(const pt_arr_clip*source,uint64_t track,int64_t start,uint64_t*out){
 if(!source||!out||source->muted>1||!pt_sequence_mutes_refresh())return 0;
 auto value=*source;Id id=0;int ok=edit_state([&](State&s){return paste_independent(s,value,track,start,id);});if(ok)*out=id;return ok;
}
extern "C" int pt_arr_copy_independent(uint64_t source,uint64_t track,int64_t start,uint64_t*out){
 pt_arr_clip clip;if(!pt_arr_clip_by_id(source,&clip))return 0;return pt_arr_paste_independent(&clip,track,start,out);
}
extern "C" int pt_arr_copy(uint64_t source,uint64_t track,int64_t start,uint64_t*out){if(!out)return 0;Id id=0;int ok=edit_state([&](State&s){auto r=s.routing.copy_clip(source,track,start,s.library,id);if(r==Result::ok)s.arr_mode=1;return r;});if(ok)*out=id;return ok;}
extern "C" int pt_arr_paste(const pt_arr_clip*source,uint64_t track,int64_t start,uint64_t*out){if(!source||!out||source->muted>1)return 0;auto value=*source;Id id=0;int ok=edit_state([&](State&s){auto r=value.audio?s.routing.copy_clip(value.id,track,start,s.library,id):s.song.add_clip(track,value.pattern,start,value.length,value.offset,s.library,id);if(r==Result::ok&&!value.audio){paste_block_binding(s,value,id);s.song.clips.back().source_bpm=value.source_bpm;if(value.muted)r=s.song.clip_state(id,true,s.library);}if(r==Result::ok)s.arr_mode=1;return r;});if(ok)*out=id;return ok;}
extern "C" int pt_arr_edit_audio_clip(uint64_t id,uint64_t track,int64_t start,int64_t length,int64_t offset,uint64_t revision){return edit_state([&](State&s){
 if(s.song.revision!=revision)return Result::stale;
 for(auto&c:s.song.clips)if(c.id==id){if(c.audio_asset.empty()||start<0||length>library_tick_limit-start||offset<0||length<=0||offset>=(c.audio_edit.end?c.audio_edit.span:c.audio_ticks)||length>(c.audio_edit.end?c.audio_edit.span:c.audio_ticks)-offset||s.song.revision==UINT64_MAX)return Result::invalid;c.track=track;c.start=start;c.length=length;c.offset=offset;s.song.length=std::max(s.song.length,start+length);++s.song.revision;s.arr_mode=1;return s.song.validate(s.library);}
 return Result::invalid;
});}
extern "C" int pt_arr_audio_parameters(uint64_t id,pt_audio_edit*out){
 if(!out)return 0;
 try{auto s=snapshot();for(const auto&c:s->song.clips)if(c.id==id&&!c.audio_asset.empty()){
  auto e=c.audio_edit;if(!e.end){e.first=0;e.end=c.audio_frames;e.span=c.audio_ticks;}
  *out={e.first,e.end,e.span,e.fade_in,e.fade_out,e.pitch,e.gain,e.warp,e.reverse,e.crossfade,e.curve,e.normalize};return 1;
 }}catch(...){}return 0;
}
static int set_audio_placement(uint64_t id,const pt_audio_edit*value,int64_t start,int64_t offset,int64_t length,double bpm,uint64_t revision){
 if(!value||!std::isfinite(bpm)||bpm<20||bpm>999)return 0;
 auto e=*value;
 return edit_state([&](State&s){
  if(s.song.revision!=revision)return Result::stale;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  for(auto&c:s.song.clips)if(c.id==id){
   const int64_t at=start<0?c.start:start;
   if(c.audio_asset.empty()||at>=library_tick_limit||length<=0||offset<0||length>library_tick_limit-at)return Result::invalid;
   c.start=at;
   auto&v=c.audio_edit;v.first=e.first;v.end=e.end;v.span=e.span;v.fade_in=e.fade_in;v.fade_out=e.fade_out;v.pitch=e.pitch;v.gain=e.gain;v.warp=e.warp;v.reverse=e.reverse;v.crossfade=e.crossfade;v.curve=e.curve;v.normalize=e.normalize;
   c.offset=offset;c.length=length;if(!c.source_bpm)c.source_bpm=bpm;
   s.song.length=std::max(s.song.length,c.start+c.length);++s.song.revision;s.arr_mode=1;return s.song.validate(s.library);
  }return Result::invalid;
 });
}
extern "C" int pt_arr_set_audio_parameters(uint64_t id,const pt_audio_edit*value,int64_t offset,int64_t length,double bpm,uint64_t revision){
 return set_audio_placement(id,value,-1,offset,length,bpm,revision);
}
extern "C" int pt_arr_set_audio_placement(uint64_t id,const pt_audio_edit*value,int64_t start,int64_t offset,int64_t length,double bpm,uint64_t revision){
 return start>=0&&set_audio_placement(id,value,start,offset,length,bpm,revision);
}
extern "C" int pt_arr_resize(uint64_t id,int64_t length){return arrange([&](Arrangement&a,const Library&l){
 for(const auto&c:a.clips){if(c.id==id){if(length<=0||length>library_tick_limit-c.start)return Result::invalid;a.length=std::max(a.length,c.start+length);return a.resize_clip(id,length,l);}}
 return Result::stale;});}
extern "C" int pt_arr_cut(uint64_t clip,int64_t cursor,uint64_t*out){if(!out)return 0;Id id=0;int ok=edit_state([&](State&s){auto r=s.routing.cut_clip(clip,cursor,s.library,id);if(r==Result::ok)s.arr_mode=1;return r;});if(ok)*out=id;return ok;}
#include "arrange_join_patterns.inc"
extern "C" int pt_arr_remove(uint64_t id){return arrange([&](Arrangement&a,const Library&l){return a.erase_clip(id,l);});}
extern "C" int pt_arr_remove_track(uint64_t id){return arrange([&](Arrangement&a,const Library&l){return a.erase_track(id,l);});}
/* Several blocks in one Undo step. mode 0 move by (dt,drow), 1 copy by (dt,drow), 2 delete, 3 independent copy. */
extern "C" int pt_arr_multi(const uint64_t*ids,unsigned n,int64_t dt,int drow,int mode){
 if(!ids||!n||n>arrangement_clip_limit||mode<0||mode>3||!pt_sequence_mutes_refresh())return 0;
 return edit_state([&](State&s){
  auto&a=s.song;std::vector<Id>order;for(const auto&t:a.tracks)order.push_back(t.id);
  auto row_of=[&](Id track){for(unsigned i=0;i<order.size();++i)if(order[i]==track)return (int)i;return -1;};
  std::vector<ArrangementClip>added;std::int64_t end=a.length;
  for(unsigned k=0;k<n;++k){
   auto it=std::find_if(a.clips.begin(),a.clips.end(),[&](const ArrangementClip&c){return c.id==ids[k];});if(it==a.clips.end())return Result::stale;
   if(mode==2){a.clips.erase(it);continue;}
   int row=row_of(it->track)+drow;if(row<0||row>=(int)order.size())throw std::runtime_error("No track there");
   if(it->start+dt<0)throw std::runtime_error("Before song start");
   ArrangementClip c=*it;c.track=order[row];c.start+=dt;if(c.length>library_tick_limit-c.start)return Result::limit;
   if(c.start+c.length>end)end=c.start+c.length;
   if(mode==0)*it=c;else{if(a.clips.size()+added.size()>=arrangement_clip_limit||!a.next||a.next==UINT64_MAX)return Result::limit;if(mode==3&&c.audio_asset.empty()){Id pattern=0;auto result=clone_clip_pattern(s,c.pattern,pattern);if(result!=Result::ok)return result;c.pattern=pattern;}auto source=c.id;c.id=a.next++;copy_block_binding(s,source,c.id);added.push_back(c);}
  }
  for(auto&c:added)a.clips.push_back(c);
  if(end>a.length){if(end>library_tick_limit)return Result::limit;a.length=end;}
  if(a.revision==UINT64_MAX)return Result::limit;
  ++a.revision;
  if(a.validate(s.library)!=Result::ok)throw std::runtime_error("Blocks overlap there");
  s.arr_mode=1;return Result::ok;
 });
}
extern "C" int pt_arr_duplicate(const uint64_t*ids,unsigned n,uint64_t*out){
 if(!ids||!n||n>arrangement_clip_limit||!out||!pt_sequence_mutes_refresh())return 0;
 Id first=0;int ok=edit_state([&](State&s){auto&a=s.song;
  if(a.clips.size()+n>arrangement_clip_limit)return Result::limit;
  std::vector<ArrangementClip>copies;std::vector<Id>source_tracks;std::int64_t begin=library_tick_limit,end=0;
  for(unsigned k=0;k<n;++k){for(unsigned j=0;j<k;++j)if(ids[j]==ids[k])return Result::invalid;
   auto it=std::find_if(a.clips.begin(),a.clips.end(),[&](const ArrangementClip&c){return c.id==ids[k];});if(it==a.clips.end())return Result::stale;
   copies.push_back(*it);begin=std::min(begin,it->start);end=std::max(end,it->start+it->length);
  }
  bool below=false;auto delta=end-begin;
  for(const auto&c:copies){if(c.start>library_tick_limit-delta-c.length||c.start+delta+c.length>a.length){below=true;break;}
   for(const auto&e:a.clips)if(c.track==e.track&&c.start+delta<e.start+e.length&&e.start<c.start+delta+c.length){below=true;break;}}
  std::vector<Id>targets;
  if(below){unsigned insert=0;
   for(unsigned row=0;row<a.tracks.size();++row)for(const auto&c:copies)if(c.track==a.tracks[row].id){source_tracks.push_back(c.track);insert=row+1;break;}
   if(a.tracks.size()+source_tracks.size()>arrangement_track_limit)return Result::limit;
   for(unsigned i=0;i<source_tracks.size();++i){Id track=0;auto result=a.add_track("Track "+std::to_string(a.tracks.size()+1),s.library,track);if(result!=Result::ok)return result;
    /* A fresh row has its own recording source; the copied block retains its binding. */
    std::rotate(a.tracks.begin()+insert+i,a.tracks.end()-1,a.tracks.end());targets.push_back(track);}
  }
  for(auto c:copies){if(!a.next||a.next==UINT64_MAX)return Result::limit;
   if(below){auto at=std::find(source_tracks.begin(),source_tracks.end(),c.track);c.track=targets[std::size_t(at-source_tracks.begin())];}else c.start+=delta;
   if(c.audio_asset.empty()){Id pattern=0;auto result=clone_clip_pattern(s,c.pattern,pattern);if(result!=Result::ok)return result;c.pattern=pattern;}
   auto source=c.id;c.id=a.next++;copy_block_binding(s,source,c.id);if(!first)first=c.id;a.length=std::max(a.length,c.start+c.length);a.clips.push_back(std::move(c));
  }
  if(a.revision==UINT64_MAX)return Result::limit;
  ++a.revision;s.arr_mode=1;return a.validate(s.library);
 });if(ok)*out=first;return ok;
}
extern "C" uint32_t pt_pattern_colour(unsigned index){try{auto s=snapshot();return index<s->library.entries.size()?s->library.entries[index].colour:0;}catch(...){return 0;}}
extern "C" int pt_arr_colours(const uint64_t*ids,unsigned n,uint32_t colour){
 if(!ids||!n||n>arrangement_clip_limit||colour>0xffffffu)return 0;
 return edit_state([&](State&s){std::vector<Id>patterns;
  for(unsigned i=0;i<n;++i){auto c=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==ids[i];});if(c==s.song.clips.end())return Result::stale;
   if(c->audio_asset.empty())patterns.push_back(c->pattern);}
  if(patterns.empty())throw std::runtime_error("Select a MIDI or sequence block");
  if(s.library.revision==UINT64_MAX)return Result::limit;
  for(auto&e:s.library.entries)if(std::find(patterns.begin(),patterns.end(),e.pattern.id())!=patterns.end())e.colour=colour;
  ++s.library.revision;return Result::ok;
 });
}
static bool name_ok(const char*name,std::size_t max){if(!name||!*name)return false;std::size_t n=::strnlen(name,max+1);if(n>max)return false;for(std::size_t i=0;i<n;++i)if((unsigned char)name[i]<32)return false;return true;}
extern "C" int pt_rename(uint64_t pattern,const char*name){if(!name_ok(name,63)){set_error("Name: 1-63 characters");return 0;}std::string value(name);return edit_state([&](State&s){for(auto&e:s.library.entries)if(e.pattern.id()==pattern){e.name=value;++s.library.revision;return Result::ok;}return Result::invalid;});}
extern "C" int pt_arr_rename_track(uint64_t track,const char*name){if(!name_ok(name,31)){set_error("Track name: 1-31 characters");return 0;}std::string value(name);return edit_state([&](State&s){for(auto&t:s.song.tracks)if(t.id==track){t.name=value;++s.song.revision;s.arr_mode=1;return Result::ok;}return Result::invalid;});}
extern "C" int pt_arr_synths(pt_track_synth*out,unsigned capacity){if(!out||capacity<8)return -1;try{auto s=snapshot();unsigned n=0;for(const auto&i:s->routing.instruments){if(!instrument_referenced(s->routing,i.id))continue;if(n==8)return -1;out[n].follow_input=i.follow_input;out[n].id=i.id;out[n].output=i.mix.output;out[n].level=i.mix.level;out[n].pan=i.mix.pan;std::copy(i.sound.parameters.begin(),i.sound.parameters.end(),out[n].parameters);++n;}return (int)n;}catch(...){return -1;}}
extern "C" int pt_arr_input_synth(pt_track_instrument*out){if(!out)return 0;try{auto s=snapshot();for(const auto&i:s->routing.instruments)if(i.follow_input){instrument_value(i.sound,i.id,*out);out->follow_input=1;return 1;}}catch(...){}return 0;}
extern "C" int pt_arr_synth_by_id(uint64_t id,pt_track_instrument*out,char*name,unsigned capacity){
 if(!id||!out||(name&&!capacity))return 0;
 try{
  auto s=snapshot();auto i=find_synth(*s,id);
  if(!i||!instrument_referenced(s->routing,id))return 0;
  instrument_value(i->sound,id,*out);
  out->output=i->mix.output;out->follow_input=i->follow_input;
  if(name)std::snprintf(name,capacity,"%s",i->name.c_str());
  return 1;
 }catch(...){return 0;}
}
extern "C" int pt_arr_synth_room(void){try{auto s=snapshot();if(s->routing.instruments.size()<8)return 1;for(const auto&i:s->routing.instruments)if(!instrument_referenced(s->routing,i.id))return 1;return 0;}catch(...){return -1;}}
extern "C" int pt_arr_set_synth_parameter(uint64_t id,unsigned parameter,unsigned value,uint64_t generation,uint64_t receipt){
 if(!id||!generation||!receipt||!am_synth_auto_parameter(parameter)||!am_synth_value_valid(parameter,value))return 0;
 return edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  auto i=find_synth(s,id);if(!i||i->follow_input||!instrument_referenced(s.routing,id))return Result::stale;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  i->sound.parameters[parameter]=(unsigned char)value;++s.song.revision;s.arr_mode=1;return Result::ok;
 });
}
extern "C" int pt_arr_synth_muted(uint64_t id,uint64_t generation){auto v=gate_generation.load();if((v&1)||generation!=gate_epoch.load())return 0;unsigned n=muted_synth_count.load();if(n>8)return 0;bool found=!id&&n&&n==used_synth_count.load();for(unsigned i=0;i<n;++i)found|=id&&muted_synth_ids[i].load()==id;return found&&v==gate_generation.load()&&generation==gate_epoch.load();}
extern "C" int pt_arr_synth_retained(uint64_t id){try{if(!id)return 1;std::lock_guard<std::mutex>lock(mutex);if(!current)return -1;if(instrument_referenced(current->routing,id))return 1;for(const auto&s:undo)if(instrument_referenced(s->routing,id))return 1;for(const auto&s:redo)if(instrument_referenced(s->routing,id))return 1;return 0;}catch(...){return -1;}}
extern "C" int pt_arr_synth_channels(am_synth_channel*out,unsigned capacity,uint64_t*generation){
 if(!out||capacity<AM_SYNTH_CHANNELS||!generation)return -1;
 try{auto e=epoch.load();auto s=snapshot();am_synth_channel values[AM_SYNTH_CHANNELS]{};unsigned n=0;
  for(const auto&i:s->routing.instruments){if(!instrument_referenced(s->routing,i.id))continue;if(n==AM_SYNTH_CHANNELS)return -1;auto&v=values[n++];v.id=i.id;std::snprintf(v.name,sizeof v.name,"%s",i.name.c_str());v.output=i.mix.output;v.level=i.mix.level;v.pan=i.mix.pan;v.mute=i.mute;v.solo=i.solo;v.fx_bypass=i.fx_bypass;v.fx=i.fx;v.shared_source=synth_source_output(*s,i);}
  if(e!=epoch.load())return -1;
  std::copy(values,values+n,out);*generation=e;return int(n);
 }catch(...){return -1;}
}
extern "C" int pt_arr_set_synth_channel(const am_synth_channel*in,uint64_t generation,uint64_t receipt){
 if(!am_synth_channel_valid(in)||!generation||!receipt)return 0;
 auto value=*in;int ok=edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;auto i=find_synth(s,value.id);if(!i)return Result::stale;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  i->mix=InstrumentMix(value.output,value.level,value.pan);s.channel_edit=value.id;s.channel_edit_mix=i->mix;i->sound.output=value.output;i->mute=value.mute;i->solo=value.solo;i->fx_bypass=value.fx_bypass;i->fx=value.fx;++s.song.revision;s.arr_mode=1;return Result::ok;});
 if(ok)mix_serial.fetch_add(1);
 return ok;
}
extern "C" int pt_arr_synth_external_states(uint64_t*out,unsigned capacity){
 if(!out||capacity<AM_SYNTH_CHANNELS*FX_CHAIN_MAX)return -1;
 try{std::lock_guard<std::mutex>lock(mutex);unsigned n=0;if(!current)return 0;
  for(const auto&i:current->routing.instruments)for(unsigned k=0;k<i.fx.count;++k)
   if(i.fx.stage[k].kind==FX_STAGE_EXTERNAL){if(n==capacity)return -1;out[n++]=i.fx.stage[k].external_state;}
  return (int)n;
 }catch(...){return -1;}
}
extern "C" int pt_arr_instrument(uint64_t row,pt_track_instrument*out){if(!out)return 0;try{auto s=snapshot();for(const auto&t:s->song.tracks)if(t.id==row){auto id=source_synth(*s,row);auto route=s->routing.synth_outputs.find(row);if(route!=s->routing.synth_outputs.end()){id=s->routing.synth_slots.at(route->second-1);if(!id)return 0;}auto i=find_synth(*s,id);auto v=i?i->sound:t.instrument;if(i)v.output=i->mix.output;instrument_value(v,id,*out);out->follow_input=i&&i->follow_input;return 1;}}catch(...){}return 0;}
extern "C" int pt_arr_clip_instrument(uint64_t clip,pt_track_instrument*out){if(!out)return 0;try{auto s=snapshot();for(const auto&c:s->song.clips)if(c.id==clip){if(!c.audio_asset.empty())return 0;Id id=0;auto v=block_sound(*s,clip,&id);instrument_value(v,id,*out);auto i=find_synth(*s,id);out->follow_input=i&&i->follow_input;return 1;}}catch(...){}return 0;}
static TrackInstrument input_instrument(const pt_track_instrument&in){TrackInstrument v;v.program_key=in.program;v.pad=in.pad;v.synth=in.synth!=0;v.output=in.output;std::copy(in.parameters,in.parameters+36,v.parameters.begin());return v;}
extern "C" int pt_arr_set_instrument(uint64_t row,const pt_track_instrument*in,uint64_t generation,uint64_t receipt){
 if(!in||in->synth>1||!generation||!receipt||!std::memchr(in->program,0,sizeof in->program))return 0;
 return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  auto value=input_instrument(*in);auto r=s.song.track_instrument(row,value,s.library);if(r!=Result::ok)return r;
  /* An explicit edit updates the source's shared instance; assigning another
   * existing ID only selects it and never overwrites its preset. */
  if(in->id&&in->synth&&source_synth(s,row)==in->id){auto i=find_synth(s,in->id);if(!i)return Result::stale;i->sound=value;i->mix.output=value.output;}
  if(in->follow_input&&in->synth)set_input_source(s,row,value);else set_source_instrument(s,row,value,in->id);s.arr_mode=1;return Result::ok;});
}
extern "C" int pt_arr_add_instrument_track(const char*name,const pt_track_instrument*in,uint64_t*out){
 if(!name||!out||::strnlen(name,32)>=32||(in&&(in->synth>1||!std::memchr(in->program,0,sizeof in->program))))return 0;
 Id id=0;int ok=edit_state([&](State&s){auto r=s.song.add_track(name,s.library,id);if(r!=Result::ok)return r;
  if(in){if(in->follow_input&&in->synth)set_input_source(s,id,input_instrument(*in));else set_source_instrument(s,id,input_instrument(*in),in->id);}s.arr_mode=1;return Result::ok;});if(ok)*out=id;return ok;
}
extern "C" int pt_arr_assign_synth(uint64_t clip,uint64_t id,uint64_t generation,uint64_t receipt){return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;auto r=s.routing.assign_clip(clip,id,s.library);if(r==Result::ok)s.arr_mode=1;return r;});}
extern "C" int pt_synth_slots(uint64_t owners[PT_SYNTH_SLOTS],uint64_t*generation,uint64_t*receipt){
 if(!owners||!generation||!receipt)return 0;
 try{std::lock_guard<std::mutex>lock(mutex);if(!current||current->arr_mode==2)return 0;
  std::copy(current->routing.synth_slots.begin(),current->routing.synth_slots.end(),owners);
  *generation=epoch.load();*receipt=serial.load();return 1;
 }catch(...){return 0;}
}
extern "C" int pt_synth_slots_initialized(void){try{return snapshot()->routing.synth_slots_initialized;}catch(...){return 0;}}
extern "C" int pt_synth_slots_adopt(const pt_track_instrument sounds[PT_SYNTH_SLOTS],const am_synth_channel channels[PT_SYNTH_SLOTS],
                                     uint64_t generation,uint64_t receipt,uint64_t owners[PT_SYNTH_SLOTS]){
 if(!sounds||!channels||!owners)return 0;
 for(unsigned k=0;k<PT_SYNTH_SLOTS;++k)if(sounds[k].synth!=1||!std::memchr(sounds[k].program,0,sizeof sounds[k].program)||!am_synth_channel_valid(channels+k))return 0;
 std::array<Id,3> adopted{{0,0,0}};
 int ok=edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt||s.routing.synth_slots_initialized)return Result::stale;
  for(unsigned k=0;k<PT_SYNTH_SLOTS;++k){
   Id id=sounds[k].id;
   if(!id&&sounds[k].follow_input)for(const auto&i:s.routing.instruments)if(i.follow_input){id=i.id;break;}
   auto existing=find_synth(s,id);bool used=std::find(adopted.begin(),adopted.end(),id)!=adopted.end();
   if(existing&&!used&&!existing->follow_input){adopted[k]=id;s.routing.synth_slots[k]=id;continue;}
   SynthInstrument value;value.name="Synth "+std::to_string(k+1);value.sound=input_instrument(sounds[k]);
   const auto&c=channels[k];value.mix=InstrumentMix(c.output,c.level,c.pan);value.sound.output=c.output;
   value.mute=c.mute;value.solo=c.solo;value.fx_bypass=c.fx_bypass;value.fx=c.fx;
   if(existing&&!used){value.id=id;*existing=value;}
   else{auto r=s.routing.create_instrument(value,s.library,id);if(r!=Result::ok)return r;}
   adopted[k]=id;s.routing.synth_slots[k]=id;
  }
  s.routing.synth_slots_initialized=true;s.arr_mode=1;return Result::ok;
 });if(ok)std::copy(adopted.begin(),adopted.end(),owners);return ok;
}
extern "C" int pt_arr_track_synth_output(uint64_t row,unsigned slot,uint64_t generation,uint64_t receipt){
 return edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  for(const auto&c:s.song.clips)if(c.track==row&&c.frozen_from)throw std::runtime_error("Unfreeze this track before changing Synth output");
  auto r=s.routing.track_synth_output(row,slot,s.library);if(r==Result::ok)s.arr_mode=1;return r;
 });
}
extern "C" int pt_synth_slot_bind(unsigned slot,uint64_t id,uint64_t generation,uint64_t receipt){
 return edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  auto r=s.routing.bind_synth_slot(slot,id,s.library);if(r==Result::ok)s.arr_mode=1;return r;
 });
}
extern "C" int pt_synth_slot_create(unsigned slot,const char*name,const pt_track_instrument*sound,const am_synth_channel*channel,
                                    uint64_t generation,uint64_t receipt,uint64_t*out){
 if(!out||!name||!name_ok(name,31)||!sound||sound->synth!=1||sound->id||sound->follow_input||
    !std::memchr(sound->program,0,sizeof sound->program)||!am_synth_channel_valid(channel)||channel->shared_source)return 0;
 Id created=0;int ok=edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  SynthInstrument value;value.name=name;value.sound=input_instrument(*sound);
  value.mix=InstrumentMix(channel->output,channel->level,channel->pan);value.sound.output=channel->output;
  value.mute=channel->mute;value.solo=channel->solo;value.fx_bypass=channel->fx_bypass;value.fx=channel->fx;
  auto r=s.routing.create_synth_slot(slot,value,s.library,created);if(r==Result::ok)s.arr_mode=1;return r;
 });if(ok)*out=created;return ok;
}
extern "C" int pt_arr_new_synth_track(const char*name,const pt_track_instrument*sound,const am_synth_channel*channel,
                                      uint64_t generation,uint64_t receipt,uint64_t*out){
 if(!out||!name||!name_ok(name,31)||!sound||sound->synth!=1||sound->id||sound->follow_input||
    !std::memchr(sound->program,0,sizeof sound->program)||!am_synth_channel_valid(channel)||channel->shared_source)return 0;
 Id created=0;int ok=edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  SynthInstrument value;value.name=name;value.sound=input_instrument(*sound);
  value.mix=InstrumentMix(channel->output,channel->level,channel->pan);value.sound.output=channel->output;
  value.mute=channel->mute;value.solo=channel->solo;value.fx_bypass=channel->fx_bypass;value.fx=channel->fx;
  auto r=s.routing.create_instrument(value,s.library,created);if(r!=Result::ok)return r;
  Id row=0;r=s.song.add_track(name,s.library,row);if(r!=Result::ok)return r;
  set_source_instrument(s,row,value.sound,created);s.arr_mode=1;return Result::ok;
 });if(ok)*out=created;return ok;
}
extern "C" int pt_arr_assign_playback_synth(uint64_t row,uint64_t clip,const pt_track_instrument*in,
                                              uint64_t generation,uint64_t receipt){
 if(!row||!in||in->synth!=1||(!in->id&&!in->follow_input)||
    !std::memchr(in->program,0,sizeof in->program))return 0;
 return edit_state([&](State&s){
  if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  std::vector<Id> targets;
  for(const auto&c:s.song.clips){
   if(c.track!=row||!c.audio_asset.empty()||(clip&&c.id!=clip))continue;
   if(!clip&&!s.routing.blocks.at(c.id).synth)continue;
   for(const auto&v:s.song.clips)if(v.frozen_from==c.id)
    throw std::runtime_error("Unfreeze Synth blocks before changing their instrument");
   targets.push_back(c.id);
  }
  if(clip&&targets.empty())return Result::stale;
  Id id=in->id;
  if(!id){
   for(const auto&i:s.routing.instruments)if(i.follow_input){id=i.id;break;}
   if(!id){
    SynthInstrument value;value.name="Mixer Synth";value.sound=input_instrument(*in);
    value.follow_input=true;value.mix.output=value.sound.output;
    auto r=s.routing.create_instrument(value,s.library,id);if(r!=Result::ok)return r;
   }
  }
  auto sound=find_synth(s,id);
  if(!sound)return Result::stale;
  if(!clip)set_source_instrument(s,row,sound->sound,id);
  for(Id target:targets){
   auto&binding=s.routing.blocks.at(target);
   binding.synth=id;binding.program_key.clear();binding.pad=0;
  }
  ++s.song.revision;s.arr_mode=1;return Result::ok;
 });
}
extern "C" int pt_arr_set_clip_instrument(uint64_t clip,const pt_track_instrument*in,uint64_t generation,uint64_t receipt){
 if(!in||in->synth>1||!std::memchr(in->program,0,sizeof in->program))return 0;
 if(in->synth)return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  auto b=s.routing.blocks.find(clip);if(b==s.routing.blocks.end())return Result::stale;
  for(const auto&c:s.song.clips)if(c.id==clip&&!c.audio_asset.empty())return Result::invalid;
  Id id=in->id;auto sound=input_instrument(*in);
  if(!id){SynthInstrument i;i.name="Clip Inst "+std::to_string(s.routing.next_instrument);i.sound=sound;i.mix.output=sound.output;auto r=s.routing.create_instrument(i,s.library,id);if(r!=Result::ok)return r;}
  else if(b->second.synth==id){auto i=find_synth(s,id);if(!i)return Result::stale;i->sound=sound;i->mix.output=sound.output;}
  auto r=s.routing.assign_clip(clip,id,s.library);if(r==Result::ok)s.arr_mode=1;return r;});
 if(in->id||in->output)return 0;
 for(auto p:in->parameters)if(p)return 0;
 return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;
  auto b=s.routing.blocks.find(clip);if(b==s.routing.blocks.end())return Result::stale;
  for(const auto&c:s.song.clips)if(c.id==clip&&!c.audio_asset.empty())return Result::invalid;
  b->second.synth=0;b->second.program_key=in->program;b->second.pad=in->pad;
  if(s.song.revision==UINT64_MAX)return Result::limit;
  ++s.song.revision;s.arr_mode=1;return Result::ok;});
}
extern "C" int pt_arr_copy_synth(uint64_t id,const char*name,uint64_t generation,uint64_t receipt,uint64_t*out){if(!out||!name_ok(name,31))return 0;Id created=0;int ok=edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;auto r=s.routing.copy_instrument(id,name,s.library,created);if(r==Result::ok)s.arr_mode=1;return r;});if(ok)*out=created;return ok;}
extern "C" int pt_arr_delete_synth(uint64_t id,uint64_t generation,uint64_t receipt){return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;auto r=s.routing.erase_instrument(id,s.library);if(r==Result::ok)s.arr_mode=1;return r;});}
extern "C" int pt_arr_source_synth(uint64_t row,uint64_t id,uint64_t generation,uint64_t receipt){return edit_state([&](State&s){if(epoch.load()!=generation||serial.load()!=receipt)return Result::stale;auto r=s.routing.source(row,id,s.library);if(r!=Result::ok)return r;for(auto&t:s.song.tracks)if(t.id==row)t.instrument=id?find_synth(s,id)->sound:TrackInstrument{};s.arr_mode=1;return Result::ok;});}
extern "C" int pt_arr_audition_target(uint64_t clip,unsigned original,const char*program,unsigned*out){
 if(!program||!out||original>=128)return 0;
 try{auto s=snapshot();for(const auto&c:s->song.clips)if(c.id==clip&&c.pattern){Id id=0;auto v=block_sound(*s,clip,&id);if(id){unsigned slot;if(!am_synth_track_slot||!am_synth_track_slot(id,epoch.load(),&slot))return 0;*out=slot;return 3;}if(v.program_key.empty()){*out=original;return 2;}if(v.program_key!=program)return 0;*out=v.pad;return 1;}}catch(...){}return 0;
}
extern "C" int pt_arr_track_state(uint64_t id,int muted,int solo){if((muted!=0&&muted!=1)||(solo!=0&&solo!=1))return 0;return arrange([&](Arrangement&a,const Library&l){return a.track_state(id,muted!=0,solo!=0,l);});}
extern "C" int pt_arr_tracks_clear(int solo){
 if(solo!=0&&solo!=1)return 0;
 try{auto s=snapshot();bool any=false;for(const auto&t:s->song.tracks)any|=solo?t.solo:t.muted;if(!any)return 1;}catch(...){return 0;}
 return arrange([&](Arrangement&a,const Library&l){if(a.revision==UINT64_MAX)return Result::limit;for(auto&t:a.tracks){if(solo)t.solo=false;else t.muted=false;}++a.revision;return a.validate(l);});
}
extern "C" int pt_arr_length(int64_t length){return arrange([&](Arrangement&a,const Library&l){return a.song_length(length,l);});}
extern "C" int pt_pattern_assigned(unsigned index){try{auto s=snapshot();if(index>=s->library.entries.size())return 0;const auto&r=s->library.entries[index].pattern.routes();if(r.empty())return 0;for(const auto&t:r)if(t.program_key==unassigned_program_key)return 0;return 1;}catch(...){return 0;}}
extern "C" int pt_pattern_pad_matches(unsigned index,unsigned pad,const char*program){try{
 if(!program||!program[0]||pad>=128)return 0;
 auto s=snapshot();if(index>=s->library.entries.size())return 0;
 bool found=false;for(const auto&r:s->library.entries[index].pattern.routes())if(r.pad==pad){if(r.program_key!=program||r.program_key==unassigned_program_key)return 0;found=true;}return found;
}catch(...){return 0;}}
extern "C" int pt_pattern_mutes_get(unsigned index,uint64_t out[2]){
 if(!out)return 0;
 out[0]=out[1]=0;try{auto s=snapshot();if(index>=s->library.entries.size())return 0;const auto&e=s->library.entries[index];
  if(e.link>=0&&music_sequence_mutes_get)return music_sequence_mutes_get((unsigned)e.link,out);
  for(unsigned pad=0;pad<128;++pad)if((e.mask[pad>>3]>>(pad&7))&1)out[pad/64]|=UINT64_C(1)<<(pad%64);
  return (out[0]|out[1])!=0;
 }catch(...){return 0;}
}
extern "C" int pt_pattern_row_toggle(unsigned index,unsigned pad,uint64_t revision,int*muted){
 if(!muted||pad>=128)return 0;
 int result=0;
 int ok=edit([&](Library&l){if(index>=l.entries.size()||l.entries[index].link>=0)return Result::invalid;
  auto&e=l.entries[index];if(e.pattern.revision()!=revision)return Result::stale;if(l.revision==UINT64_MAX)return Result::limit;
  e.mask[pad>>3]^=(unsigned char)(1u<<(pad&7));result=(e.mask[pad>>3]>>(pad&7))&1;++l.revision;return Result::ok;
 });if(ok)*muted=result;return ok;
}
extern "C" int pt_clip_row_toggle(uint64_t clip,uint64_t pattern,uint64_t revision,uint64_t receipt,unsigned pad,int*muted){
 if(!clip||!muted||pad>=128||!receipt)return 0;
 int result=0;int ok=edit_state([&](State&s){
  if(receipt!=serial.load())return Result::stale;
  unsigned index=0;while(index<s.library.entries.size()&&s.library.entries[index].pattern.id()!=pattern)++index;
  if(index==s.library.entries.size()||s.library.entries[index].pattern.revision()!=revision)return Result::stale;
  auto r=materialize_clip_window(s,clip,index);if(r!=Result::ok)return r;
  auto&e=s.library.entries[index];if(e.link>=0||s.library.revision==UINT64_MAX)return Result::invalid;
  e.mask[pad/8]^=(unsigned char)(1u<<(pad%8));result=(e.mask[pad/8]>>(pad%8))&1;++s.library.revision;return Result::ok;
 });if(ok)*muted=result;return ok;
}
extern "C" int pt_arr_new_pattern(uint64_t track,uint64_t route_template,int64_t start,int64_t length,uint64_t*out){
 if(!out)return 0;
 Id created=0;
 int ok=edit_state([&](State&s){
  if(start<0||length<=0||start>library_tick_limit||length>library_tick_limit-start)return Result::invalid;
  need_room(s,1);
  std::vector<Route>routes;routes.reserve(128);
  if(route_template){bool found=false;for(const auto&e:s.library.entries)if(e.pattern.id()==route_template){routes=e.pattern.routes();found=true;break;}if(!found)return Result::stale;}
  else for(unsigned pad=0;pad<128;++pad){Route r;r.program_key=unassigned_program_key;r.pad=pad;r.source_note=pad;routes.push_back(r);}
  auto result=s.library.empty(length,routes,getter());if(result!=Result::ok)return result;
  if(start+length>s.song.length){result=s.song.song_length(start+length,s.library);if(result!=Result::ok)return result;}
  Id row=track;if(!row){if(s.song.tracks.size()>=arrangement_track_limit)throw std::runtime_error("Arrange: 32 rows max");
   result=s.song.add_track("Track "+std::to_string(s.song.tracks.size()+1),s.library,row);if(result!=Result::ok)return result;}
  if(s.song.clips.size()>=arrangement_clip_limit)throw std::runtime_error("Arrange: 512 blocks max");
  result=s.song.add_clip(row,s.library.entries.back().pattern.id(),start,length,0,s.library,created);
  if(result==Result::ok)s.arr_mode=1;
  return result;
 });if(ok)*out=created;return ok;
}
static Result record_synth(State&s,uint64_t track,int64_t start,int64_t length,const step_event*notes,unsigned count,const char*key,unsigned carrier,Id&created,const pt_track_instrument*setup=nullptr){
  if(start<0||length<=0||start>library_tick_limit-length)return Result::invalid;
  need_room(s,1);
  if(s.library.next==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;
  Route route;route.program_key=key;route.pad=carrier;route.source_note=notes[0].data[32];
  std::vector<PatternEvent>events;events.reserve(count);
  std::size_t total=count;for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
  for(unsigned i=0;i<count;++i){if(notes[i].data[32]!=route.source_note)return Result::invalid;PatternEvent e;e.id=i+1;e.native=notes[i];events.push_back(e);}
  LibraryEntry entry;entry.name="Synth MIDI";entry.recorded=true;
  auto result=Pattern::restore(s.library.next,0,1,length,{route},events,getter(),entry.pattern);if(result!=Result::ok)return result;
  s.library.entries.push_back(std::move(entry));Id pattern=s.library.next++;++s.library.revision;
  if(start+length>s.song.length){result=s.song.song_length(start+length,s.library);if(result!=Result::ok)return result;}
  Id row=track;if(!row){result=s.song.add_track("Synth MIDI",s.library,row);if(result!=Result::ok)return result;}
  // Only the first MIDI clip can establish a row-wide instrument implicitly.
  if(setup&&setup->id&&!setup->follow_input&&!s.routing.synth_outputs.count(row)&&
     std::none_of(s.song.clips.begin(),s.song.clips.end(),[row](const ArrangementClip&c){return c.track==row&&c.audio_asset.empty();})){
   for(unsigned k=0;k<3;++k)if(s.routing.synth_slots[k]==setup->id)s.routing.synth_outputs[row]=k+1;
  }
  Id shared=0;
  if(setup&&setup->follow_input)shared=set_input_source(s,row,input_instrument(*setup));
  else if(setup&&!source_synth(s,row))set_source_instrument(s,row,input_instrument(*setup),setup->id);
  result=s.song.add_clip(row,pattern,start,length,0,s.library,created);
  if(result==Result::ok){BlockInstrument binding;binding.synth=shared?shared:setup&&setup->id?setup->id:source_synth(s,row);s.routing.blocks[created]=binding;s.arr_mode=1;}return result;
}
extern "C" int pt_arr_record_synth(uint64_t track,int64_t start,int64_t length,const step_event*notes,unsigned count,
 const char*key,unsigned carrier,uint64_t generation,uint64_t revision,uint64_t*out){
 if(!out||!notes||!count||count>PR_MAX_EVENTS||!key||!key[0]||::strnlen(key,128)>=128||carrier>=128||generation!=pt_epoch())return 0;
 Id created=0;int ok=edit_state([&](State&s){
  if(generation!=pt_epoch()||s.song.revision!=revision)return Result::stale;
  return record_synth(s,track,start,length,notes,count,key,carrier,created);
 });if(ok)*out=created;return ok;
}
extern "C" int pt_arr_record_synth_setup(uint64_t track,int64_t start,int64_t length,const step_event*notes,unsigned count,const char*key,unsigned carrier,const pt_track_instrument*in,uint64_t generation,uint64_t revision,uint64_t*out){
 if(!in||!in->synth||!std::memchr(in->program,0,sizeof in->program)||!out||!notes||!count||count>PR_MAX_EVENTS||!key||!key[0]||::strnlen(key,128)>=128||carrier>=128||generation!=pt_epoch())return 0;
 pt_track_instrument setup=*in;Id created=0;int ok=edit_state([&](State&s){if(generation!=pt_epoch()||s.song.revision!=revision)return Result::stale;return record_synth(s,track,start,length,notes,count,key,carrier,created,&setup);});if(ok)*out=created;return ok;
}
static Result record_pads(State&s,uint64_t track,int64_t start,int64_t length,const step_event*notes,unsigned count,
 const char*key,const int source_notes[128],Id&created){
  if(start<0||length<=0||start>library_tick_limit-length)return Result::invalid;
  if(track){auto t=std::find_if(s.song.tracks.begin(),s.song.tracks.end(),[&](const ArrangementTrack&t){return t.id==track;});
   if(t==s.song.tracks.end())return Result::stale;
  }
  need_room(s,1);
  if(s.library.next==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;
  std::vector<Route>routes;std::vector<PatternEvent>events;events.reserve(count);
  std::array<int,128>pad_for;pad_for.fill(-1);
  for(unsigned pad=0;pad<128;++pad){int n=source_notes[pad];if(n<0)continue;if(n>=128||pad_for[n]>=0)return Result::invalid;pad_for[n]=(int)pad;}
  std::array<unsigned,128>route_index{};
  for(unsigned n=0;n<128;++n)if(pad_for[n]>=0){Route r;r.program_key=key;r.pad=(unsigned)pad_for[n];r.source_note=n;route_index[n]=(unsigned)routes.size();routes.push_back(r);}
  std::size_t total=count;for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
  for(unsigned i=0;i<count;++i){unsigned n=notes[i].data[32];if(n>=128||pad_for[n]<0)return Result::invalid;
   PatternEvent e;e.id=i+1;e.native=notes[i];e.route=route_index[n];events.push_back(e);}
  LibraryEntry entry;entry.name="Pads MIDI";entry.recorded=true;auto result=Pattern::restore(s.library.next,0,1,length,routes,events,getter(),entry.pattern);if(result!=Result::ok)return result;
  s.library.entries.push_back(std::move(entry));Id pattern=s.library.next++;++s.library.revision;
  if(start+length>s.song.length){result=s.song.song_length(start+length,s.library);if(result!=Result::ok)return result;}
  Id row=track;if(!row){result=s.song.add_track("Pads MIDI",s.library,row);if(result!=Result::ok)return result;}
  result=s.song.add_clip(row,pattern,start,length,0,s.library,created);
  if(result==Result::ok){s.routing.blocks[created]=BlockInstrument{};s.arr_mode=1;}return result;
}
extern "C" int pt_arr_record_pads(uint64_t track,int64_t start,int64_t length,const step_event*notes,unsigned count,
 const char*key,const int source_notes[128],uint64_t generation,uint64_t revision,uint64_t*out){
 if(!out||!notes||!count||count>PR_MAX_EVENTS||!key||!key[0]||::strnlen(key,128)>=128||!source_notes||generation!=pt_epoch())return 0;
 Id created=0;int ok=edit_state([&](State&s){
  if(generation!=pt_epoch()||s.song.revision!=revision)return Result::stale;
  return record_pads(s,track,start,length,notes,count,key,source_notes,created);
 });if(ok)*out=created;return ok;
}
#include "arrange_record_into.inc"
/* One take, one publication and Undo entry. Allocate requested lanes in order
 * before either writer, so newly-created audio and MIDI lanes cannot alias. */
static int record_bundle_impl(unsigned lane,int64_t start,int64_t length,const step_event*notes,unsigned count,
 const char*key,unsigned carrier,const pt_arr_audio_take*takes,unsigned audio_count,uint64_t generation,uint64_t revision,uint64_t*out,unsigned resolved[3],const pt_track_instrument*setup,const int*pad_notes=nullptr){
 if(!out||!resolved||lane>=32||!takes||!audio_count||audio_count>3||generation!=pt_epoch()||count>PR_MAX_EVENTS||
    (count&&(!notes||!key||!key[0]||::strnlen(key,128)>=128||carrier>=128)))return 0;
 Id first=0;unsigned rows[3]{};int ok=edit_state([&](State&s){
  if(generation!=pt_epoch()||s.song.revision!=revision)return Result::stale;
  std::array<Id,32>dest{};unsigned original=(unsigned)s.song.tracks.size();
  for(unsigned i=0;i<original;++i)dest[i]=s.song.tracks[i].id;
  for(unsigned i=0;i<audio_count;++i)if(takes[i].track>=32||(count&&takes[i].track==lane))return Result::invalid;
  for(unsigned i=original;i<32;++i){bool wanted=count&&i==lane;
   for(unsigned j=0;j<audio_count;++j)wanted|=takes[j].track==i;
   if(wanted){auto result=s.song.add_track(count&&i==lane?(pad_notes?"Pads MIDI":"Synth MIDI"):"Audio "+std::to_string(s.song.tracks.size()+1),s.library,dest[i]);if(result!=Result::ok)return result;}
  }
  pt_arr_audio_take audio[3];std::memcpy(audio,takes,audio_count*sizeof *audio);
  for(unsigned i=0;i<audio_count;++i)for(unsigned j=0;j<s.song.tracks.size();++j)if(s.song.tracks[j].id==dest[audio[i].track]){audio[i].track=j;break;}
  auto result=record_audio(s,audio,audio_count,first,rows);if(result!=Result::ok)return result;
  if(count){Id midi=0;result=pad_notes?record_pads(s,dest[lane],start,length,notes,count,key,pad_notes,midi):record_synth(s,dest[lane],start,length,notes,count,key,carrier,midi,setup);if(result!=Result::ok)return result;}
  return Result::ok;
 });if(ok){*out=first;std::memcpy(resolved,rows,audio_count*sizeof(unsigned));}return ok;
}
extern "C" int pt_arr_record_bundle(unsigned lane,int64_t start,int64_t length,const step_event*notes,unsigned count,const char*key,unsigned carrier,const pt_arr_audio_take*takes,unsigned audio_count,uint64_t generation,uint64_t revision,uint64_t*out,unsigned resolved[3]){return record_bundle_impl(lane,start,length,notes,count,key,carrier,takes,audio_count,generation,revision,out,resolved,nullptr);}
extern "C" int pt_arr_record_bundle_setup(unsigned lane,int64_t start,int64_t length,const step_event*notes,unsigned count,const char*key,unsigned carrier,const pt_track_instrument*in,const pt_arr_audio_take*takes,unsigned audio_count,uint64_t generation,uint64_t revision,uint64_t*out,unsigned resolved[3]){if(!in||in->synth!=1||!std::memchr(in->program,0,sizeof in->program))return 0;pt_track_instrument setup=*in;return record_bundle_impl(lane,start,length,notes,count,key,carrier,takes,audio_count,generation,revision,out,resolved,&setup);}
extern "C" int pt_arr_record_pads_bundle(unsigned lane,int64_t start,int64_t length,const step_event*notes,unsigned count,const char*key,const int pad_notes[128],const pt_arr_audio_take*takes,unsigned audio_count,uint64_t generation,uint64_t revision,uint64_t*out,unsigned resolved[3]){
 if(!pad_notes)return 0;
 return record_bundle_impl(lane,start,length,notes,count,key,0,takes,audio_count,generation,revision,out,resolved,nullptr,pad_notes);
}
extern "C" int pt_arr_variation(uint64_t id){return edit_state([&](State&s){
 need_room(s,1);
 Id source=0;for(const auto&c:s.song.clips)if(c.id==id){source=c.pattern;break;}if(!source)return Result::invalid;
 unsigned index=0;while(index<s.library.entries.size()&&s.library.entries[index].pattern.id()!=source)++index;
 auto result=s.library.variation(index);if(result!=Result::ok)return result;
 result=s.song.rebind_clip(id,s.library.entries.back().pattern.id(),s.library);if(result==Result::ok)s.arr_mode=1;return result;
 });}
extern "C" int pt_arr_edit_clip(uint64_t id,uint64_t track,int64_t start,int64_t length,uint64_t revision){
 return arrange([&](Arrangement&a,const Library&l){if(a.revision!=revision)return Result::stale;if(start<0||length<=0||length>library_tick_limit-start)return Result::invalid;a.length=std::max(a.length,start+length);return a.edit_clip(id,track,start,length,l);});
}
static int separate_clip_impl(uint64_t id,uint64_t pattern,uint64_t receipt,const pr_note*notes,unsigned count,int copy,uint64_t*out,int windowed){
 if(!out||!notes||!count||count>PR_MAX_EVENTS||(copy!=0&&copy!=1))return 0;
 Id created=0;int ok=edit_state([&](State&s){
  if(!receipt||receipt!=serial.load())return Result::stale;
  ArrangementClip source;bool found=false;for(const auto&c:s.song.clips)if(c.id==id){source=c;found=true;break;}
  if(!found||source.pattern!=pattern)return Result::stale;
  unsigned index=0;while(index<s.library.entries.size()&&s.library.entries[index].pattern.id()!=pattern)++index;
  if(index==s.library.entries.size())return Result::stale;
  Id temporary_window=0;
  if(windowed){auto result=materialize_clip_window(s,id,index,!copy);if(result!=Result::ok)return result;
   if(s.library.entries[index].pattern.id()!=pattern)temporary_window=s.library.entries[index].pattern.id();
   if(copy&&temporary_window){source.pattern=temporary_window;source.offset=0;}
   else for(const auto&c:s.song.clips)if(c.id==id)source=c;}
  const auto&p=s.library.entries[index].pattern;if(p.events().size()!=count)return Result::stale;
  std::vector<unsigned char>selection;selection.reserve(count);unsigned selected=0;
  for(unsigned i=0;i<count;++i){const auto&e=p.events()[i];
   if(notes[i].selected>1||notes[i].sound!=int(p.routes()[e.route].pad)||std::memcmp(&notes[i].event,&e.native,sizeof e.native))return Result::stale;
   selection.push_back((unsigned char)notes[i].selected);selected+=notes[i].selected;
  }
  const int link=s.library.entries[index].link;auto mask=s.library.entries[index].mask;
  if(link>=0&&selected){ /* Seq block: a selected note selects its whole pad row. */
   std::array<unsigned char,16>rows{};for(unsigned i=0;i<count;++i)if(selection[i]){unsigned pad=p.routes()[p.events()[i].route].pad;rows[pad>>3]|=(unsigned char)(1u<<(pad&7));}
   selected=0;for(unsigned i=0;i<count;++i){unsigned pad=p.routes()[p.events()[i].route].pad;selection[i]=(rows[pad>>3]>>(pad&7))&1;selected+=selection[i];}
   for(unsigned b=0;b<16;++b)mask[b]|=rows[b];
  }
  if(!selected)return Result::invalid;
  unsigned needed=copy||selected==count?1:2;
  if(s.song.tracks.size()>=arrangement_track_limit||
     ((copy||selected!=count)&&s.song.clips.size()>=arrangement_clip_limit)||s.library.entries.size()+needed>library_limit)return Result::limit;
  std::size_t total=0;for(const auto&e:s.library.entries)total+=e.pattern.events().size();
  if(total>max_events||(copy?selected:count)>max_events-total)return Result::limit;
  unsigned row_index=0;while(row_index<s.song.tracks.size()&&s.song.tracks[row_index].id!=source.track)++row_index;
  if(row_index==s.song.tracks.size())return Result::stale;
  bool muted=s.song.tracks[row_index].muted,solo=s.song.tracks[row_index].solo;
  Id extracted=pattern,remainder=0;
  {auto result=s.library.subset(index,selection,false,getter(),extracted);if(result!=Result::ok)return result;}
  if(!copy&&selected!=count){auto result=s.library.subset(index,selection,true,getter(),remainder);if(result!=Result::ok)return result;
   if(link>=0){auto&rest=s.library.entries.back();rest.link=link;rest.mask=mask;char name[24];std::snprintf(name,sizeof name,"Seq %02d",link+1);rest.name=name;}}
  Id row=0;auto result=s.song.add_track("Part "+std::to_string(s.song.tracks.size()+1),s.library,row);if(result!=Result::ok)return result;
  /* Extracted content keeps its binding; the new row starts with the default recording source. */
  std::rotate(s.song.tracks.begin()+row_index+1,s.song.tracks.end()-1,s.song.tracks.end());
  if(muted||solo){result=s.song.track_state(row,muted,solo,s.library);if(result!=Result::ok)return result;}
  if(!copy&&selected==count){result=s.song.rebind_clip(id,extracted,s.library);if(result==Result::ok)result=s.song.move_clip(id,row,source.start,s.library);created=id;}
  else{
   result=s.song.add_clip(row,extracted,source.start,source.length,source.offset,s.library,created);
   if(result==Result::ok){copy_block_binding(s,source.id,created);for(auto&c:s.song.clips)if(c.id==created)c.source_bpm=source.source_bpm;}
 if(result==Result::ok&&source.muted)result=s.song.clip_state(created,true,s.library);
   if(result==Result::ok&&!copy)result=s.song.rebind_clip(id,remainder,s.library);
  }
  if(result==Result::ok&&temporary_window){bool used=false;for(const auto&c:s.song.clips)if(c.pattern==temporary_window)used=true;
   if(!used)for(unsigned i=0;i<s.library.entries.size();++i)if(s.library.entries[i].pattern.id()==temporary_window){result=s.library.erase(i);break;}}
  if(result==Result::ok)s.arr_mode=1;
  return result;
 });if(ok)*out=created;return ok;
}
extern "C" int pt_arr_separate(uint64_t id,uint64_t pattern,uint64_t receipt,const pr_note*notes,unsigned count,int copy,uint64_t*out){return separate_clip_impl(id,pattern,receipt,notes,count,copy,out,0);}
extern "C" int pt_arr_separate_clip(uint64_t id,uint64_t pattern,uint64_t receipt,const pr_note*notes,unsigned count,int copy,uint64_t*out){return separate_clip_impl(id,pattern,receipt,notes,count,copy,out,1);}
namespace {
/* Seq block content: the stock sequence's notes on the current Program, minus muted pads. */
Result link_pattern(Id id,std::uint64_t revision,const std::array<unsigned char,16>&mask,const step_event*ev,unsigned n,
                    std::int64_t length,const char*key,const int pad_note[128],Pattern&out){
    if((!ev&&n)||!key||!key[0]||std::strlen(key)>=128||!pad_note||length<=0||length>library_tick_limit)return Result::invalid;
    if(n>max_events)return Result::limit;
    std::vector<Route>routes;int route_of[128];for(int&r:route_of)r=-1;
    for(unsigned pad=0;pad<128;++pad){int note=pad_note[pad];if(note<0||note>127||route_of[note]>=0)continue;
        Route r;r.program_key=key;r.pad=pad;r.source_note=(unsigned)note;route_of[note]=(int)routes.size();routes.push_back(r);}
    if(routes.empty())return Result::unsupported;
    std::vector<PatternEvent>events;events.reserve(n);
    for(unsigned i=0;i<n;++i){step_event e=ev[i];e.type&=~0x100u;if((e.type&255)!=3||e.time<0||e.time>=length)continue;
        unsigned note=e.data[32];if(note>127||route_of[note]<0)continue;
        unsigned pad=routes[route_of[note]].pad;if((mask[pad>>3]>>(pad&7))&1)continue;
        am_midi_event v{};if(!am_midi_event_copy(&e,getter(),AM_MIDI_EVENT_NOTE_ON,&v)||v.source_note!=note||v.duration<0)continue;
        PatternEvent p;p.id=events.size()+1;p.native=e;p.route=(unsigned)route_of[note];events.push_back(p);}
    std::stable_sort(events.begin(),events.end(),[](const PatternEvent&a,const PatternEvent&b){return a.native.time<b.native.time;});
    return Pattern::restore(id,0,revision,length,routes,events,getter(),out);
}
bool same_pattern(const Pattern&a,const Pattern&b){
    if(a.length()!=b.length()||a.routes().size()!=b.routes().size()||a.events().size()!=b.events().size())return false;
    for(std::size_t i=0;i<a.routes().size();++i){const auto&x=a.routes()[i],&y=b.routes()[i];if(x.program_key!=y.program_key||x.pad!=y.pad||x.source_note!=y.source_note)return false;}
    for(std::size_t i=0;i<a.events().size();++i){const auto&x=a.events()[i].native,&y=b.events()[i].native;
        if(x.time!=y.time||(x.type&~0x100u)!=(y.type&~0x100u)||std::memcmp(x.data,y.data,37)||a.events()[i].route!=b.events()[i].route)return false;}
    return true;
}
}
/* r32a: Seq blocks of one sequence share one unmodified library entry, and Seq entries or empty patterns that no
 * block uses any more are dropped, so tapping sequence pads (and deleting the blocks again) cannot fill the 32-pattern library. */
namespace {
bool plain_link(const LibraryEntry&e){if(e.keep||e.link<0||e.link>=128)return false;for(auto b:e.mask)if(b)return false;
    char n[24];std::snprintf(n,sizeof n,"Seq %02d",e.link+1);return e.name==n;}
bool used(const Arrangement&a,Id id){for(const auto&c:a.clips)if(c.audio_asset.empty()&&c.pattern==id)return true;return false;}
void make_room(State&s,unsigned needed){
    if(s.library.entries.size()+needed<=library_limit)return;
    State t=s;bool changed=false;
    for(std::size_t i=0;i<t.library.entries.size();++i){if(!plain_link(t.library.entries[i]))continue;
        const Id keep=t.library.entries[i].pattern.id();const int link=t.library.entries[i].link;const auto length=t.library.entries[i].pattern.length();
        for(std::size_t j=i+1;j<t.library.entries.size();){const auto&b=t.library.entries[j];
            if(plain_link(b)&&b.link==link&&b.pattern.length()==length){const Id from=b.pattern.id();
                for(auto&c:t.song.clips)if(c.audio_asset.empty()&&c.pattern==from)c.pattern=keep;
                t.library.entries.erase(t.library.entries.begin()+j);changed=true;}else ++j;}}
    for(std::size_t i=0;i<t.library.entries.size();){const auto&e=t.library.entries[i];
        if(!e.keep&&(e.recorded||e.link>=0||(e.pattern.events().empty()&&!e.part))&&!used(t.song,e.pattern.id())){ /* unused Seq entry or empty pattern */t.library.entries.erase(t.library.entries.begin()+i);changed=true;}else ++i;}
    if(!changed||t.library.revision==UINT64_MAX||t.song.revision==UINT64_MAX)return;
    ++t.library.revision;++t.song.revision;
    if(t.song.validate(t.library)!=Result::ok)return;
    s=std::move(t);
}
void need_room(State&s,unsigned needed){make_room(s,needed);if(s.library.entries.size()+needed>library_limit)throw std::runtime_error("Project pattern limit (255): remove unused patterns");}
}
extern "C" int pt_arr_pattern_room(unsigned needed){
 if(!needed||needed>library_limit)return 0;
 try{auto current=snapshot();if(current->library.entries.size()+needed<=library_limit)return 1;
  State candidate=*current;make_room(candidate,needed);return candidate.library.entries.size()+needed<=library_limit?1:0;
 }catch(...){return -1;}
}

namespace {
std::array<uint64_t,2> sequence_mask(int seq){
 std::array<uint64_t,2> mask{};if(music_sequence_mutes_get&&seq>=0&&seq<128)music_sequence_mutes_get((unsigned)seq,mask.data());return mask;
}
void filter_sequence_mutes(const Arrangement&song,const Library&library,PreparedArrangement&prepared){
 prepared.notes.erase(std::remove_if(prepared.notes.begin(),prepared.notes.end(),[&](const ScheduledNote&note){
  for(const auto&clip:song.clips)if(clip.id==note.clip&&!clip.audio_asset.empty())return false;
  for(const auto&e:library.entries)if(e.pattern.id()==note.pattern){unsigned pad=note.source_pad<128?note.source_pad:prepared.targets[note.target].pad;return e.link>=0?((e.source_mutes[pad/64]>>(pad%64))&1)!=0:((e.mask[pad>>3]>>(pad&7))&1)!=0;}
  return false;
 }),prepared.notes.end());
}
}
extern "C" int pt_sequence_mutes_refresh(void){try{
 auto old=snapshot();if(old->mode==2||old->arr_mode==2)return 2;
 std::array<std::array<uint64_t,2>,library_limit> masks{};bool changed=false;
 for(unsigned i=0;i<old->library.entries.size();++i){masks[i]=sequence_mask(old->library.entries[i].link);changed|=masks[i]!=old->library.entries[i].source_mutes;}
 if(!changed)return 2;
 if(old->library.revision==UINT64_MAX)return 0;
 auto next=std::make_shared<State>(*old);for(unsigned i=0;i<next->library.entries.size();++i)next->library.entries[i].source_mutes=masks[i];++next->library.revision;
 std::lock_guard<std::mutex>lock(mutex);if(current!=old||serial.load()==UINT64_MAX)return 0;current=std::move(next);serial.fetch_add(1);return 1;
}catch(...){set_error("Sequence mutes: refresh failed");return 0;}}
extern "C" int pt_link_seq(unsigned index){try{auto s=snapshot();return index<s->library.entries.size()?s->library.entries[index].link:-1;}catch(...){return -1;}}
extern "C" int pt_arr_add_link(uint64_t track,int64_t start,int seq,const step_event*ev,unsigned n,int64_t length,const char*key,const int pad_note[128],uint64_t*out){
 if(!out||seq<0||seq>=128||start<0||!pt_sequence_mutes_refresh())return 0;
 Id created=0;
 int ok=edit_state([&](State&s){
  Id pattern=0;Result result=Result::ok;
  for(unsigned pass=0;pass<2&&!pattern;++pass){
   for(auto&e:s.library.entries){if(!plain_link(e)||e.link!=seq)continue; /* reuse: a Seq block always plays the live sequence */
    Pattern value;result=link_pattern(e.pattern.id(),e.pattern.revision()+1,e.mask,ev,n,length,key,pad_note,value);if(result!=Result::ok)return result;
    bool clash=false;for(const auto&c:s.song.clips)if(c.audio_asset.empty()&&c.pattern==e.pattern.id()&&c.offset>=length)clash=true;
    if(clash)continue;
    if(!same_pattern(value,e.pattern)){std::size_t total=value.events().size();for(const auto&o:s.library.entries)if(&o!=&e)total+=o.pattern.events().size();
     if(total>max_events)return Result::limit;
     e.pattern=std::move(value);++s.library.revision;}
    pattern=e.pattern.id();break;}
   if(!pattern&&!pass)make_room(s,1);
  }
  if(!pattern){
   need_room(s,1);if(s.library.next==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;
   LibraryEntry entry;entry.link=seq;entry.source_mutes=sequence_mask(seq);char name[24];std::snprintf(name,sizeof name,"Seq %02d",seq+1);entry.name=name;
   result=link_pattern(s.library.next,1,entry.mask,ev,n,length,key,pad_note,entry.pattern);if(result!=Result::ok)return result;
   std::size_t total=entry.pattern.events().size();for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
   pattern=s.library.next;s.library.entries.push_back(std::move(entry));++s.library.next;++s.library.revision;
  }
  if(length>library_tick_limit-start)return Result::limit;
  if(start+length>s.song.length){result=s.song.song_length(start+length,s.library);if(result!=Result::ok)return result;}
  Id row=track;if(!row){if(s.song.tracks.size()>=arrangement_track_limit)throw std::runtime_error("Arrange: 32 rows max");
   result=s.song.add_track("Track "+std::to_string(s.song.tracks.size()+1),s.library,row);if(result!=Result::ok)return result;}
  if(s.song.clips.size()>=arrangement_clip_limit)throw std::runtime_error("Arrange: 512 blocks max");
  result=s.song.add_clip(row,pattern,start,length,0,s.library,created);if(result==Result::ok)s.arr_mode=1;return result;
 });if(ok)*out=created;return ok;
}
/* A new Arrange insertion owns its MIDI and row mutes from this instant. */
extern "C" int pt_arr_add_sequence_copy_coloured(uint64_t track,int64_t start,int seq,const step_event*ev,unsigned n,int64_t length,const char*key,const int pad_note[128],double bpm,uint32_t colour,uint64_t*out){
 if(colour>0xffffffu)return 0;
 if(bpm&&(!std::isfinite(bpm)||bpm<20||bpm>999))return 0;
 if(!out||seq<0||seq>=128||start<0||length<=0||length>library_tick_limit-start)return 0;
 auto mutes=sequence_mask(seq);Id created=0;
 int ok=edit_state([&](State&s){
  need_room(s,1);if(s.library.next==UINT64_MAX||s.library.revision==UINT64_MAX)return Result::limit;
  LibraryEntry entry;char name[32];std::snprintf(name,sizeof name,"Seq %02d copy",seq+1);entry.name=name;entry.colour=colour;
  std::array<unsigned char,16>none{};auto result=link_pattern(s.library.next,1,none,ev,n,length,key,pad_note,entry.pattern);if(result!=Result::ok)return result;
  for(unsigned pad=0;pad<128;++pad)if((mutes[pad/64]>>(pad%64))&1)entry.mask[pad>>3]|=(unsigned char)(1u<<(pad&7));
  std::size_t total=entry.pattern.events().size();for(const auto&e:s.library.entries)total+=e.pattern.events().size();if(total>max_events)return Result::limit;
  Id pattern=s.library.next;s.library.entries.push_back(std::move(entry));++s.library.next;++s.library.revision;
  if(start+length>s.song.length){result=s.song.song_length(start+length,s.library);if(result!=Result::ok)return result;}
  Id row=track;if(!row){if(s.song.tracks.size()>=arrangement_track_limit)throw std::runtime_error("Arrange: 32 rows max");result=s.song.add_track("Track "+std::to_string(s.song.tracks.size()+1),s.library,row);if(result!=Result::ok)return result;}
  result=s.song.add_clip(row,pattern,start,length,0,s.library,created);if(result==Result::ok){s.song.clips.back().source_bpm=bpm;if(s.song.tempo.empty()&&bpm)s.song.tempo.push_back({0,bpm,AM_TEMPO_STEP});s.arr_mode=1;}return result;
 });if(ok)*out=created;return ok;
}
extern "C" int pt_arr_add_sequence_copy_tempo(uint64_t track,int64_t start,int seq,const step_event*ev,unsigned n,int64_t length,const char*key,const int pad_note[128],double bpm,uint64_t*out){return pt_arr_add_sequence_copy_coloured(track,start,seq,ev,n,length,key,pad_note,bpm,0,out);}
extern "C" int pt_arr_add_sequence_copy(uint64_t track,int64_t start,int seq,const step_event*ev,unsigned n,int64_t length,const char*key,const int pad_note[128],uint64_t*out){return pt_arr_add_sequence_copy_tempo(track,start,seq,ev,n,length,key,pad_note,0,out);}
/* Refresh one Seq block from its stock sequence. Not an Undo step. 2 unchanged, 1 updated, 0 refused. */
extern "C" int pt_link_sync(unsigned index,const step_event*ev,unsigned n,int64_t length,const char*key,const int pad_note[128]){try{
    int mutes_changed=pt_sequence_mutes_refresh();if(!mutes_changed)return 0;
    auto old=snapshot();if(old->mode==2||old->arr_mode==2)throw std::runtime_error("Newer song data: read only");
    if(index>=old->library.entries.size()||old->library.entries[index].link<0)throw std::runtime_error("Not a Seq block");
    const auto&entry=old->library.entries[index];Pattern value;
    auto result=link_pattern(entry.pattern.id(),entry.pattern.revision()+1,entry.mask,ev,n,length,key,pad_note,value);
    if(result!=Result::ok)throw std::runtime_error(message(result));
    if(same_pattern(value,entry.pattern))return mutes_changed==1?1:2;
    std::size_t total=value.events().size();for(unsigned i=0;i<old->library.entries.size();++i)if(i!=index)total+=old->library.entries[i].pattern.events().size();
    if(total>max_events)throw std::runtime_error("Pattern library limit");
    auto next=std::make_shared<State>(*old);Id id=entry.pattern.id();next->library.entries[index].pattern=std::move(value);++next->library.revision;
    bool moved=false;for(auto&c:next->song.clips)if(c.pattern==id&&c.offset>=length){c.offset=0;moved=true;}
    if(moved)++next->song.revision;
    if(next->song.validate(next->library)!=Result::ok)throw std::runtime_error("Seq block no longer fits");
    std::lock_guard<std::mutex>lock(mutex);if(current!=old)throw std::runtime_error("Project changed: retry");
    if(serial.load()==UINT64_MAX)throw std::runtime_error("Pattern receipt exhausted");
    current=std::move(next);serial.fetch_add(1);error[0]=0;return 1;
}catch(const std::bad_alloc&){set_error("Not enough memory for patterns");return 0;}catch(const std::exception&e){set_error(e.what());return 0;}catch(...){set_error("Seq block refresh failed");return 0;}}
namespace am_pattern {
static int prepare_song(PreparedArrangement&out,bool all){try{if(!pt_sequence_mutes_refresh())return 0;auto generation=epoch.load();if(expected_epoch&&expected_epoch!=generation)throw std::runtime_error("Project changed: reopen Patterns");auto s=snapshot();if(s->mode==2||s->arr_mode==2)throw std::runtime_error("Newer song data: read only");
    InstrumentArrangement routing=s->routing;
    if(all){for(auto&t:routing.layout.tracks){t.muted=false;t.solo=false;}for(auto&c:routing.layout.clips){bool frozen=false;for(const auto&a:routing.layout.clips)frozen|=a.frozen_from==c.id;if(!frozen)c.muted=false;}}
    PreparedArrangement prepared;auto result=prepare_block_instruments(routing,s->library,generation,prepared);if(result!=Result::ok)throw std::runtime_error(message(result));filter_sequence_mutes(s->song,s->library,prepared);
    std::lock_guard<std::mutex>lock(mutex);if(epoch.load()!=generation||current!=s)throw std::runtime_error("Song changed: prepare again");out=std::move(prepared);return 1;
}catch(const std::exception&e){set_error(e.what());return 0;}}
int pt_prepare_song(PreparedArrangement&out){return prepare_song(out,false);}
int pt_prepare_song_all(PreparedArrangement&out){return prepare_song(out,true);}
bool pt_prepared_current(const PreparedArrangement&prepared){std::lock_guard<std::mutex>lock(mutex);return current&&prepared.matches(epoch.load(),current->song,current->library);}
int pt_prepare_native_plan(const NativeDestination&destination,NativeArrangementPlan&out){try{
    if(!pt_sequence_mutes_refresh())return 0;
    const auto receipt=serial.load();
    PreparedArrangement prepared;if(!pt_prepare_song(prepared))return 0;
    NativeDestination resolved=destination;for(const auto&t:prepared.targets)if(t.synth_track){unsigned carrier;if(!am_synth_track_binding||!am_synth_track_binding(t.synth_track,prepared.project_epoch,&carrier))throw std::runtime_error("Synth instrument not prepared");resolved.synth_carriers[t.synth_track]=carrier;}
    NativeArrangementPlan value;auto result=prepare_native_plan(prepared,resolved,getter(),value);
    if(result!=NativePlanResult::ok){
        const char*reason=result==NativePlanResult::program_mismatch?"Arrange needs another Program":
            result==NativePlanResult::length_mismatch?"Native sequence length differs":
            result==NativePlanResult::mapping_unavailable?"Native pad mapping unavailable":
            result==NativePlanResult::transport_running?"Stop transport before preparing":
            result==NativePlanResult::transport_unavailable?"Native transport unavailable":
            result==NativePlanResult::stale?"Project changed: prepare again":"Arrange native plan refused";
        throw std::runtime_error(reason);
    }
    std::lock_guard<std::mutex>lock(mutex);
    if(!current||serial.load()!=receipt||!prepared.matches(epoch.load(),current->song,current->library))throw std::runtime_error("Song changed: prepare again");
    value.store_receipt=receipt;
    out=std::move(value);error[0]=0;return 1;
}catch(const std::exception&e){set_error(e.what());return 0;}}
static bool native_plan_current_locked(const NativeArrangementPlan&plan,const NativeDestination&destination){
    if(!current||current->mode==2||current->arr_mode==2||!plan.store_receipt||plan.store_receipt!=serial.load())return false;
    PreparedArrangement metadata;metadata.project_epoch=epoch.load();metadata.arrangement_revision=current->song.revision;
    metadata.library_revision=current->library.revision;metadata.length=current->song.length;return plan.matches(metadata,destination);
}
bool pt_native_plan_current(const NativeArrangementPlan&plan,const NativeDestination&destination){
    std::lock_guard<std::mutex>lock(mutex);return native_plan_current_locked(plan,destination);
}
int pt_prepare_native_material(const NativeDestination&destination,std::shared_ptr<const NativePlaybackMaterial>&out){try{
    NativeArrangementPlan plan;if(!pt_prepare_native_plan(destination,plan))return 0;
    std::shared_ptr<const NativePlaybackMaterial>value;
    auto result=NativePlaybackMaterial::prepare(image,plan,value);
    if(result!=NativeMaterialResult::ok)throw std::runtime_error(result==NativeMaterialResult::unsupported?"Native Events ABI unavailable":
        result==NativeMaterialResult::allocation_failed?"Arrange native material: out of memory":"Arrange native material refused");
    {
        std::lock_guard<std::mutex>lock(mutex);
        if(!native_plan_current_locked(plan,destination))throw std::runtime_error("Song changed: prepare again");
        out.swap(value);error[0]=0;
    }
    return 1; /* Retired value is released after the Store lock, on this owner. */
}catch(const std::exception&e){set_error(e.what());return 0;}}
}
extern "C" void pt_archive_save(void*data,void*a,void(*original)(void*,void*)){
    auto s=snapshot();std::string payload=s->mode==2?s->opaque:s->mode==1?library_encode(s->library):"";
    std::string arrangement=s->arr_mode==2?s->arr_opaque:s->arr_mode==1?block_instruments_encode(s->routing,s->library):"";original(data,a);
    auto write=[&](const char*key,const std::string&value){struct {const char*data;std::size_t size,capacity,unused;}text={value.data(),value.size(),value.size(),0};reinterpret_cast<void(*)(void*,const char*,const void*)>(image+0x1d27d90)(a,key,&text);};
    if(s->mode)write(archive_key,payload);
    if(s->arr_mode)write(arrangement_key,arrangement);
}
extern "C" void pt_archive_load(void*data,void*a,void(*original)(void*,void*)){
    original(data,a);if(!transaction)return;try{if(transaction->captured)throw std::runtime_error("Multiple pattern objects");transaction->captured=true;transaction->value=capture_archive(a);}catch(...){transaction->failure=std::current_exception();}
}
extern "C" int pt_archive_read(void*data,void*json,int(*original)(void*,void*)){
    if(transaction)throw std::runtime_error("Nested pattern read");
    Transaction pending;pending.value=std::make_shared<State>();
    struct Scope {~Scope(){transaction=nullptr;}}scope;transaction=&pending;
    int ok=original(data,json);if(pending.failure)std::rethrow_exception(pending.failure);if(ok)publish(std::move(pending.value));return ok;
}
/* Arrange v2 stage 1: the whole song as native note events for ONE stock sequence
 * (MPC Sample has one Program per project, so all rows merge safely). Uses the
 * existing preparation (clip windows, mutes/solo) and native plan (pad -> current
 * note). Control/UI owner only. Returns 1 ok, 0 refused (pt_error), -1 too many. */
extern "C" int am_arrange_render(const char*program_key,const int pad_to_note[128],int transport_running,
                                 struct step_event*out,unsigned capacity,unsigned*count,int64_t*length){
    using namespace am_pattern;
    if(!program_key||!pad_to_note||!out||!count||!length){set_error("Arrange render: invalid call");return 0;}
    try{
        auto song=snapshot();for(const auto&c:song->song.clips)if(!c.audio_asset.empty()&&(c.offset||c.length!=c.audio_ticks)){set_error("Audio trim requires window rendering");return 0;}
        PreparedArrangement prepared;if(!pt_prepare_song(prepared))return 0;
        NativeDestination d;d.project_epoch=prepared.project_epoch;d.routing_revision=1;d.destination_revision=1;
        d.program_key=program_key;d.sequence_ticks=prepared.length;d.transport_valid=true;d.playing=transport_running!=0;
        d.any_program=true;
        int owners[128];for(int&o:owners)o=-1;
        for(unsigned pad=0;pad<128;++pad){int note=pad_to_note[pad];d.pad_to_note[pad]=note>=0&&note<128?note:-1;
            if(note>=0&&note<128)owners[note]=owners[note]==-1?(int)pad:-2;}
        for(unsigned n=0;n<128;++n)d.note_to_pad[n]=owners[n]>=0?owners[n]:-1;
        NativeArrangementPlan plan;if(!pt_prepare_native_plan(d,plan))return 0;
        if(plan.notes.size()>capacity){set_error("Arrange render: too many notes");return -1;}
        for(std::size_t i=0;i<plan.notes.size();++i)out[i]=plan.notes[i].native;
        *count=(unsigned)plan.notes.size();*length=prepared.length;error[0]=0;return 1;
    }catch(const std::bad_alloc&){set_error("Arrange render: out of memory");return 0;}
    catch(const std::exception&e){set_error(e.what());return 0;}
    catch(...){set_error("Arrange render failed");return 0;}
}

static int arr_reserved(uint64_t mask[2],bool include_seq){if(!mask)return 0;mask[0]=mask[1]=0;try{auto s=snapshot();for(const auto&c:s->song.clips)if(!c.audio_asset.empty()&&!c.frozen_from&&c.audio_asset.compare(0,15,"Freeze3/Import-"))mask[c.audio_pad/64]|=UINT64_C(1)<<(c.audio_pad%64);for(const auto&b:s->routing.blocks)if(!b.second.program_key.empty())mask[b.second.pad/64]|=UINT64_C(1)<<(b.second.pad%64);for(const auto&t:s->routing.instruments)if(am_synth_track_binding){unsigned carrier;if(am_synth_track_binding(t.id,epoch.load(),&carrier)&&carrier<128)mask[carrier/64]|=UINT64_C(1)<<(carrier%64);}if(include_seq&&am_synth_seq_reserved){uint64_t seq[2];if(!am_synth_seq_reserved(seq))return 0;mask[0]|=seq[0];mask[1]|=seq[1];}return 1;}catch(...){return 0;}}
extern "C" int pt_arr_audio_reserved(uint64_t mask[2]){return arr_reserved(mask,true);}
extern "C" int pt_arr_audio_reserved_for_synth(uint64_t mask[2]){return arr_reserved(mask,false);}
static int audio_windows(int64_t from,int64_t to,arrange_audio_window*out,unsigned capacity,uint64_t*receipt,bool all){
 if(!out||!receipt||from<0||to<0||!pt_sequence_mutes_refresh())return -1;
 try{auto s=snapshot();if(s->mode==2||s->arr_mode==2||s->song.validate(s->library)!=Result::ok)return -1;
  int64_t end=to?to:s->song.length;if(end<=from||end>s->song.length)return -1;
  bool solo=false;for(const auto&t:s->song.tracks)solo|=t.solo;unsigned count=0;
  for(const auto&c:s->song.clips){if(c.audio_asset.empty()||(!all&&c.muted)||c.start>=end||c.start+c.length<=from)continue;auto track=std::find_if(s->song.tracks.begin(),s->song.tracks.end(),[&](const ArrangementTrack&t){return t.id==c.track;});if(track==s->song.tracks.end()||(!all&&(track->muted||(solo&&!track->solo))))continue;
   if(count>=capacity)return -1;
   int64_t start=std::max(from,c.start),stop=std::min(end,c.start+c.length);auto&v=out[count++];v={};v.clip=c.id;v.track=c.track;v.mix=c.id;v.source=v.pad=c.audio_pad;v.frames=c.audio_frames;v.first=(uint64_t)((__int128)(c.offset+start-c.start)*c.audio_frames/c.audio_ticks);v.end=(uint64_t)((__int128)(c.offset+stop-c.start)*c.audio_frames/c.audio_ticks);v.start=start-from;v.length=stop-start;v.frozen=c.frozen_from!=0;
   if(c.audio_edit.end){const auto&e=c.audio_edit;v.edit={e.first,e.end,e.span,e.fade_in,e.fade_out,e.pitch,e.gain,e.warp,e.reverse,e.crossfade,e.curve,e.normalize};v.canonical_start=c.start-c.offset;v.view_offset=c.offset+start-c.start;v.first=e.first;v.end=e.end;}
   else if(c.frozen_from){long double origin=0,begin=0,finish=0;if(!am_arrange_tick_to_seconds||!am_arrange_tick_to_seconds(s->song.tempo.data(),(unsigned)s->song.tempo.size(),c.start,&origin)||!am_arrange_tick_to_seconds(s->song.tempo.data(),(unsigned)s->song.tempo.size(),start,&begin)||!am_arrange_tick_to_seconds(s->song.tempo.data(),(unsigned)s->song.tempo.size(),stop,&finish))return -1;v.first=std::min(c.audio_frames,(uint64_t)std::llround((begin-origin)*c.audio_rate));v.end=std::min(c.audio_frames,(uint64_t)std::llround((finish-origin)*c.audio_rate));}
   if(v.first>=v.end)return -1;
  }*receipt=serial.load();return (int)count;
 }catch(...){return -1;}
}
extern "C" int pt_arr_audio_windows(int64_t from,int64_t to,arrange_audio_window*out,unsigned capacity,uint64_t*receipt){return audio_windows(from,to,out,capacity,receipt,false);}
extern "C" int pt_arr_audio_windows_all(int64_t from,int64_t to,arrange_audio_window*out,unsigned capacity,uint64_t*receipt){return audio_windows(from,to,out,capacity,receipt,true);}
extern "C" int am_arrange_render_window_mixed(const char*key,const int map[128],int64_t from,int64_t to,const arrange_audio_window*windows,unsigned n,uint64_t receipt,step_event*out,unsigned capacity,unsigned*count,int64_t*length,float(*mix)[2]){
 if(!key||!map||!out||!count||!length||n>ARRANGE_AUDIO_WINDOWS||(!windows&&n)||!receipt||receipt!=pt_serial())return 0;
 try{
  arrange_audio_window expected[ARRANGE_AUDIO_WINDOWS];uint64_t check=0;int got=pt_arr_audio_windows(from,to,expected,ARRANGE_AUDIO_WINDOWS,&check);if(got<0||(unsigned)got!=n||check!=receipt)return 0;
  for(unsigned i=0;i<n;++i){const auto&a=expected[i],&b=windows[i];if(a.clip!=b.clip||a.mix!=b.mix||a.track!=b.track||a.source!=b.source||a.frames!=b.frames||a.first!=b.first||a.end!=b.end||a.start!=b.start||a.length!=b.length||!am_audio_edit_equal(&a.edit,&b.edit)||a.canonical_start!=b.canonical_start||a.view_offset!=b.view_offset||b.pad>128||(b.pad<128&&(map[b.pad]<0||map[b.pad]>127)))return 0;for(unsigned p=0;p<128;++p)if(b.pad<128&&p!=b.pad&&map[p]==map[b.pad])return 0;}
  auto s=snapshot();auto generation=epoch.load();if(expected_epoch&&expected_epoch!=generation)return 0;
  InstrumentArrangement patterns=s->routing;for(const auto&c:s->song.clips)if(!c.audio_asset.empty())patterns.blocks.erase(c.id);patterns.layout.clips.erase(std::remove_if(patterns.layout.clips.begin(),patterns.layout.clips.end(),[](const ArrangementClip&c){return !c.audio_asset.empty();}),patterns.layout.clips.end());
  PreparedArrangement prepared;if(prepare_block_instruments(patterns,s->library,generation,prepared)!=Result::ok)return 0;filter_sequence_mutes(s->song,s->library,prepared);NativeDestination d;d.project_epoch=prepared.project_epoch;d.routing_revision=d.destination_revision=1;d.program_key=key;d.sequence_ticks=prepared.length;d.transport_valid=true;d.any_program=true;
  for(unsigned p=0;p<128;++p)d.pad_to_note[p]=map[p]>=0&&map[p]<128?map[p]:-1;
  for(unsigned p=0;p<128;++p)if(map[p]>=0&&map[p]<128)d.note_to_pad[(unsigned)map[p]]=(int)p;
  for(const auto&t:prepared.targets)if(t.synth_track){unsigned carrier;if(!am_synth_track_binding||!am_synth_track_binding(t.synth_track,generation,&carrier)){set_error("Synth instrument not prepared");return 0;}d.synth_carriers[t.synth_track]=carrier;}
  NativeArrangementPlan plan;auto binding_result=prepare_native_plan(prepared,d,getter(),plan);if(binding_result!=NativePlanResult::ok){set_error(binding_result==NativePlanResult::program_mismatch?"Track instrument: Program changed":"Track instrument: pad mapping unavailable");return 0;}int64_t end=to?to:s->song.length;struct Note{step_event event;float l=1,r=1;};std::vector<Note>notes;
  for(const auto&note:plan.notes){bool audio=false;for(const auto&c:s->song.clips)if(c.id==note.clip){audio=!c.audio_asset.empty();break;}if(!audio&&note.native.time>=from&&note.native.time<end){Note value;value.event=note.native;value.event.time-=from;
   if(!s->routing.blocks.at(note.clip).synth)for(const auto&t:s->song.tracks)if(t.id==note.track){float g=t.level<=-600?0.f:std::pow(10.f,t.level/200.f),pan=t.pan/50.f;value.l=g*(pan>0?1-pan:1);value.r=g*(pan<0?1+pan:1);break;}
   notes.push_back(value);}}
  for(unsigned i=0;i<n;++i){if(windows[i].pad==128)continue;step_event e{};e.time=windows[i].start;e.type=3;float velocity=1;std::memcpy(e.data,&velocity,4);std::memcpy(e.data+24,&windows[i].length,8);e.data[32]=(unsigned char)map[windows[i].pad];e.data[34]=100;Note value;value.event=e;notes.push_back(value);}
  if(notes.size()>capacity||pt_serial()!=receipt)return 0;
  std::stable_sort(notes.begin(),notes.end(),[](const Note&a,const Note&b){return a.event.time<b.event.time;});for(unsigned i=0;i<notes.size();++i){out[i]=notes[i].event;if(mix){mix[i][0]=notes[i].l;mix[i][1]=notes[i].r;}}*count=(unsigned)notes.size();*length=end-from;return 1;
 }catch(...){return 0;}
}
extern "C" int am_arrange_render_window(const char*key,const int map[128],int64_t from,int64_t to,const arrange_audio_window*w,unsigned n,uint64_t receipt,step_event*out,unsigned cap,unsigned*count,int64_t*length){return am_arrange_render_window_mixed(key,map,from,to,w,n,receipt,out,cap,count,length,nullptr);}

#include "pattern_manager.inc"

#include "arrange_freeze.inc"

