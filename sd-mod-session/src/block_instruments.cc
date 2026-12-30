#include "block_instruments.h"
#include "synth_values.h"
#include <algorithm>
#include <set>
#include <tuple>
#include <climits>
extern "C" int am_synth_seq_instrument_retained(uint64_t) __attribute__((weak));
extern "C" int am_external_stage_clone(fx_stage*) __attribute__((weak));
namespace am_pattern {
namespace {
bool valid_mix(const InstrumentMix&m){return (m.output<=8||m.output==255)&&m.level>=-600&&m.level<=60&&m.pan>=-50&&m.pan<=50;}
const SynthInstrument*instrument(const InstrumentArrangement&s,Id id){for(const auto&i:s.instruments)if(i.id==id)return &i;return nullptr;}
bool same(const BlockInstrument&a,const BlockInstrument&b){return a.synth==b.synth&&a.program_key==b.program_key&&a.pad==b.pad&&a.audio_mix.output==b.audio_mix.output&&a.audio_mix.level==b.audio_mix.level&&a.audio_mix.pan==b.audio_mix.pan;}
template<class F>Result change(InstrumentArrangement&s,const Library&l,F f){
    auto r=s.validate(l);if(r!=Result::ok)return r;
    if(s.layout.revision==UINT64_MAX)return Result::limit;
    auto next=s;r=f(next);if(r!=Result::ok)return r;
    /* Nested layout commands already bump revision. Binding-only edits must too. */
    if(next.layout.revision==s.layout.revision)++next.layout.revision;
    r=next.validate(l);if(r==Result::ok)s=std::move(next);return r;
}
}
Result InstrumentArrangement::validate(const Library&l)const{
    auto r=layout.validate(l);if(r!=Result::ok)return r;
    if(!next_instrument||instruments.size()>8)return Result::limit;
    unsigned shared=0;for(const auto&i:instruments){if(i.direct_output&&!i.follow_input)return Result::invalid;shared+=i.follow_input;}if(shared>1)return Result::invalid;
    std::set<Id>ids,rows;
    for(const auto&t:layout.tracks)rows.insert(t.id);
    for(const auto&i:instruments){
        if(!i.id||i.id>=next_instrument||!ids.insert(i.id).second||i.name.empty()||i.name.size()>31||i.name.find('\0')!=std::string::npos
           ||!i.sound.synth||!i.sound.program_key.empty()||i.sound.pad||i.sound.output>8||i.mix.output>8||!valid_mix(i.mix))return Result::invalid;
        for(unsigned p=0;p<36;++p)if(!am_synth_value_valid(p,i.sound.parameters[p]))return Result::invalid;
        am_synth_channel c{};c.id=i.id;c.output=i.mix.output;c.level=i.mix.level;c.pan=i.mix.pan;c.mute=i.mute;c.solo=i.solo;c.fx_bypass=i.fx_bypass;c.fx=i.fx;if(!am_synth_channel_valid(&c))return Result::invalid;
    }
    std::set<Id>slot_ids;
    for(auto id:synth_slots)if(id){
        auto i=instrument(*this,id);
        if(!i)return Result::stale;
        if(i->follow_input||!slot_ids.insert(id).second)return Result::invalid;
    }
    if(sources.size()!=rows.size())return Result::invalid;
    for(const auto&r:synth_outputs)if(!rows.count(r.first)||r.second<1||r.second>3)return Result::invalid;
    for(const auto&s:sources)if(!rows.count(s.first)||(s.second&&!ids.count(s.second)))return Result::stale;
    if(blocks.size()!=layout.clips.size())return Result::invalid;
    for(const auto&c:layout.clips){auto it=blocks.find(c.id);if(it==blocks.end())return Result::invalid;const auto&b=it->second;
        if(!valid_mix(b.audio_mix)||b.pad>=128||b.program_key.size()>=128||b.program_key.find('\0')!=std::string::npos||b.program_key==unassigned_program_key)return Result::invalid;
        if(b.synth){if(!ids.count(b.synth))return Result::stale;if(!c.audio_asset.empty()||!b.program_key.empty()||b.pad)return Result::invalid;}
        if((b.program_key.empty()&&b.pad)||(!c.audio_asset.empty()&&(!b.program_key.empty()||b.pad)))return Result::invalid;
    }
    return Result::ok;
}
Result migrate_block_instruments(const Arrangement&old,const Library&l,InstrumentArrangement&out){
    auto r=old.validate(l);if(r!=Result::ok)return r;
    InstrumentArrangement s;s.layout=old;
    for(const auto&t:old.tracks){
        if(!valid_mix({t.out,t.level,t.pan}))return Result::invalid;
        if(t.instrument.synth){SynthInstrument i;i.id=s.next_instrument++;i.name=t.name;i.sound=t.instrument;
            i.mix.output=t.out==255||(!t.out&&t.instrument.output)?t.instrument.output:t.out;i.mix.level=t.level;i.mix.pan=t.pan;
            s.sources[t.id]=i.id;s.instruments.push_back(i);
        }else s.sources[t.id]=0;
        for(const auto&c:old.clips)if(c.track==t.id){BlockInstrument b;
            if(c.audio_asset.empty()){b.synth=s.sources[t.id];if(!b.synth){b.program_key=t.instrument.program_key;b.pad=t.instrument.pad;}}
            else {b.audio_mix.output=t.out;b.audio_mix.level=t.level;b.audio_mix.pan=t.pan;}
            s.blocks.emplace(c.id,b);
        }
    }
    r=s.validate(l);if(r==Result::ok)out=std::move(s);return r;
}
Result InstrumentArrangement::move_clip(Id id,Id row,std::int64_t start,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){return s.layout.move_clip(id,row,start,l);});}
Result InstrumentArrangement::add_clip(Id row,Id pattern,std::int64_t start,std::int64_t length,std::int64_t offset,const Library&l,Id&out){
    Id created=0;auto r=change(*this,l,[&](InstrumentArrangement&s){auto source=s.sources.find(row);if(source==s.sources.end())return Result::stale;
        auto r=s.layout.add_clip(row,pattern,start,length,offset,l,created);if(r!=Result::ok)return r;
        BlockInstrument b;b.synth=source->second;
        if(!b.synth)for(const auto&t:s.layout.tracks)if(t.id==row&&!t.instrument.synth){b.program_key=t.instrument.program_key;b.pad=t.instrument.pad;}
        s.blocks.emplace(created,b);return Result::ok;
    });if(r==Result::ok)out=created;return r;
}
Result InstrumentArrangement::copy_clip(Id id,Id row,std::int64_t start,const Library&l,Id&out){Id created=0;auto r=change(*this,l,[&](InstrumentArrangement&s){auto r=s.layout.copy_clip(id,row,start,l,created);if(r==Result::ok)s.blocks.emplace(created,s.blocks.at(id));return r;});if(r==Result::ok)out=created;return r;}
Result InstrumentArrangement::cut_clip(Id id,std::int64_t at,const Library&l,Id&out){Id created=0;auto r=change(*this,l,[&](InstrumentArrangement&s){auto r=s.layout.cut_clip(id,at,l,created);if(r==Result::ok)s.blocks.emplace(created,s.blocks.at(id));return r;});if(r==Result::ok)out=created;return r;}
Result InstrumentArrangement::join_clips(Id a,Id b,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){auto x=s.blocks.find(a),y=s.blocks.find(b);if(x==s.blocks.end()||y==s.blocks.end()||!same(x->second,y->second))return Result::invalid;auto r=s.layout.join_clips(a,b,l);if(r==Result::ok)for(auto i=s.blocks.begin();i!=s.blocks.end();){bool used=false;for(const auto&c:s.layout.clips)used|=c.id==i->first;if(!used)i=s.blocks.erase(i);else ++i;}return r;});}
Result InstrumentArrangement::erase_clip(Id id,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){auto r=s.layout.erase_clip(id,l);if(r==Result::ok)for(auto i=s.blocks.begin();i!=s.blocks.end();){bool used=false;for(const auto&c:s.layout.clips)used|=c.id==i->first;if(!used)i=s.blocks.erase(i);else ++i;}return r;});}
Result InstrumentArrangement::erase_track(Id id,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){std::vector<Id>removed;for(const auto&c:s.layout.clips)if(c.track==id)removed.push_back(c.id);auto r=s.layout.erase_track(id,l);if(r==Result::ok){s.sources.erase(id);s.synth_outputs.erase(id);for(auto c:removed)s.blocks.erase(c);}return r;});}
Result InstrumentArrangement::assign_clip(Id clip,Id synth,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){auto b=s.blocks.find(clip);if(!synth||!instrument(s,synth)||b==s.blocks.end())return Result::invalid;for(const auto&c:s.layout.clips)if(c.id==clip&&!c.audio_asset.empty())return Result::invalid;b->second.synth=synth;b->second.program_key.clear();b->second.pad=0;return Result::ok;});}
Result InstrumentArrangement::source(Id row,Id synth,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){if(synth&&!instrument(s,synth))return Result::stale;for(const auto&t:s.layout.tracks)if(t.id==row){s.sources[row]=synth;return Result::ok;}return Result::invalid;});}
bool instrument_referenced(const InstrumentArrangement&s,Id id){
    if(!id)return false;
    for(auto owner:s.synth_slots)if(owner==id)return true;
    if(am_synth_seq_instrument_retained&&am_synth_seq_instrument_retained(id))return true;
    for(const auto&t:s.layout.tracks){auto i=s.sources.find(t.id);if(i!=s.sources.end()&&i->second==id)return true;}
    for(const auto&c:s.layout.clips){auto i=s.blocks.find(c.id);if(i!=s.blocks.end()&&i->second.synth==id)return true;}
    return false;
}
void reclaim_unused_instruments(InstrumentArrangement&s){
    s.instruments.erase(std::remove_if(s.instruments.begin(),s.instruments.end(),[&](const SynthInstrument&i){return !instrument_referenced(s,i.id);}),s.instruments.end());
}
Result InstrumentArrangement::create_instrument(const SynthInstrument&value,const Library&l,Id&out){Id created=0;auto r=change(*this,l,[&](InstrumentArrangement&s){if(s.instruments.size()>=8)reclaim_unused_instruments(s);if(s.instruments.size()>=8||s.next_instrument==UINT64_MAX)return Result::limit;auto i=value;i.id=created=s.next_instrument++;s.instruments.push_back(i);return Result::ok;});if(r==Result::ok)out=created;return r;}
Result InstrumentArrangement::bind_synth_slot(unsigned slot,Id id,const Library&l){
 return change(*this,l,[&](InstrumentArrangement&s){
  if(slot>=s.synth_slots.size())return Result::invalid;
  if(id){auto i=instrument(s,id);if(!i)return Result::stale;
   if(i->follow_input)return Result::invalid;
   for(unsigned k=0;k<s.synth_slots.size();++k)if(k!=slot&&s.synth_slots[k]==id)return Result::invalid;
  }
  s.synth_slots[slot]=id;s.synth_slots_initialized=true;return Result::ok;
 });
}
Result InstrumentArrangement::create_synth_slot(unsigned slot,const SynthInstrument&value,const Library&l,Id&out){
 Id created=0;auto r=change(*this,l,[&](InstrumentArrangement&s){
  if(slot>=s.synth_slots.size()||s.synth_slots[slot]||value.follow_input||value.direct_output)return Result::invalid;
  auto r=s.create_instrument(value,l,created);if(r!=Result::ok)return r;
  s.synth_slots[slot]=created;s.synth_slots_initialized=true;return Result::ok;
 });if(r==Result::ok)out=created;return r;
}
Result InstrumentArrangement::copy_instrument(Id id,const std::string&name,const Library&l,Id&out){
 auto i=instrument(*this,id);if(!i)return Result::stale;auto copy=*i;copy.follow_input=copy.direct_output=false;copy.name=name;
 for(unsigned n=0;n<copy.fx.count;++n)if(copy.fx.stage[n].kind==FX_STAGE_EXTERNAL&&
    (!am_external_stage_clone||!am_external_stage_clone(&copy.fx.stage[n])))return Result::invalid;
 return create_instrument(copy,l,out);
}
Result InstrumentArrangement::erase_instrument(Id id,const Library&l){return change(*this,l,[&](InstrumentArrangement&s){if(instrument_referenced(s,id))return Result::invalid;auto i=std::find_if(s.instruments.begin(),s.instruments.end(),[&](const SynthInstrument&i){return i.id==id;});if(i==s.instruments.end())return Result::stale;s.instruments.erase(i);return Result::ok;});}
Result InstrumentArrangement::track_synth_output(Id row,unsigned slot,const Library&l){
 return change(*this,l,[&](InstrumentArrangement&s){
  if(slot>3||!s.sources.count(row))return Result::invalid;
  if(slot){s.synth_outputs[row]=slot;s.synth_slots_initialized=true;}else s.synth_outputs.erase(row);
  return Result::ok;
 });
}
BlockInstrument playback_block_binding(const InstrumentArrangement&s,Id clip){
 auto b=s.blocks.at(clip);
 for(const auto&c:s.layout.clips)if(c.id==clip){
  auto route=s.synth_outputs.find(c.track);
  if(c.audio_asset.empty()&&route!=s.synth_outputs.end()){
   b.synth=s.synth_slots.at(route->second-1);b.program_key.clear();b.pad=0;
  }
  break;
 }
 return b;
}
bool track_has_unassigned_midi(const InstrumentArrangement&s,const Library&l,Id row){
 for(const auto&c:s.layout.clips)if(c.track==row&&c.audio_asset.empty()){
  const Pattern*p=nullptr;for(const auto&e:l.entries)if(e.pattern.id()==c.pattern){p=&e.pattern;break;}
  if(!p||p->events().empty())continue;
  auto route=s.synth_outputs.find(row);
  if(route!=s.synth_outputs.end()){if(!s.synth_slots.at(route->second-1))return true;continue;}
  const auto&binding=s.blocks.at(c.id);if(binding.synth||!binding.program_key.empty())continue;
  for(const auto&e:p->events())if(p->routes()[e.route].program_key==unassigned_program_key)return true;
 }
 return false;
}
Result prepare_block_instruments(const InstrumentArrangement&s,const Library&l,std::uint64_t epoch,PreparedArrangement&out){
    auto r=s.validate(l);if(r!=Result::ok)return r;if(!epoch)return Result::invalid;
    PreparedArrangement result;result.project_epoch=epoch;result.arrangement_revision=s.layout.revision;result.library_revision=l.revision;result.length=s.layout.length;
    using Key=std::tuple<std::string,unsigned,unsigned,bool,Id>;std::map<Key,unsigned>targets;
    bool solo=false;for(const auto&t:s.layout.tracks)solo|=t.solo;
    /* Reuse the proven onset/gate compiler per block. This runs before Play,
     * never on the audio thread. It cannot inherit a destination row's sound. */
    for(unsigned row=0;row<s.layout.tracks.size();++row){const auto&t=s.layout.tracks[row];if(t.muted||(solo&&!t.solo))continue;
        for(const auto&c:s.layout.clips)if(c.track==t.id&&!c.muted){Arrangement one;one.next=s.layout.next;one.revision=s.layout.revision;one.length=s.layout.length;one.tracks={t};one.clips={c};one.clips[0].frozen_from=0;one.clips[0].frozen_was_muted=false;one.tracks[0].solo=false;
            auto&v=one.tracks[0].instrument;v=TrackInstrument{};const auto b=playback_block_binding(s,c.id);
            if(c.audio_asset.empty()&&s.synth_outputs.count(c.track)&&!b.synth)continue;
            if(b.synth)v=instrument(s,b.synth)->sound;else {v.program_key=b.program_key;v.pad=b.pad;}
            PreparedArrangement p;r=prepare_arrangement(one,l,epoch,p);if(r!=Result::ok)return r;
            if(p.notes.size()>max_events-result.notes.size())return Result::limit;
            std::vector<unsigned>remap;
            for(auto target:p.targets){
                if(c.audio_asset.empty()&&!b.synth&&target.program_key==unassigned_program_key){remap.push_back(UINT_MAX);continue;}
                target.synth_track=b.synth;Key k(target.program_key,target.pad,target.source_note,target.explicit_program,target.synth_track);auto it=targets.find(k);
                if(it==targets.end()){if(result.targets.size()>=max_routes)return Result::limit;unsigned n=result.targets.size();result.targets.push_back(target);it=targets.emplace(k,n).first;}remap.push_back(it->second);}
            for(auto n:p.notes){if(remap[n.target]==UINT_MAX)continue;n.target=remap[n.target];n.track_order=row;result.notes.push_back(n);}
        }
    }
    std::stable_sort(result.notes.begin(),result.notes.end(),[](const ScheduledNote&a,const ScheduledNote&b){return std::tie(a.native.time,a.track_order,a.clip,a.event)<std::tie(b.native.time,b.track_order,b.clip,b.event);});
    out=std::move(result);return Result::ok;
}
}
