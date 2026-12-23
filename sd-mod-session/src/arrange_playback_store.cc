#include "arrange_playback_plan.h"
#include "pattern_tools.h"
#include <cmath>
#include <algorithm>
#include <vector>
namespace am_pattern {
bool prepare_current_arrange_playback(std::int64_t from,std::int64_t to,std::int64_t at,
 unsigned rate,unsigned looping,double fallback,std::unique_ptr<ArrangePlaybackPlan>&out){
 try{
  PreparedArrangement source;if(!pt_prepare_song_all(source))return false;
  const auto receipt=pt_serial(),epoch=pt_epoch();
  if(epoch!=source.project_epoch||!pt_prepared_current(source))return false;
  // Native preparation also represents WAV as pad-trigger notes. The new
  // PCM path owns those clips: remove their notes AND unused pad targets.
  pt_arrangement song{};if(!pt_arr_info(&song))return false;
  std::vector<std::uint64_t> audio;
  for(unsigned i=0;i<song.clips;++i){pt_arr_clip c{};if(!pt_arr_clip_at(i,&c))return false;if(c.audio)audio.push_back(c.id);}
  source.notes.erase(std::remove_if(source.notes.begin(),source.notes.end(),[&](const ScheduledNote&n){return std::find(audio.begin(),audio.end(),n.clip)!=audio.end();}),source.notes.end());
  std::vector<unsigned> remap(source.targets.size(),UINT32_MAX);
  std::vector<InstrumentTarget> targets;
  for(auto&n:source.notes){if(n.target>=remap.size())return false;auto&j=remap[n.target];if(j==UINT32_MAX){j=(unsigned)targets.size();targets.push_back(source.targets[n.target]);}n.target=j;}
  source.targets.swap(targets);
  am_arrange_tempo_point points[128];unsigned count=0;
  if(!pt_arr_tempo_points(points,128,&count))return false;
  if(!count){
   if(!std::isfinite(fallback)||fallback<20||fallback>999)return false;
   points[0]={0,fallback,AM_TEMPO_STEP};count=1;
  }
  std::unique_ptr<ArrangePlaybackPlan> next;
  if(!prepare_arrange_playback(source,points,count,receipt,from,to,at,rate,looping,next))return false;
  if(pt_epoch()!=epoch||pt_serial()!=receipt||!pt_prepared_current(source))return false;
  out.swap(next);return true;
 }catch(...){return false;}
}
}
