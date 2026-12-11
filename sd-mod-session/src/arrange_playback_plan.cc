#include "arrange_playback_plan.h"
#include <utility>
namespace am_pattern {
bool prepare_arrange_playback(const PreparedArrangement&source,const am_arrange_tempo_point*points,unsigned count,
 std::uint64_t receipt,std::int64_t from,std::int64_t to,std::int64_t at,
 unsigned rate,unsigned looping,std::unique_ptr<ArrangePlaybackPlan>&out){
 try{
  if(!receipt||!count||count>128||from<0||source.length<=0)return false;
  if(!to)to=source.length;
  if(to>source.length||to<=from)return false;
  std::unique_ptr<ArrangePlaybackPlan> next(new ArrangePlaybackPlan);
  if(!am_arrange_tempo_prepare(points,count,next->segments_.data(),128,&next->timeline_.tempo))return false;
  auto&p=next->timeline_;p.epoch=source.project_epoch;p.from=from;p.to=to;p.rate=rate;p.looping=looping;
  am_arrange_timeline_transport probe{};
  if(!am_arrange_timeline_start(&probe,&p,at))return false;
  if(!prepare_independent_events(source,p.tempo,receipt,next->events_))return false;
  next->start_=looping&&at==to?from:at;next->receipt_=receipt;
  out.swap(next);return true;
 }catch(...){return false;}
}
}
