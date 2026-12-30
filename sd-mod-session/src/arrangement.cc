#include "arrangement.h"
#include "synth_values.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
namespace am_pattern {
namespace {
const Pattern*pattern(const Library&library,Id id){
    const Pattern*found=nullptr;
    for(const auto&e:library.entries)if(e.pattern.id()==id){if(found)return nullptr;found=&e.pattern;}
    return found;
}
ArrangementClip*clip(Arrangement&song,Id id){for(auto&c:song.clips)if(c.id==id)return &c;return nullptr;}
std::int64_t audio_extent(const ArrangementClip&c){return c.audio_edit.end?c.audio_edit.span:c.audio_ticks;}
std::int64_t phase(std::int64_t offset,std::int64_t delta,std::int64_t period){
    auto rem=delta%period;return offset>=period-rem?offset-(period-rem):offset+rem;
}
template<class F>Result change(Arrangement&song,const Library&library,F operation){
    Result current=song.validate(library);if(current!=Result::ok)return current;
    if(song.revision==UINT64_MAX)return Result::limit;
    Arrangement value=song;Result result=operation(value);if(result!=Result::ok)return result;
    result=value.validate(library);if(result!=Result::ok)return result;
    ++value.revision;song=std::move(value);return Result::ok;
}
bool next_id(Arrangement&song,Id&out){if(!song.next||song.next==UINT64_MAX)return false;out=song.next++;return true;}
}
Result Arrangement::validate(const Library&library)const{
    if(!next||!revision||length<=0||length>library_tick_limit)return Result::invalid;
    if(tracks.size()>arrangement_track_limit||clips.size()>arrangement_clip_limit)return Result::limit;
    if(tempo.size()>128)return Result::limit;
    for(unsigned i=0;i<tempo.size();++i){const auto&p=tempo[i];
        if((!i&&p.tick)||p.tick<0||p.tick>library_tick_limit||!std::isfinite(p.bpm)||p.bpm<20||p.bpm>999||p.curve>AM_TEMPO_LINEAR||(i&&p.tick<=tempo[i-1].tick))return Result::invalid;
    }
    std::size_t automation_points = 0;
    std::uint32_t recorded = 0;
    for (unsigned lane = 0; lane < automation.size(); ++lane) {
        const auto &points = automation[lane];
        if(!points.empty())recorded|=UINT32_C(1)<<lane;
        automation_points += points.size();
        if (points.size() > AM_AUTO_POINT_LIMIT || automation_points > AM_AUTO_TOTAL_LIMIT)
            return Result::limit;
        std::int64_t previous = -1;
        const bool pan = lane % AM_AUTO_FIELDS == AM_AUTO_PAN;
        for (const auto &point : points) {
            if (point.tick <= previous || point.tick > library_tick_limit ||
                point.curve > AM_AUTO_RELEASE) return Result::invalid;
            if (pan ? !(point.value >= -1 && point.value <= 1) :
                !(point.value == -INFINITY || (point.value >= -60 && point.value <= 6)))
                return Result::invalid;
            previous = point.tick;
        }
    }
    if (plugin_automation.size() > AM_AUTO_PLUGIN_LANES) return Result::limit;
    std::set<std::tuple<unsigned,std::uint64_t,unsigned>> plugin_targets;
    for (unsigned i=0;i<plugin_automation.size();++i) {
        const auto &lane=plugin_automation[i];
        if(!lane.points.empty())recorded|=UINT32_C(1)<<(AM_AUTO_MIX_LANES+i);
        const auto &target = lane.target;
        if (!target.instance || !am_auto_target_parameter_valid(target.kind,target.parameter) ||
            !target.label[0] || !std::memchr(target.label, 0, sizeof target.label) ||
            !plugin_targets.emplace(target.kind,target.instance,target.parameter).second) return Result::invalid;
        automation_points += lane.points.size();
        if (lane.points.size() > AM_AUTO_POINT_LIMIT || automation_points > AM_AUTO_TOTAL_LIMIT)
            return Result::limit;
        std::int64_t previous = -1;
        for (const auto &point : lane.points) {
            if (point.tick <= previous || point.tick > library_tick_limit ||
                point.curve > AM_AUTO_RELEASE || !(point.value >= 0 && point.value <= 1))
                return Result::invalid;
            if(am_auto_target_step(target.kind,target.parameter)&&point.curve==AM_AUTO_LINEAR)return Result::invalid;
            if(am_auto_target_boolean(target.kind,target.parameter)&&point.value!=0&&point.value!=1)return Result::invalid;
            previous = point.tick;
        }
    }
    for(unsigned lane=0;lane<automation_regions.size();++lane){
        const auto &regions=automation_regions[lane];
        if(regions.size()>AM_AUTO_REGION_LIMIT)return Result::limit;
        if(!regions.empty()&&lane>=AM_AUTO_MIX_LANES+plugin_automation.size())return Result::invalid;
        std::int64_t last=0;
        for(const auto &r:regions){
            if(lane>=AM_AUTO_MIX_LANES&&am_auto_target_step(plugin_automation[lane-AM_AUTO_MIX_LANES].target.kind,plugin_automation[lane-AM_AUTO_MIX_LANES].target.parameter)&&r.kind==AM_AUTO_REGION_LFO)return Result::invalid;
            if(r.start<last||r.end<=r.start||r.end>library_tick_limit||r.kind>AM_AUTO_REGION_LFO||r.muted>1)
                return Result::invalid;
            if(r.kind==AM_AUTO_REGION_LFO&&(r.period<16||r.period>15360||r.phase>127||
               r.offset>=r.period||r.centre>127||r.depth>127||r.shape>=AM_AUTO_SHAPES))
                return Result::invalid;
            last=r.end;
        }
        if(!regions.empty())recorded|=UINT32_C(1)<<lane;
    }
    if((automation_muted|automation_curve_muted)&~recorded)return Result::invalid;
    std::set<std::pair<Id,unsigned>> ordered_rows;
    for(const auto &key:row_order){
        if((key.track?(key.track>=next||key.lane):(key.lane>=automation_regions.size()))||
           !ordered_rows.emplace(key.track,key.lane).second)return Result::invalid;
    }
    if(row_order.size()>AM_ARRANGE_ROW_LIMIT)return Result::limit;
    std::set<Id>ids,track_ids,pattern_ids;
    for(const auto&e:library.entries)if(!e.pattern.id()||!pattern_ids.insert(e.pattern.id()).second)return Result::invalid;
    for(const auto&t:tracks){
        if(!t.id||t.id>=next||!ids.insert(t.id).second||t.name.empty()||t.name.size()>31||t.name.find('\0')!=std::string::npos)return Result::invalid;
        if(!t.instrument.synth){if(t.instrument.output)return Result::invalid;for(auto p:t.instrument.parameters)if(p)return Result::invalid;}
        if(t.instrument.synth){if(!t.instrument.program_key.empty()||t.instrument.pad||t.instrument.output>8)return Result::invalid;for(unsigned i=0;i<36;++i)if(!am_synth_value_valid(i,t.instrument.parameters[i]))return Result::invalid;}
        else if(t.instrument.program_key.empty()){if(t.instrument.pad||t.instrument.output)return Result::invalid;}
        else if(t.instrument.program_key==unassigned_program_key||t.instrument.program_key.size()>=128||t.instrument.program_key.find('\0')!=std::string::npos||t.instrument.pad>=128)return Result::invalid;
        track_ids.insert(t.id);
    }
    std::vector<const ArrangementClip*>ordered;ordered.reserve(clips.size());
    for(const auto&c:clips){
        if(c.source_bpm&&(!std::isfinite(c.source_bpm)||c.source_bpm<20||c.source_bpm>999))return Result::invalid;
        if(!c.id||c.id>=next||!ids.insert(c.id).second||!track_ids.count(c.track)||(!c.pattern&&c.audio_asset.empty())
           ||c.start<0||c.length<=0||c.start>length||c.length>length-c.start)return Result::invalid;
        if(!c.audio_asset.empty()){
            if(c.pattern||c.audio_asset.size()>127||c.audio_asset.find('\0')!=std::string::npos||c.audio_asset.find("..")!=std::string::npos||c.audio_asset[0]=='/'||c.audio_asset.find('\\')!=std::string::npos
               ||!c.audio_frames||c.audio_frames>(UINT32_MAX-36)/6||(c.audio_rate<8000||c.audio_rate>192000||(c.audio_rate!=44100&&c.audio_asset.compare(0,15,"Freeze3/Import-")))||c.audio_pad>=128||!c.audio_sources||c.audio_sources>15||c.audio_tap>2||c.audio_ticks<=0||c.offset<0||c.offset>=audio_extent(c)||c.length>audio_extent(c)-c.offset)return Result::invalid;
            const auto&e=c.audio_edit;
            if(e.end){if(e.first>=e.end||e.end>c.audio_frames||e.span<=0||e.span>library_tick_limit||e.pitch< -2400||e.pitch>2400||e.gain< -600||e.gain>120||e.fade_in>44100u*3600u||e.fade_out>44100u*3600u||e.warp>1||e.reverse>1||e.crossfade>3||e.curve>2||e.normalize>1)return Result::invalid;}
            else if(e!=AudioClipEdit{})return Result::invalid;
        }else{const auto*p=pattern(library,c.pattern);if(!p)return Result::stale;
            if(c.audio_edit!=AudioClipEdit{})return Result::invalid;
            if(p->length()<=0||c.offset<0||c.offset>=p->length())return Result::invalid;}

        ordered.push_back(&c);
    }
    std::set<Id>frozen;
    for(const auto&c:clips){
        if(!c.frozen_from){if(c.frozen_was_muted)return Result::invalid;continue;}
        if(c.audio_asset.empty()||c.offset||!frozen.insert(c.frozen_from).second)return Result::invalid;
        const auto i=std::find_if(clips.begin(),clips.end(),[&](const ArrangementClip&v){return v.id==c.frozen_from;});
        if(i==clips.end()||!i->audio_asset.empty()||!i->muted||i->track!=c.track||i->start!=c.start||i->length>c.length)return Result::invalid;
    }
    std::sort(ordered.begin(),ordered.end(),[](const ArrangementClip*a,const ArrangementClip*b){return std::tie(a->track,a->start)<std::tie(b->track,b->start);});
    /* Universal rows: Audio may overlap MIDI (recording over a playing part)
     * or Audio (crossfade). MIDI/MIDI overlap still requires separate rows. */
    Id row=0;std::int64_t midi_end=0;bool first=true;
    for(const auto*c:ordered){
        if(first||c->track!=row){row=c->track;midi_end=0;first=false;}
        if(!c->audio_asset.empty())continue;
        if(c->start<midi_end)return Result::invalid;
        midi_end=c->start+c->length;
    }
    return Result::ok;
}
Result Arrangement::add_track(const std::string&name,const Library&library,Id&out){
    Id created=0;auto result=change(*this,library,[&](Arrangement&s){if(s.tracks.size()>=arrangement_track_limit||!next_id(s,created))return Result::limit;ArrangementTrack t;t.id=created;t.name=name;s.tracks.push_back(t);return Result::ok;});
    if(result==Result::ok)out=created;
    return result;
}
Result Arrangement::add_clip(Id track,Id source,std::int64_t start,std::int64_t duration,std::int64_t offset,const Library&library,Id&out){
    Id created=0;auto result=change(*this,library,[&](Arrangement&s){if(s.clips.size()>=arrangement_clip_limit||!next_id(s,created))return Result::limit;ArrangementClip c;c.id=created;c.track=track;c.pattern=source;c.start=start;c.length=duration;c.offset=offset;s.clips.push_back(c);return Result::ok;});
    if(result==Result::ok)out=created;
    return result;
}
Result Arrangement::copy_clip(Id source,Id track,std::int64_t start,const Library&library,Id&out){
    Id created=0;auto result=change(*this,library,[&](Arrangement&s){auto*c=clip(s,source);if(!c)return Result::invalid;auto copy=*c;if(s.clips.size()>=arrangement_clip_limit||!next_id(s,created))return Result::limit;copy.id=created;copy.track=track;copy.start=start;s.clips.push_back(copy);return Result::ok;});
    if(result==Result::ok)out=created;
    return result;
}
Result Arrangement::move_clip(Id id,Id track,std::int64_t start,const Library&library){return change(*this,library,[&](Arrangement&s){auto*c=clip(s,id);if(!c)return Result::invalid;c->track=track;c->start=start;return Result::ok;});}
Result Arrangement::resize_clip(Id id,std::int64_t length,const Library&library){return change(*this,library,[&](Arrangement&s){auto*c=clip(s,id);if(!c)return Result::invalid;if(!c->audio_asset.empty()&&(length<=0||length>audio_extent(*c)-c->offset))return Result::invalid;c->length=length;return Result::ok;});}
Result Arrangement::edit_clip(Id id,Id track,std::int64_t start,std::int64_t length,const Library&library){return change(*this,library,[&](Arrangement&s){auto*c=clip(s,id);if(!c)return Result::invalid;if(!c->audio_asset.empty()&&(length<=0||length>audio_extent(*c)-c->offset))return Result::invalid;c->track=track;c->start=start;c->length=length;return Result::ok;});}
Result Arrangement::rebind_clip(Id id,Id pattern,const Library&library){return change(*this,library,[&](Arrangement&s){auto*c=clip(s,id);if(!c)return Result::invalid;c->pattern=pattern;return Result::ok;});}
Result Arrangement::erase_clip(Id id,const Library&library){return change(*this,library,[&](Arrangement&s){
 auto it=std::find_if(s.clips.begin(),s.clips.end(),[&](const ArrangementClip&c){return c.id==id;});if(it==s.clips.end())return Result::invalid;
 if(it->frozen_from)for(auto&c:s.clips)if(c.id==it->frozen_from)c.muted=it->frozen_was_muted;
 s.clips.erase(std::remove_if(s.clips.begin(),s.clips.end(),[&](const ArrangementClip&c){return c.id==id||c.frozen_from==id;}),s.clips.end());return Result::ok;
});}
Result Arrangement::erase_track(Id id,const Library&library){return change(*this,library,[&](Arrangement&s){
    auto it=std::find_if(s.tracks.begin(),s.tracks.end(),[&](const ArrangementTrack&t){return t.id==id;});if(it==s.tracks.end())return Result::invalid;
    s.tracks.erase(it);s.clips.erase(std::remove_if(s.clips.begin(),s.clips.end(),[&](const ArrangementClip&c){return c.track==id;}),s.clips.end());return Result::ok;});}
Result Arrangement::cut_clip(Id id,std::int64_t cursor,const Library&library,Id&out){
    Id created=0;auto result=change(*this,library,[&](Arrangement&s){
        auto*c=clip(s,id);if(!c)return Result::invalid;
        if(cursor<=c->start||cursor>=c->start+c->length)return Result::invalid;
        auto*p=c->audio_asset.empty()?pattern(library,c->pattern):nullptr;if(c->audio_asset.empty()&&!p)return Result::stale;
        if(s.clips.size()>=arrangement_clip_limit||!next_id(s,created))return Result::limit;
        auto right=*c;auto delta=cursor-c->start;right.id=created;right.start=cursor;right.length-=delta;right.offset=p?phase(c->offset,delta,p->length()):c->offset+delta;c->length=delta;s.clips.push_back(right);return Result::ok;
    });if(result==Result::ok)out=created;return result;
}
Result Arrangement::join_clips(Id first,Id second,const Library&library){return change(*this,library,[&](Arrangement&s){
    if(first==second)return Result::invalid;
    auto*a=clip(s,first),*b=clip(s,second);if(!a||!b)return Result::invalid;
    if(a->start>b->start)std::swap(a,b);
    if(!a->audio_asset.empty()||!b->audio_asset.empty()){
        if(a->audio_asset.empty()||a->audio_asset!=b->audio_asset||a->audio_pad!=b->audio_pad||a->audio_frames!=b->audio_frames||a->audio_ticks!=b->audio_ticks||a->audio_rate!=b->audio_rate||a->audio_sources!=b->audio_sources||a->audio_tap!=b->audio_tap||a->audio_edit!=b->audio_edit||a->track!=b->track||a->muted!=b->muted||a->start+a->length!=b->start||a->offset+a->length!=b->offset)return Result::invalid;
        Id remove=b->id;a->length+=b->length;s.clips.erase(std::find_if(s.clips.begin(),s.clips.end(),[&](const ArrangementClip&c){return c.id==remove;}));return Result::ok;
    }
    const auto*p=pattern(library,a->pattern);if(!p)return Result::stale;
    if(a->track!=b->track||a->pattern!=b->pattern||a->muted!=b->muted||a->start+a->length!=b->start||phase(a->offset,a->length,p->length())!=b->offset)return Result::invalid;
    Id remove=b->id;a->length+=b->length;s.clips.erase(std::find_if(s.clips.begin(),s.clips.end(),[&](const ArrangementClip&c){return c.id==remove;}));return Result::ok;
});}
Result Arrangement::move_track(Id id,unsigned index,const Library&library){return change(*this,library,[&](Arrangement&s){if(index>=s.tracks.size())return Result::invalid;for(std::size_t i=0;i<s.tracks.size();++i)if(s.tracks[i].id==id){auto t=s.tracks[i];s.tracks.erase(s.tracks.begin()+long(i));s.tracks.insert(s.tracks.begin()+long(index),t);return Result::ok;}return Result::invalid;});}
Result Arrangement::track_state(Id id,bool muted,bool solo,const Library&library){return change(*this,library,[&](Arrangement&s){for(auto&t:s.tracks)if(t.id==id){t.muted=muted;t.solo=solo;return Result::ok;}return Result::invalid;});}
Result Arrangement::track_instrument(Id id,const TrackInstrument&instrument,const Library&library){return change(*this,library,[&](Arrangement&s){for(auto&t:s.tracks)if(t.id==id){t.instrument=instrument;return Result::ok;}return Result::invalid;});}
Result Arrangement::clip_state(Id id,bool muted,const Library&library){return change(*this,library,[&](Arrangement&s){auto*c=clip(s,id);if(!c)return Result::invalid;c->muted=muted;return Result::ok;});}
Result Arrangement::song_length(std::int64_t value,const Library&library){return change(*this,library,[&](Arrangement&s){s.length=value;return Result::ok;});}
bool PreparedArrangement::matches(std::uint64_t epoch,const Arrangement&song,const Library&library)const{return project_epoch==epoch&&arrangement_revision==song.revision&&library_revision==library.revision;}
Result prepare_arrangement(const Arrangement&song,const Library&library,std::uint64_t epoch,PreparedArrangement&out){
    if(!epoch)return Result::invalid;
    Result valid=song.validate(library);if(valid!=Result::ok)return valid;
    bool solo=false;for(const auto&t:song.tracks)solo|=t.solo;
    std::map<Id,unsigned>audible;for(unsigned i=0;i<song.tracks.size();++i){const auto&t=song.tracks[i];if(!t.muted&&(!solo||t.solo))audible[t.id]=i;}
    std::size_t count=0;
    for(const auto&c:song.clips)if(!c.muted&&audible.count(c.track)){if(!c.audio_asset.empty()){if(count>=max_events)return Result::limit;++count;continue;}const auto*p=pattern(library,c.pattern);for(const auto&e:p->events()){
        auto first=phase(e.native.time,p->length()-c.offset,p->length());
        if(first<c.length){auto occurrences=std::uint64_t((c.length-1-first)/p->length())+1;if(occurrences>max_events-count)return Result::limit;count+=std::size_t(occurrences);}
    }}
    PreparedArrangement value;value.project_epoch=epoch;value.arrangement_revision=song.revision;value.library_revision=library.revision;value.length=song.length;value.notes.reserve(count);
    std::map<std::tuple<std::string,unsigned,unsigned,bool,Id>,unsigned>targets;
    for(const auto&c:song.clips)if(!c.muted&&audible.count(c.track)){
      if(!c.audio_asset.empty()){
        auto key=std::make_tuple(std::string(unassigned_program_key),c.audio_pad,c.audio_pad,false,Id(0));auto it=targets.find(key);
        if(it==targets.end()){if(value.targets.size()>=max_routes)return Result::limit;unsigned index=value.targets.size();InstrumentTarget t;t.program_key=unassigned_program_key;t.pad=c.audio_pad;t.source_note=c.audio_pad;value.targets.push_back(t);it=targets.emplace(key,index).first;}
        ScheduledNote n;n.native.time=c.start;n.native.type=3;float velocity=1;std::memcpy(n.native.data,&velocity,4);std::memcpy(n.native.data+24,&c.length,8);n.native.data[32]=(unsigned char)c.audio_pad;n.native.data[34]=100;
        n.track=c.track;n.clip=c.id;n.pattern=c.id;n.event=c.id;n.target=it->second;n.track_order=audible[c.track];value.notes.push_back(n);continue;
      }
      const auto*p=pattern(library,c.pattern);for(const auto&e:p->events()){
        auto first=phase(e.native.time,p->length()-c.offset,p->length());if(first>=c.length)continue;
        const auto&r=p->routes()[e.route];const auto&instrument=song.tracks[audible[c.track]].instrument;
        bool explicit_program=!instrument.synth&&!instrument.program_key.empty();
        auto key=std::make_tuple(explicit_program?instrument.program_key:r.program_key,explicit_program?instrument.pad:r.pad,r.source_note,explicit_program,instrument.synth?c.track:Id(0));auto it=targets.find(key);
        if(it==targets.end()){if(value.targets.size()>=max_routes)return Result::limit;unsigned index=value.targets.size();InstrumentTarget target;target.program_key=std::get<0>(key);target.pad=std::get<1>(key);target.source_note=r.source_note;target.explicit_program=explicit_program;target.synth_track=std::get<4>(key);value.targets.push_back(target);it=targets.emplace(key,index).first;}
        for(auto delta=first;delta<c.length;){
            ScheduledNote note;note.native=e.native;note.native.time=c.start+delta;note.native.type&=~0x100u;
            std::int64_t gate;std::memcpy(&gate,note.native.data+24,8);if(gate>INT64_MAX-note.native.time)return Result::invalid;
            note.track=c.track;note.clip=c.id;note.pattern=c.pattern;note.event=e.id;note.target=it->second;note.track_order=audible[c.track];
            note.source_pad=r.pad;note.cycle=std::uint64_t(delta/p->length())+(delta%p->length()>=p->length()-c.offset?1u:0u);value.notes.push_back(note);
            if(p->length()>=c.length-delta)break;
            delta+=p->length();
        }
    }}
    std::stable_sort(value.notes.begin(),value.notes.end(),[](const ScheduledNote&a,const ScheduledNote&b){return std::tie(a.native.time,a.track_order,a.clip,a.event)<std::tie(b.native.time,b.track_order,b.clip,b.event);});
    out=std::move(value);return Result::ok;
}
}

