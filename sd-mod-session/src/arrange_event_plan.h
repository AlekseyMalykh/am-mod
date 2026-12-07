#ifndef AM_ARRANGE_EVENT_PLAN_H
#define AM_ARRANGE_EVENT_PLAN_H

#include "arrangement.h"
#include "arrange_tempo_prepared.h"

namespace am_pattern {

struct IndependentEvent {
    ScheduledNote note;
    std::int64_t end_tick=0;
    long double onset_seconds=0;
};

struct IndependentEventPlan {
    std::uint64_t project_epoch=0;
    std::uint64_t arrangement_revision=0;
    std::uint64_t library_revision=0;
    std::uint64_t timeline_revision=0;

    std::int64_t length=0;

    std::vector<InstrumentTarget> targets;
    std::vector<IndependentEvent> events;

    bool matches(
        const PreparedArrangement&,
        std::uint64_t timeline
    ) const;
};

/* Control owner only.
 * No native Sequence, Song, carrier or DSP binding.
 * Preserve all original event choices and provenance.
 * Do not expand ratchets or evaluate probability here.
 */
bool prepare_independent_events(
    const PreparedArrangement&,
    const am_arrange_tempo_prepared&,
    std::uint64_t timeline_revision,
    IndependentEventPlan&
);

/* First onset at or after the requested musical tick.
 * No allocations or mutations.
 */
std::size_t independent_event_lower_bound(
    const IndependentEventPlan&,
    long double tick
);

}

#endif
