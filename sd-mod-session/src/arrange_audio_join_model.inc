#include "arrange_audio_render_job.h"
namespace {
std::pair<int64_t,int64_t>audio_join_validate(const State&s,const uint64_t*ids,unsigned count){
 if(!ids||count<2||count>ARRANGE_AUDIO_WINDOWS)throw std::runtime_error("Select at least two audio blocks");
 std::set<uint64_t>selected;const ArrangementClip*first=nullptr;int64_t from=INT64_MAX,to=0;
 for(unsigned n=0;n<count;++n){if(!selected.insert(ids[n]).second)throw std::runtime_error("Duplicate audio selection");const ArrangementClip*c=nullptr;
  for(const auto&v:s.song.clips)if(v.id==ids[n]){c=&v;break;}
  if(!c||c->audio_asset.empty())throw std::runtime_error("Join audio: select only audio blocks");
  if(!first)first=c;
  if(c->track!=first->track)throw std::runtime_error("Join audio: select blocks on one track");
  const auto&a=s.routing.blocks.at(c->id).audio_mix;const auto&b=s.routing.blocks.at(first->id).audio_mix;
  if(a.output==255&&c->audio_asset.compare(0,15,"Freeze3/Import-"))throw std::runtime_error("Choose an explicit audio track output before Combine");
  if(a.output!=b.output||a.level!=b.level||a.pan!=b.pan)throw std::runtime_error("Join audio: selected blocks need matching row mix");
  from=std::min(from,c->start);to=std::max(to,c->start+c->length);
 }
 for(const auto&c:s.song.clips)if(c.track==first->track&&!c.audio_asset.empty()&&!selected.count(c.id)&&c.start<to&&c.start+c.length>from)throw std::runtime_error("Select all audio blocks overlapping this range");
 return {from,to};
}
}
extern "C" int pt_arr_audio_join_validate(const uint64_t*ids,unsigned count,uint64_t generation,uint64_t receipt){try{
 auto s=snapshot();if(generation!=pt_epoch()||receipt!=pt_serial())throw std::runtime_error("Project changed: reselect audio");audio_join_validate(*s,ids,count);return 1;
 }catch(const std::exception&e){set_error(e.what());return 0;}}
extern "C" int pt_arr_audio_join_commit(const uint64_t*ids,unsigned count,const pt_arr_audio_take*take,uint64_t generation,uint64_t receipt,uint64_t mix_receipt,uint64_t*out){
 if(!take||!out||generation!=pt_epoch())return 0;
 uint64_t result=0;
 int ok=edit_state([&](State&s){
  if(generation!=pt_epoch()||receipt!=pt_serial()||mix_receipt!=pt_arr_mix_serial())return Result::stale;
  auto bounds=audio_join_validate(s,ids,count);if(take->start!=bounds.first||take->length!=bounds.second-bounds.first||take->rate!=44100)return Result::invalid;
  auto first=std::find_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return c.id==ids[0];});if(first==s.song.clips.end())return Result::stale;
  auto mix=s.routing.blocks.at(first->id).audio_mix;std::set<uint64_t>selected(ids,ids+count);bool muted=true;for(const auto&c:s.song.clips)if(selected.count(c.id))muted&=c.muted;
  for(auto id:selected)s.routing.blocks.erase(id);
  s.song.clips.erase(std::remove_if(s.song.clips.begin(),s.song.clips.end(),[&](const ArrangementClip&c){return selected.count(c.id)!=0;}),s.song.clips.end());
  uint64_t used=0;std::set<std::string>assets;for(const auto&c:s.song.clips)if(!c.audio_asset.empty()&&assets.insert(c.audio_asset).second)used+=c.audio_frames;
  if(used>256u*1024u*1024u/8||take->frames>256u*1024u*1024u/8-used)throw std::runtime_error("Joined audio exceeds Arrange memory budget");
  unsigned rows[3]{};auto r=record_audio(s,take,1,result,rows,true);if(r!=Result::ok)return r;
  BlockInstrument binding;binding.audio_mix=mix;s.routing.blocks.emplace(result,binding);
  for(auto&c:s.song.clips)if(c.id==result){c.muted=muted;c.source_bpm=take->bpm;c.audio_edit.end=c.audio_frames;c.audio_edit.span=c.length;c.audio_edit.crossfade=0;}
  return s.song.validate(s.library);
 });if(ok){*out=result;pt_arr_mix_sync();}return ok;
}
