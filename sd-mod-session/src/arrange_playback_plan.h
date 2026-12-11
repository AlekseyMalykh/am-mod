#ifndef AM_ARRANGE_PLAYBACK_PLAN_H
#define AM_ARRANGE_PLAYBACK_PLAN_H
#include "arrange_event_plan.h"
#include "arrange_timeline_transport.h"
#include <array>
#include <memory>
namespace am_pattern {
/* Immutable control-side snapshot for the new backend. Owns every tempo
 * segment, instrument key and event. Neither preparation nor lifetime needs
 * a destination Sequence/Song or a retained native Track pointer.
 * Keep alive until audio command acknowledgement AND voice drain. Destroy
 * only off the real-time thread; callers publish the whole object atomically. */
class ArrangePlaybackPlan final {
public:
 ArrangePlaybackPlan(const ArrangePlaybackPlan&)=delete;
 ArrangePlaybackPlan&operator=(const ArrangePlaybackPlan&)=delete;
 ArrangePlaybackPlan(ArrangePlaybackPlan&&)=delete;
 ArrangePlaybackPlan&operator=(ArrangePlaybackPlan&&)=delete;
 const IndependentEventPlan& events()const{return events_;}
 const am_arrange_timeline_plan& timeline()const{return timeline_;}
 std::int64_t start()const{return start_;}
 std::uint64_t receipt()const{return receipt_;}
private:
 ArrangePlaybackPlan()=default;
 std::array<am_arrange_tempo_segment,128> segments_{};
 am_arrange_timeline_plan timeline_{};
 IndependentEventPlan events_{};
 std::int64_t start_=0;
 std::uint64_t receipt_=0;
 friend bool prepare_arrange_playback(const PreparedArrangement&,const am_arrange_tempo_point*,unsigned,
  std::uint64_t,std::int64_t,std::int64_t,std::int64_t,unsigned,unsigned,std::unique_ptr<ArrangePlaybackPlan>&);
};
/* Failure leaves out untouched. Tempo and source events are copied by value.
 * to==0 means the complete song; from/to define the full loop, at only its
 * first entry (Continue). No native bar-count or service-slot length limit. */
bool prepare_arrange_playback(const PreparedArrangement&,const am_arrange_tempo_point*,unsigned,
 std::uint64_t receipt,std::int64_t from,std::int64_t to,std::int64_t at,
 unsigned rate,unsigned looping,std::unique_ptr<ArrangePlaybackPlan>&out);
/* Pattern Store adapter. Rechecks both epoch and receipt before publication.
 * fallback_bpm is used only for legacy songs with no explicit tempo map. */
bool prepare_current_arrange_playback(std::int64_t from,std::int64_t to,std::int64_t at,
 unsigned rate,unsigned looping,double fallback_bpm,std::unique_ptr<ArrangePlaybackPlan>&out);
}
#endif
