#ifndef AM_ARRANGE_PLAYBACK_SESSION_H
#define AM_ARRANGE_PLAYBACK_SESSION_H
#include "arrange_playback_plan.h"
#include "arrange_executor.h"
#include <atomic>
#include <vector>
namespace am_pattern {
struct PlaybackSessionSnapshot {
 std::uint64_t ticket=0,stopped=0,epoch=0,frame=0,lap=0,receipt=0;
 double tick=0,bpm=0;
 unsigned state=0,accepted=0,fault=0;
};
/* One control producer / one serialized music consumer. Plan destruction and
 * vector allocation occur only on control. A fresh owner admission is required
 * for EVERY process call, including Stop/drain. No object here grants a native
 * model lifetime lease. Before destroying the session/backend context, detach
 * and drain every music callback, then require quiescent(). That method alone
 * proves plan/voice ownership is empty, NOT that callbacks stopped using this.
 *
 * stop acknowledgement means backend voices drained, not merely command read.
 * A rate/epoch mismatch freezes native access until the OLD epoch is admitted
 * for draining; it cannot be cleared by accidentally accepting the new epoch. */
class ArrangePlaybackSession {
public:
 ArrangePlaybackSession()=default;
 ArrangePlaybackSession(const ArrangePlaybackSession&)=delete;
 ArrangePlaybackSession&operator=(const ArrangePlaybackSession&)=delete;
 // Control. Takes ownership only on success. One queued Start at a time.
 std::uint64_t start(std::unique_ptr<ArrangePlaybackPlan>&,
   std::size_t voices=512,std::size_t pending=4096,std::size_t sampler=2048) noexcept;
 std::uint64_t stop() noexcept;
 // Control: immutable content update, keeping the audio-owned transport.
 std::uint64_t replace(std::unique_ptr<ArrangePlaybackPlan>&) noexcept;
 void collect() noexcept; // control; only objects retired by music owner
 bool read(PlaybackSessionSnapshot&) const noexcept;
 // Music. backend/context refer to the current admitted owner; fixed during
 // an active session. Invalid admission never calls backend, including off.
 bool process(std::uint64_t epoch,unsigned rate,unsigned frames,bool admitted,
   SamplerMultiBackend,void*,am_arrange_timeline_span&) noexcept;
 bool quiescent() const noexcept;
 // Music owner, before Program dispatch: tempo-only mapping has no cancellations.
 bool prepare_tempo(std::uint64_t epoch,unsigned rate,unsigned frames) noexcept;
 const am_arrange_timeline_plan* audio_timeline()const noexcept{return active_?&active_->plan->timeline():nullptr;}
private:
 enum : unsigned {Free,Queued,Active,Retired};
 struct Slot {
  std::atomic<unsigned> state{Free};
  std::unique_ptr<ArrangePlaybackPlan> plan;
  std::vector<ArrangeVoice> voices;
  std::vector<ArrangePendingOn> pending;
  std::vector<SamplerOwnedVoice> sampler;
  std::uint64_t ticket=0;
  std::uint64_t previous_receipt=0;
  bool replacement=false,tempo_only=false;
  std::vector<std::size_t> mapping;
 } slots_[3];
 static_assert(ATOMIC_INT_LOCK_FREE==2&&ATOMIC_LLONG_LOCK_FREE==2,"lock-free snapshot required");
 std::atomic<Slot*> queued_{nullptr};
 Slot*active_=nullptr; // music only
 ArrangeExecutor executor_{};
 std::uint64_t submitted_=0; // control only
 std::atomic<unsigned long long> stop_request_{0};
 PlaybackSessionSnapshot music_{};
 void publish() noexcept;
 void retire() noexcept;
 std::atomic<unsigned long long> generation_{0},ticket_{0},stopped_{0},epoch_{0},frame_{0},lap_{0},tick_{0},bpm_{0};
 std::atomic<unsigned> state_{0},accepted_{0},fault_{0};
 std::atomic<unsigned long long> receipt_{0};
};
}
#endif
