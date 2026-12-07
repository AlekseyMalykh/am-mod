#ifndef AM_ARRANGE_EVENT_SCHEDULER_H
#define AM_ARRANGE_EVENT_SCHEDULER_H

#include "arrange_event_plan.h"
#include "arrange_timeline_transport.h"

namespace am_pattern {

struct ScheduledOn {
    std::size_t event_index=0;
    std::uint64_t lap=0;
    unsigned offset=0;
    long double elapsed=0;
};

using ScheduledOnSink=bool(*)(
    void*,const ScheduledOn&
);

/* Single audio owner.
 * Plan and tempo storage remain immutable during playback.
 * Sink must not allocate, lock or retain borrowed references.
 *
 * This stage enumerates source onsets only.
 * Probability, repeats and voice lifetime are separate.
 */

bool schedule_arrange_onsets(
    const IndependentEventPlan&,
    const am_arrange_timeline_transport&,
    const am_arrange_timeline_span&,
    ScheduledOnSink,
    void*
);

}

#endif
